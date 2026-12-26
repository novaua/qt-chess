#include "fakelichessserver.h"
#include "OnlineClient.h"

#include <QBuffer>
#include <QColor>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QImage>
#include <QTcpSocket>
#include <QUrlQuery>
#include <utility>

using LichessTests::FakeLichess;

static QByteArray compact(const QJsonObject& object)
{
	return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

static void ok(QTcpSocket* socket)
{
	FakeLichess::json(socket, R"({"ok":true})");
}

FakeLichessServer::FakeLichessServer(QObject* parent, bool rookrelay)
	: QObject(parent)
	, _rookrelay(rookrelay)
{
	_server.onRequest = [this](QTcpSocket* socket, const QString& method, const QString& path) {
		onRequest(socket, method, path);
		emit requestsChanged();
	};
	_server.answersChat = false; // LI-08: the chat is kept here
	_keepAlive.setInterval(1000);
	connect(&_keepAlive, &QTimer::timeout, this, &FakeLichessServer::keepAlive);
	_keepAlive.start();
	_players.insert(username(), Player{ {}, 1650, false });
}

void FakeLichessServer::setPlayer(const QString& name, const QString& title, int rating, bool provisional,
                                  const QString& flair)
{
	_players.insert(name, Player{ title, rating, provisional, flair });
}

bool FakeLichessServer::eventStreamOpen() const
{
	for (const auto& socket : _eventStreams)
		if (socket && socket->state() == QAbstractSocket::ConnectedState)
			return true;
	return false;
}

bool FakeLichessServer::seekOpen() const
{
	return _seek && _seek->state() == QAbstractSocket::ConnectedState;
}

// ── What a test does as the other side ─────────────────────────────────

void FakeLichessServer::challenge(const QString& id, const QString& challenger, int rating, const QString& challengerColor,
                                  const QString& variant, const QString& startFen)
{
	const QJsonObject event{
		{ "type", "challenge" },
		{ "compat", QJsonObject{ { "bot", false }, { "board", true } } },
		{ "challenge", QJsonObject{
			{ "id", id },
			{ "url", "https://lichess.org/" + id },
			{ "status", "created" },
			{ "direction", "in" },
			{ "challenger", QJsonObject{ { "id", challenger.toLower() }, { "name", challenger },
			                             { "rating", rating }, { "provisional", false } } },
			{ "destUser", player(username()) },
			{ "variant", QJsonObject{ { "key", variant } } },
			{ "initialFen", startFen.isEmpty() ? QStringLiteral("startpos") : startFen },
			{ "rated", false },
			{ "speed", "rapid" },
			{ "timeControl", QJsonObject{ { "type", "clock" }, { "limit", 600 }, { "increment", 5 }, { "show", "10+5" } } },
			{ "color", challengerColor },
		} },
	};
	if (!_players.contains(challenger))
		_players.insert(challenger, Player{ {}, rating, false });
	if (!_challenges.contains(id))
		_challengeOrder << id;
	_challenges.insert(id, event);
	sendEvent(event);
}

void FakeLichessServer::addOngoingGame(const QString& id, const QString& opponent, const QString& playerColor,
                                       const QString& moves, const QString& fen, const QString& variant,
                                       const QString& startFen)
{
	Game game;
	game.id = id;
	game.variant = variant;
	if (!startFen.isEmpty())
		game.initialFen = startFen;
	const bool white = playerColor == QLatin1String("white");
	game.whiteName = white ? username() : opponent;
	game.blackName = white ? opponent : username();
	game.moves = moves.split(QLatin1Char(' '), Qt::SkipEmptyParts);
	game.fen = fen;
	_games.insert(id, game);
}

void FakeLichessServer::play(const QString& gameId, const QString& uciMove)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	game->moves << uciMove;
	game->waitingSince = QDateTime::currentMSecsSinceEpoch();
	game->wdraw = game->bdraw = false; // a move declines an offer
	game->wtakeback = game->btakeback = false;
	sendState(*game);
}

void FakeLichessServer::offerDraw(const QString& gameId)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	(playerColor(*game) == QLatin1String("white") ? game->bdraw : game->wdraw) = true;
	sendState(*game);
}

void FakeLichessServer::say(const QString& gameId, const QString& user, const QString& text)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	game->chat.append({ user, text });
	QJsonObject line{ { "type", "chatLine" }, { "room", "player" }, { "username", user }, { "text", text } };
	if (_rookrelay)
		line.insert("color", colorOf(*game, user)); // LI-30: Viger Chess's
	sendGameLine(gameId, QString::fromUtf8(compact(line)));
}

void FakeLichessServer::refuseChat(int status, const QString& message)
{
	_chatRefusal = status;
	_chatRefusalMessage = message;
}

void FakeLichessServer::offerTakeback(const QString& gameId)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	(playerColor(*game) == QLatin1String("white") ? game->btakeback : game->wtakeback) = true;
	sendState(*game);
}

void FakeLichessServer::setOfferLimits(const QString& gameId, int drawFrom, bool takebackUsed)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	game->drawFrom = drawFrom;
	game->takebackUsed = takebackUsed;
	sendState(*game);
}

void FakeLichessServer::sendGameLine(const QString& gameId, const QString& json)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	for (const auto& socket : game->streams)
		if (socket && socket->state() == QAbstractSocket::ConnectedState)
			FakeLichess::line(socket, json.toUtf8());
}

void FakeLichessServer::endGame(const QString& gameId, const QString& status, const QString& winner)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	game->status = status;
	game->winner = winner;
	sendState(*game);
	sendEvent(QJsonObject{ { "type", "gameFinish" }, { "game", QJsonObject{ { "gameId", gameId } } } });
}

void FakeLichessServer::dropGameStreams(const QString& gameId, int downMs)
{
	_streamsDownUntil = QDateTime::currentMSecsSinceEpoch() + downMs;
	auto game = _games.find(gameId);
	if (game == _games.end())
		return;
	for (const auto& socket : game->streams)
		if (socket)
			socket->abort(); // as a lost connection: no clean end of the reply
	game->streams.clear();
	emit streamsChanged();
}

bool FakeLichessServer::pairSeek(const QString& gameId, const QString& opponent, int anyMinutes, int anyIncrement)
{
	if (!seekOpen())
		return false;
	Game game;
	game.id = gameId;
	game.whiteName = username();
	game.blackName = opponent;
	// The game as Lichess makes it from the seek: its clock's speed, variant and rating.
	const QUrlQuery seek(_seekBody);
	const bool anyClock = anyMinutes > 0 || seek.hasQueryItem(QStringLiteral("speed"));
	const double minutes = anyClock ? anyMinutes : seek.queryItemValue(QStringLiteral("time")).toDouble();
	const int increment = anyClock ? anyIncrement : seek.queryItemValue(QStringLiteral("increment")).toInt();
	const int estimate = int(minutes * 60) + 40 * increment;
	game.clockMs = int(minutes * 60000);
	game.incrementMs = increment * 1000;
	game.rated = seek.queryItemValue(QStringLiteral("rated")) == QLatin1String("true");
	const QString variant = seek.queryItemValue(QStringLiteral("variant"));
	game.variant = variant.isEmpty() ? QStringLiteral("standard") : variant; // /x/seek has none
	_games.insert(gameId, game);
	const QString speed = estimate < 180 ? QStringLiteral("bullet") : estimate < 480 ? QStringLiteral("blitz")
	                    : estimate < 1500 ? QStringLiteral("rapid") : QStringLiteral("classical");
	sendEvent(QJsonObject{ { "type", "gameStart" }, { "game", QJsonObject{
		{ "gameId", gameId }, { "fullId", gameId + "abcd" }, { "color", "white" }, { "source", "lobby" },
		{ "speed", speed }, { "rated", seek.queryItemValue(QStringLiteral("rated")) == QLatin1String("true") },
		{ "hasMoved", false },
		{ "variant", QJsonObject{ { "key", game.variant } } },
		{ "opponent", QJsonObject{ { "id", opponent.toLower() }, { "username", opponent } } } } } });
	if (_rookrelay)
		FakeLichess::line(_seek, compact(QJsonObject{ { "gameId", gameId } }));
	FakeLichess::close(_seek); // taken: Lichess ends the seek's request
	return true;
}

void FakeLichessServer::refuseSeeks(int status, const QString& message)
{
	_seekRefusal = status;
	_seekRefusalMessage = message;
}

void FakeLichessServer::refuseGameActions(int status, const QString& message)
{
	_actionRefusal = status;
	_actionRefusalMessage = message;
}

void FakeLichessServer::revokeToken(bool revoked)
{
	_tokenRevoked = revoked;
	if (!revoked)
		return;
	for (const auto& socket : _eventStreams)
		if (socket)
			socket->abort(); // as a lost connection: the app reconnects, and hears the 401
	_eventStreams.clear();
	emit streamsChanged();
}

QString FakeLichessServer::moves(const QString& gameId) const
{
	return _games.value(gameId).moves.join(QLatin1Char(' '));
}

QString FakeLichessServer::status(const QString& gameId) const
{
	return _games.contains(gameId) ? _games.value(gameId).status : QString();
}

QString FakeLichessServer::bodyOf(const QString& request) const
{
	const int i = int(_server.requests.lastIndexOf(request));
	return i < 0 ? QString() : _server.bodies.value(i);
}

// ── Lichess's answers ─────────────────────────────────────────────────

void FakeLichessServer::onRequest(QTcpSocket* socket, const QString& method, const QString& fullPath)
{
	const QString path = fullPath.section(QLatin1Char('?'), 0, 0);
	const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts); // "api", …
	const bool get = method == QLatin1String("GET");

	// LI-18 step 5b: rookrelay's own: is it up, and a new guest (every one called "Player").
	if (_rookrelay && get && path == QLatin1String("/x/health"))
		return FakeLichess::json(socket, R"({"ok":true,"version":"test","database":"ok"})");
	if (_rookrelay && !get && path == QLatin1String("/x/guest")) {
		++_guests;
		return FakeLichess::json(socket, compact(QJsonObject{
			{ "token", QStringLiteral("guest-token-%1").arg(_guests) },
			{ "user", QJsonObject{ { "id", QStringLiteral("guest%1").arg(_guests, 3, 10, QLatin1Char('0')) },
			                        { "username", username() }, { "kind", "guest" } } } }));
	}
	if (_rookrelay && get && path == QLatin1String("/x/bots")) { // LI-39
		QJsonArray bots;
		for (const bool playing : { false, true })
			for (const QJsonObject& bot : std::as_const(_bots))
				if (bot.value("playing").toBool() == playing)
					bots.append(bot);
		return FakeLichess::json(socket, compact(QJsonObject{ { "bots", bots } }));
	}
	if (_rookrelay && get && (path == QLatin1String("/x/online") || path == QLatin1String("/x/tv"))) { // LI-41
		QJsonObject answer{ { "online", QJsonObject{ { "people", _people }, { "bots", _botsOnline } } }, { "games", _tvGames } };
		if (path == QLatin1String("/x/tv"))
			answer.insert("featured", _tvGame.isEmpty() ? QJsonValue() : QJsonValue(QJsonObject{ { "id", _tvGame } }));
		return FakeLichess::json(socket, compact(answer));
	}
	if (_rookrelay && get && path == QLatin1String("/x/theme")) // LI-41
		return _siteTheme.isEmpty() ? FakeLichess::json(socket, R"({"error":"The server is stopping."})", 503)
		                            : FakeLichess::json(socket, compact(QJsonObject{ { "theme", _siteTheme } }));
	if (_rookrelay && get && path == QLatin1String("/x/seek/near")) { // LI-40
		QJsonArray rows;
		for (const NearSeek& other : std::as_const(_nearSeeks))
			rows.append(QJsonObject{ { "id", other.id }, { "name", other.name }, { "rating", QJsonValue::Null }, { "provisional", false },
			                         { "clock", QStringLiteral("%1+%2").arg(other.minutes).arg(other.increment) },
			                         { "speed", OnlineClient::speedOf(other.minutes * 60, other.increment) }, { "rated", false } });
		return FakeLichess::json(socket, compact(QJsonObject{
			{ "search", seekOpen() ? QJsonValue(QStringLiteral("own-Seek_01")) : QJsonValue() }, { "nearMisses", rows } }));
	}
	if (_rookrelay && !get && path == QLatin1String("/x/seek/own-Seek_01/widen") && seekOpen()) {
		const QUrlQuery seek(_seekBody);
		_seekBody = QStringLiteral("speed=%1&rated=%2").arg(OnlineClient::speedOf(seek.queryItemValue("time").toInt() * 60,
			seek.queryItemValue("increment").toInt()), seek.queryItemValue("rated"));
		return FakeLichess::json(socket, R"({"ok":true})");
	}
	if (_rookrelay && !get && parts.size() == 4 && parts[1] == QLatin1String("seek") && parts[3] == QLatin1String("join")) {
		for (const NearSeek& other : QList<NearSeek>(_nearSeeks)) {
			if (other.id != parts[2] || other.gameId.isEmpty())
				continue;
			_nearSeeks.clear();
			FakeLichess::json(socket, compact(QJsonObject{ { "gameId", other.gameId } }));
			pairSeek(other.gameId, other.name, other.minutes, other.increment);
			return;
		}
		return FakeLichess::json(socket, R"({"error":"That search is gone."})", 409);
	}
	if (_tokenRevoked && path.startsWith(QLatin1String("/api/"))) // LI-24
		return FakeLichess::answer(socket, 401, "Unauthorized");
	if (get && path == QLatin1String("/api/account"))
		return FakeLichess::json(socket, account());
	if (_rookrelay && get && parts.size() == 3 && parts[1] == QLatin1String("user")) { // LI-39
		for (const QJsonObject& bot : std::as_const(_bots))
			if (bot.value("name").toString() == parts[2])
				return FakeLichess::json(socket, compact(QJsonObject{ { "username", parts[2] }, { "botRated", _ratedBots.contains(parts[2]) } }));
		return FakeLichess::answer(socket, 404, "Not Found");
	}
	if (get && path == QLatin1String("/api/account/playing")) {
		if (_gamesListRefusal != 0)
			return FakeLichess::json(socket, R"({"error":"Out of order"})", _gamesListRefusal);
		return FakeLichess::json(socket, playing());
	}
	if (get && path.toLower() == QLatin1String("/api/games/user/") + username().toLower()) { // LI-15
		if (_gamesListRefusal != 0)
			return FakeLichess::json(socket, R"({"error":"Out of order"})", _gamesListRefusal);
		return FakeLichess::bytes(socket, finishedGames(fullPath.section(QLatin1Char('?'), 1)), "application/x-ndjson");
	}
	if (get && path == QLatin1String("/api/stream/event")) {
		FakeLichess::startStream(socket);
		_eventStreams << socket;
		connect(socket, &QTcpSocket::disconnected, this, &FakeLichessServer::streamsChanged);
		for (const QString& id : _challengeOrder) // as Lichess: the challenges waiting, when it opens
			FakeLichess::line(socket, compact(_challenges.value(id)));
		emit streamsChanged();
		return;
	}
	// LI-37: /api/challenge/<name>
	if (!get && parts.size() == 3 && parts[1] == QLatin1String("challenge") && parts[2] != QLatin1String("open")
	    && (_rookrelay || !_server.bodies.last().contains(QLatin1String("clock.limit")))) {
		const QUrlQuery body(_server.bodies.last());
		_sentId = QStringLiteral("sent%1").arg(++_sentCount, 4, 10, QLatin1Char('0'));
		_sentTo = parts[2];
		_sentColor = body.queryItemValue(QStringLiteral("color"));
		_sentClockMs = body.queryItemValue(QStringLiteral("clock.limit")).toInt() * 1000;
		_sentIncrementMs = body.queryItemValue(QStringLiteral("clock.increment")).toInt() * 1000;
		if (_sentClockMs > 0) { // LI-39: it lives while this request is open
			FakeLichess::startStream(socket);
			FakeLichess::line(socket, compact(QJsonObject{ { "id", _sentId }, { "status", "created" } }));
			_sentSocket = socket;
			return;
		}
		return FakeLichess::json(socket, compact(QJsonObject{ { "id", _sentId }, { "status", "created" } }));
	}
	if (!get && parts.size() == 4 && parts[1] == QLatin1String("challenge") && parts[3] == QLatin1String("cancel")) {
		if (parts[2] == _sentId)
			_sentId.clear();
		return ok(socket);
	}
	// /api/challenge/<id>/accept, /api/challenge/<id>/decline
	if (!get && parts.size() == 4 && parts[1] == QLatin1String("challenge")) {
		if (parts[3] == QLatin1String("accept"))
			return accept(socket, parts[2]);
		if (parts[3] == QLatin1String("decline")) {
			_challenges.remove(parts[2]);
			_challengeOrder.removeAll(parts[2]);
			return ok(socket);
		}
	}
	// LI-09: /api/board/seek: a correspondence seek is answered at once, a real-time one held open
	// (keep-alive lines) until pairSeek() or the app closes it.
	if (!get && (path == QLatin1String("/api/board/seek") || (_rookrelay && path == QLatin1String("/x/seek")))) { // LI-40
		if (_seekRefusal != 0)
			return FakeLichess::json(socket, compact(QJsonObject{ { "error", _seekRefusalMessage } }), _seekRefusal);
		if (_server.bodies.last().contains(QLatin1String("days=")))
			return FakeLichess::json(socket, R"({"id":"corrSeek"})");
		FakeLichess::startStream(socket);
		_seek = socket;
		_seekBody = _server.bodies.last();
		connect(socket, &QTcpSocket::disconnected, this, &FakeLichessServer::streamsChanged);
		emit streamsChanged();
		return;
	}
	// LI-11: POST /api/users (comma-separated ids): the users, with their flairs.
	if (!get && path == QLatin1String("/api/users")) {
		QJsonArray users;
		for (const QString& id : _server.bodies.last().split(QLatin1Char(','), Qt::SkipEmptyParts))
			for (auto it = _players.cbegin(); it != _players.cend(); ++it)
				if (it.key().toLower() == id.trimmed()) {
					QJsonObject user{ { "id", id.trimmed() }, { "username", it.key() } };
					if (!it->flair.isEmpty())
						user.insert("flair", it->flair);
					users.append(user);
				}
		return FakeLichess::json(socket, QJsonDocument(users).toJson(QJsonDocument::Compact));
	}
	// LI-11: a flair's image, as lichess1.org serves it: a small WebP (which needs Qt's WebP plugin, here too).
	if (get && path.startsWith(QLatin1String("/assets/flair/img/")) && path.endsWith(QLatin1String(".webp"))) {
		QImage image(16, 16, QImage::Format_ARGB32);
		image.fill(QColor(0xE0, 0x40, 0x40));
		QByteArray webp;
		QBuffer buffer(&webp);
		buffer.open(QIODevice::WriteOnly);
		if (!image.save(&buffer, "WEBP"))
			qWarning() << "FakeLichess: no WebP plugin: the flair can't be made";
		return FakeLichess::bytes(socket, webp, "image/webp");
	}
	// LI-20: /game/export/<id> (JSON): a finished game's players and their rating changes.
	if (get && parts.size() == 3 && parts[0] == QLatin1String("game") && parts[1] == QLatin1String("export")) {
		auto game = _games.find(parts[2]);
		if (game == _games.end())
			return FakeLichess::answer(socket, 404, "Not Found");
		return FakeLichess::json(socket, gameExport(*game));
	}
	// LI-08: /api/board/game/<id>/chat
	if (parts.size() == 5 && parts[1] == QLatin1String("board") && parts[2] == QLatin1String("game") && parts[4] == QLatin1String("chat"))
		return chat(socket, get, parts[3]);
	// /api/board/game/stream/<id>
	if (get && parts.size() == 5 && parts[1] == QLatin1String("board") && parts[3] == QLatin1String("stream"))
		return openGameStream(socket, parts[4]);
	// /api/board/game/<id>/<action>[/<arg>]
	if (!get && parts.size() >= 5 && parts[1] == QLatin1String("board") && parts[2] == QLatin1String("game"))
		return boardAction(socket, parts[3], parts.mid(4));
	FakeLichess::answer(socket, 404, "Not Found");
}

void FakeLichessServer::accept(QTcpSocket* socket, const QString& challengeId)
{
	if (!_challenges.contains(challengeId))
		return FakeLichess::answer(socket, 404, "Not Found");
	const QJsonObject challenge = _challenges.take(challengeId).value("challenge").toObject();
	_challengeOrder.removeAll(challengeId);
	const QString challenger = challenge.value("challenger").toObject().value("name").toString();
	const bool challengerWhite = challenge.value("color").toString() == QLatin1String("white");
	Game game;
	game.id = challengeId; // as on Lichess: the challenge's id is its game's
	game.whiteName = challengerWhite ? challenger : username();
	game.blackName = challengerWhite ? username() : challenger;
	game.variant = challenge.value("variant").toObject().value("key").toString();
	game.initialFen = challenge.value("initialFen").toString();
	_games.insert(challengeId, game);
	ok(socket);
	sendEvent(QJsonObject{ { "type", "gameStart" }, { "game", QJsonObject{ { "gameId", challengeId } } } });
}

void FakeLichessServer::acceptSent()
{
	if (_sentId.isEmpty())
		return;
	Game game;
	game.id = std::exchange(_sentId, QString());
	const bool playerBlack = _sentColor == QLatin1String("black");
	game.whiteName = playerBlack ? _sentTo : username();
	game.blackName = playerBlack ? username() : _sentTo;
	game.noClock = _sentClockMs == 0;
	if (!game.noClock) {
		game.clockMs = _sentClockMs;
		game.incrementMs = _sentIncrementMs;
	}
	_games.insert(game.id, game);
	finishSent("accepted");
	sendEvent(QJsonObject{ { "type", "gameStart" }, { "game", QJsonObject{ { "gameId", game.id } } } });
}

void FakeLichessServer::finishSent(const QByteArray& done)
{
	if (!_sentSocket)
		return;
	FakeLichess::line(_sentSocket, R"({"done":")" + done + R"("})");
	FakeLichess::close(_sentSocket);
	_sentSocket.clear();
}

void FakeLichessServer::addBot(const QString& name, int level, bool playing, bool rated)
{
	_bots.append(QJsonObject{ { "name", name }, { "title", "BOT" }, { "botLevel", level }, { "botEngine", "stockfish" },
	                          { "playing", playing } });
	if (rated)
		_ratedBots.append(name);
}

void FakeLichessServer::addNearSeek(const QString& id, const QString& name, int minutes, int increment, const QString& gameId)
{
	_nearSeeks.append({ id, name, gameId, minutes, increment });
}

void FakeLichessServer::declineSent()
{
	if (_sentSocket) { // told on its own request
		_sentId.clear();
		return finishSent("declined");
	}
	if (!_sentId.isEmpty())
		sendEvent(QJsonObject{ { "type", "challengeDeclined" },
		                       { "challenge", QJsonObject{ { "id", std::exchange(_sentId, QString()) } } } });
}

void FakeLichessServer::openGameStream(QTcpSocket* socket, const QString& gameId)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return FakeLichess::answer(socket, 404, "Not Found");
	if (QDateTime::currentMSecsSinceEpoch() < _streamsDownUntil)
		return FakeLichess::answer(socket, 503, "Service Unavailable");
	FakeLichess::startStream(socket);
	game->streams << socket;
	FakeLichess::line(socket, gameFull(*game));
	emit streamsChanged();
}

// LI-08: GET: the lines so far, [{ "text", "user" }]; POST (room=player&text=...): the player's line, echoed on the
// stream unless the test turned that off. Both work after the game has ended, as lichess.org's chat does.
void FakeLichessServer::chat(QTcpSocket* socket, bool get, const QString& gameId)
{
	auto game = _games.find(gameId);
	if (game == _games.end())
		return FakeLichess::answer(socket, 404, "Not Found");
	if (get) {
		QJsonArray lines;
		for (const auto& line : std::as_const(game->chat)) {
			QJsonObject o{ { "text", line.second }, { "user", line.first } };
			if (_rookrelay)
				o.insert("color", colorOf(*game, line.first));
			lines.append(o);
		}
		return FakeLichess::json(socket, QJsonDocument(lines).toJson(QJsonDocument::Compact));
	}
	if (_chatRefusal != 0)
		return FakeLichess::json(socket, compact(QJsonObject{ { "error", _chatRefusalMessage } }), _chatRefusal);
	const QUrlQuery body(_server.bodies.last());
	const QString text = body.queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded);
	ok(socket);
	if (_chatEchoes)
		say(gameId, username(), text);
	else
		game->chat.append({ username(), text });
}

void FakeLichessServer::boardAction(QTcpSocket* socket, const QString& gameId, const QStringList& action)
{
	auto game = _games.find(gameId);
	if (game == _games.end() || game->status != QLatin1String("started"))
		return FakeLichess::answer(socket, 400, "Bad Request");
	const QString what = action.value(0);
	const QString arg = action.value(1);
	if (_actionRefusal != 0 && what != QLatin1String("move"))
		return FakeLichess::json(socket, compact(QJsonObject{ { "error", _actionRefusalMessage } }), _actionRefusal);
	const bool white = playerColor(*game) == QLatin1String("white");
	if (what == QLatin1String("move")) {
		game->moves << arg;
		game->waitingSince = QDateTime::currentMSecsSinceEpoch();
		game->wdraw = game->bdraw = false;
		game->wtakeback = game->btakeback = false;
		game->takebackUsed = false;
	} else if (what == QLatin1String("draw")) {
		const bool offered = white ? game->bdraw : game->wdraw;
		if (arg == QLatin1String("yes") && offered) {
			game->status = QStringLiteral("draw");
		} else if (arg == QLatin1String("yes")) {
			(white ? game->wdraw : game->bdraw) = true; // the player's own offer
			game->drawFrom = int(game->moves.size()) + 20;
		} else {
			game->wdraw = game->bdraw = false;
		}
	} else if (what == QLatin1String("resign")) {
		// rookrelay (as recorded on its real server, BL-47): no resign until both sides have moved.
		if (_rookrelay && game->moves.size() < 2)
			return FakeLichess::json(socket, compact(QJsonObject{ { "error", QStringLiteral("Nobody has moved yet. Abort the game instead.") } }), 400);
		game->status = QStringLiteral("resign");
		game->winner = white ? QStringLiteral("black") : QStringLiteral("white");
	} else if (what == QLatin1String("abort")) {
		game->status = QStringLiteral("aborted"); // no winner
	} else if (what == QLatin1String("claim-victory")) {
		game->status = QStringLiteral("timeout"); // as Lichess ends a claimed game: the player wins
		game->winner = playerColor(*game);
	} else if (what == QLatin1String("takeback")) {
		// The opponent's request (offerTakeback): yes takes back to the opponent's turn, no drops it. The player's
		// own waits for the opponent, who never answers here.
		const bool asked = white ? game->btakeback : game->wtakeback;
		if (asked && arg == QLatin1String("yes")) {
			const auto opponentToMove = [&]() { return (game->moves.size() % 2 == 0) == !white; };
			while (!game->moves.isEmpty()) {
				game->moves.removeLast();
				if (opponentToMove())
					break;
			}
		}
		if (asked)
			game->wtakeback = game->btakeback = false;
		else if (arg == QLatin1String("yes"))
			game->takebackUsed = true;
	} else {
		return FakeLichess::answer(socket, 404, "Not Found");
	}
	ok(socket);
	sendState(*game);
}

QByteArray FakeLichessServer::account() const
{
	if (_rookrelay) // a guest: no ratings
		return compact(QJsonObject{ { "id", "guest001" }, { "username", username() }, { "kind", "guest" } });
	QJsonObject account{
		{ "id", username().toLower() },
		{ "username", username() },
		{ "perfs", QJsonObject{ { "rapid", QJsonObject{ { "rating", 1650 }, { "games", 42 }, { "prov", false } } },
		                         { "chess960", QJsonObject{ { "rating", 1480 }, { "games", 7 }, { "prov", true } } } } },
	};
	if (_kidMode)
		account.insert("kid", true);
	return compact(account);
}

// /api/account/playing: the games not over, the player's side of each.
QByteArray FakeLichessServer::playing() const
{
	QJsonArray nowPlaying;
	for (const Game& game : _games) {
		if (game.status != QLatin1String("started"))
			continue;
		const bool white = playerColor(game) == QLatin1String("white");
		const QString opponent = white ? game.blackName : game.whiteName;
		QJsonObject row{
			{ "gameId", game.id },
			{ "fullId", game.id + "abcd" },
			{ "color", white ? "white" : "black" },
			{ "fen", game.fen },
			{ "opponent", QJsonObject{ { "id", opponent.toLower() }, { "username", opponent }, { "rating", 1712 } } },
			{ "isMyTurn", (game.moves.size() % 2 == 0) == white },
			{ "secondsLeft", 600 },
			{ "speed", "rapid" },
			{ "source", "friend" },
			{ "variant", QJsonObject{ { "key", game.variant } } },
			{ "lastMove", game.moves.value(game.moves.size() - 1) },
			{ "rated", false },
			{ "perf", "rapid" },
		};
		if (game.noClock) { // LI-23: as rookrelay lists a game without a clock
			row.remove("secondsLeft");
			row["speed"] = "correspondence";
			row["perf"] = "correspondence";
		}
		nowPlaying.append(row);
	}
	return compact(QJsonObject{ { "nowPlaying", nowPlaying } });
}

// As gameFull's players (GameEventPlayer): with a title, rating and provisional when set (LI-07).
QJsonObject FakeLichessServer::player(const QString& name) const
{
	QJsonObject p{ { "id", name.toLower() }, { "name", name } };
	if (_rookrelay && _profiles.value(name, name != username()))
		p.insert("profile", true); // LI-30: an account's; the guest "Player" has none
	const auto it = _players.constFind(name);
	if (it == _players.constEnd())
		return p;
	p.insert("title", it->title.isEmpty() ? QJsonValue() : QJsonValue(it->title)); // null, as Lichess sends it
	if (it->rating > 0)
		p.insert("rating", it->rating);
	p.insert("provisional", it->provisional);
	return p;
}

QByteArray FakeLichessServer::gameFull(const Game& game) const
{
	QJsonObject full{
		{ "type", "gameFull" },
		{ "id", game.id },
		{ "createdAt", 1795176000000LL }, // 2026-11-20 12:00 UTC: a kept game's startedAt (LI-14)
		{ "rated", game.rated || _ratingChanges.contains(game.id) },
		{ "variant", QJsonObject{ { "key", game.variant } } },
		{ "speed", "rapid" },
		{ "clock", QJsonObject{ { "initial", game.clockMs }, { "increment", game.incrementMs } } },
		{ "white", player(game.whiteName) },
		{ "black", player(game.blackName) },
		{ "initialFen", game.initialFen },
		{ "state", gameState(game) },
	};
	if (game.noClock) { // no clock at all: "correspondence" without days per move (LI-23)
		full["clock"] = QJsonValue::Null;
		full["speed"] = "correspondence";
	}
	if (game.daysPerTurn > 0) { // a correspondence game: days per move, no clock
		full.remove("clock");
		full["speed"] = "correspondence";
		full["daysPerTurn"] = game.daysPerTurn;
	}
	return compact(full);
}

void FakeLichessServer::setRatingChange(const QString& gameId, int whiteDiff, int blackDiff, int exportsWithout)
{
	_ratingChanges.insert(gameId, RatingChange{ whiteDiff, blackDiff, exportsWithout });
}

// LI-20: as lichess.org's JSON export: the players with their ratings from before the game, and each one's
// ratingDiff once a rated game has ended and its changes are computed.
void FakeLichessServer::addFinishedGame(const QString& id, const QString& opponent, const QString& playerColor, const QString& sanMoves,
                                        const QString& lastFen, const QString& status, const QString& winner, int minutesAgo,
                                        const QString& variant, const QString& startFen)
{
	const qint64 created = QDateTime::currentMSecsSinceEpoch() - minutesAgo * 60000LL;
	auto side = [](const QString& name, int rating) {
		return QJsonObject{ { "user", QJsonObject{ { "name", name }, { "id", name.toLower() } } }, { "rating", rating } };
	};
	const bool white = playerColor == QLatin1String("white");
	QJsonObject game{
		{ "id", id }, { "rated", true }, { "variant", variant }, { "speed", "rapid" }, { "perf", "rapid" },
		{ "createdAt", created }, { "lastMoveAt", created + 30000 }, { "status", status },
		{ "players", QJsonObject{ { "white", white ? side(username(), 1650) : side(opponent, 1700) },
		                          { "black", white ? side(opponent, 1700) : side(username(), 1650) } } },
		{ "moves", sanMoves }, { "lastFen", lastFen },
		{ "clock", QJsonObject{ { "initial", 600 }, { "increment", 5 }, { "totalTime", 800 } } },
	};
	if (!winner.isEmpty())
		game.insert("winner", winner);
	if (!startFen.isEmpty())
		game.insert("initialFen", startFen);
	_finishedGames.append(game);
	std::stable_sort(_finishedGames.begin(), _finishedGames.end(), [](const QJsonObject& a, const QJsonObject& b) {
		return a.value("createdAt").toInteger() > b.value("createdAt").toInteger();
	});
}

QByteArray FakeLichessServer::finishedGames(const QString& query) const
{
	const QUrlQuery asked(query);
	const qint64 until = asked.hasQueryItem("until") ? asked.queryItemValue("until").toLongLong() : std::numeric_limits<qint64>::max();
	int left = asked.queryItemValue("max").toInt();
	QByteArray lines;
	for (const QJsonObject& game : _finishedGames)
		if (game.value("createdAt").toInteger() <= until && left-- > 0)
			lines += compact(game) + '\n';
	return lines;
}

QByteArray FakeLichessServer::gameExport(const Game& game)
{
	QJsonObject white = player(game.whiteName);
	QJsonObject black = player(game.blackName);
	const bool ended = game.status != QLatin1String("started");
	const auto change = _ratingChanges.find(game.id);
	if (ended && change != _ratingChanges.end()) {
		if (change->exportsWithout > 0)
			--change->exportsWithout;
		else {
			white.insert("ratingDiff", change->whiteDiff);
			black.insert("ratingDiff", change->blackDiff);
		}
	}
	return compact(QJsonObject{
		{ "id", game.id },
		{ "rated", game.rated || _ratingChanges.contains(game.id) },
		{ "status", game.status },
		{ "players", QJsonObject{ { "white", white }, { "black", black } } },
	});
}

void FakeLichessServer::setDaysPerTurn(const QString& gameId, int days)
{
	if (auto game = _games.find(gameId); game != _games.end())
		game->daysPerTurn = days;
}

void FakeLichessServer::setNoClock(const QString& gameId)
{
	if (auto game = _games.find(gameId); game != _games.end())
		game->noClock = true;
}

// The clocks stay at 10 minutes: no test is about Lichess's clock.
QJsonObject FakeLichessServer::gameState(const Game& game) const
{
	QJsonObject state{
		{ "type", "gameState" },
		{ "moves", game.moves.join(QLatin1Char(' ')) },
		{ "wtime", 600000 }, { "btime", 600000 }, { "winc", 5000 }, { "binc", 5000 },
		{ "status", game.status },
		{ "wdraw", game.wdraw }, { "bdraw", game.bdraw },
		{ "wtakeback", game.wtakeback }, { "btakeback", game.btakeback },
	};
	if (!game.winner.isEmpty())
		state.insert("winner", game.winner);
	if (_rookrelay) { // LI-33: Viger Chess's, there only while they limit the player
		const bool white = playerColor(game) == QLatin1String("white");
		if (game.moves.size() < game.drawFrom)
			state.insert(white ? "wdrawFrom" : "bdrawFrom", game.drawFrom);
		if (game.takebackUsed)
			state.insert(white ? "wtakebackUsed" : "btakebackUsed", true);
	}
	const int firstMoveMs = _firstMoveMs.value(game.id);
	if (firstMoveMs > 0 && game.moves.size() < 2 && game.status == QLatin1String("started"))
		state.insert("expiration", QJsonObject{
			{ "idleMillis", QDateTime::currentMSecsSinceEpoch() - game.waitingSince }, { "millisToMove", firstMoveMs } });
	return state;
}

void FakeLichessServer::sendState(Game& game)
{
	const QByteArray line = compact(gameState(game));
	for (const auto& socket : game.streams)
		if (socket && socket->state() == QAbstractSocket::ConnectedState)
			FakeLichess::line(socket, line);
	if (game.status != QLatin1String("started")) { // over: Lichess closes the stream
		for (const auto& socket : game.streams)
			if (socket)
				FakeLichess::close(socket);
		game.streams.clear();
	}
}

void FakeLichessServer::sendEvent(const QJsonObject& event)
{
	const QByteArray line = compact(event);
	for (const auto& socket : _eventStreams)
		if (socket && socket->state() == QAbstractSocket::ConnectedState)
			FakeLichess::line(socket, line);
}

QString FakeLichessServer::playerColor(const Game& game) const
{
	return game.whiteName == username() ? QStringLiteral("white") : QStringLiteral("black");
}

QString FakeLichessServer::colorOf(const Game& game, const QString& user) const
{
	const QString mine = playerColor(game);
	return user == username() ? mine : mine == QLatin1String("white") ? QStringLiteral("black") : QStringLiteral("white");
}

void FakeLichessServer::keepAlive()
{
	auto ping = [](QList<QPointer<QTcpSocket>>& sockets) {
		sockets.removeIf([](const QPointer<QTcpSocket>& s) { return !s || s->state() != QAbstractSocket::ConnectedState; });
		for (const auto& socket : sockets)
			FakeLichess::line(socket, QByteArray());
	};
	ping(_eventStreams);
	if (seekOpen())
		FakeLichess::line(_seek, QByteArray());
	for (Game& game : _games)
		ping(game.streams);
}
