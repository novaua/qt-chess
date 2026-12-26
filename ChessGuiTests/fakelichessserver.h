#pragma once

#include "../ChessQtTests/FakeLichess.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

class QTcpSocket;

// BL-05 step 4c: lichess.org for the UI tests, on 127.0.0.1 (ChessQtTests' FakeLichess underneath),
// QML singleton `FakeLichess` (`import ChessGuiTests`). The player is TesterChess. It keeps what a
// test needs of Lichess: the challenges to the player, the games (their moves, draw offers, how they
// ended), the account's event stream and each game's stream, and answers the app's requests as Lichess
// does (accept, decline, a move, draw yes/no, resign, abort, claim victory, the ongoing games). A
// test plays the other side: challenge(), play(), offerDraw(), endGame(), dropGameStreams(). Open
// streams get a keep-alive line every second, as Lichess sends one every 7 s.
// LI-18 step 5b: in rookrelay mode (QML singleton `FakeRookrelay`) it is a rookrelay server: GET /x/health,
// POST /x/guest (a guest's token), the player a guest named "Player" (its /api/account says kind "guest").
class FakeLichessServer : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString url READ url CONSTANT)
	Q_PROPERTY(QString username READ username CONSTANT)
	// Every request so far, "GET /api/stream/event", "POST /api/board/game/g1/move/e7e5", …
	Q_PROPERTY(QStringList requests READ requests NOTIFY requestsChanged)
	Q_PROPERTY(bool eventStreamOpen READ eventStreamOpen NOTIFY streamsChanged)
	// LI-09: a real-time seek's request is open (POST /api/board/seek: Lichess holds it while it waits).
	Q_PROPERTY(bool seekOpen READ seekOpen NOTIFY streamsChanged)

public:
	explicit FakeLichessServer(QObject* parent = nullptr, bool rookrelay = false);

	QString url() const { return _server.url(); }
	QString username() const { return _rookrelay ? QStringLiteral("Player") : QStringLiteral("TesterChess"); }
	QStringList requests() const { return _server.requests; }
	bool eventStreamOpen() const;
	bool seekOpen() const;

	// A challenge to the player (10+5, casual, rapid): on the event stream now, and again each time it
	// opens, until it is accepted or declined. challengerColor: the challenger's side, "white",
	// "black" or "random" (then the player gets White). variant: Lichess's key ("chess960",
	// "crazyhouse"); startFen: a Chess960 game's start (its game's initialFen; LI-01A stage 2).
	Q_INVOKABLE void challenge(const QString& id, const QString& challenger, int rating, const QString& challengerColor,
	                           const QString& variant = QStringLiteral("standard"), const QString& startFen = {});
	// LI-37: the player's own challenge without a clock (POST /api/challenge/<name>, no clock.limit) is taken; one with a
	// clock is answered 404. The named player accepts it (its game starts: gameStart) or declines it
	// (challengeDeclined). sentChallenge: the one waiting, "" none (answered or canceled).
	// LI-39, rookrelay mode: one with a clock too, its request held open (keepAliveStream) until it is answered.
	Q_INVOKABLE QString sentChallenge() const { return _sentId; }
	Q_INVOKABLE void acceptSent();
	Q_INVOKABLE void declineSent();
	// LI-39, rookrelay mode: a bot online (GET /x/bots, free ones first); rated: its /api/user says "botRated".
	Q_INVOKABLE void addBot(const QString& name, int level, bool playing, bool rated = false);
	Q_INVOKABLE void clearBots() { _bots.clear(); }
	Q_INVOKABLE void setBotRated(const QString& name, bool rated) { _ratedBots.removeAll(name); if (rated) _ratedBots.append(name); }
	// LI-40, rookrelay mode: another player's search that nearly fits the open seek (GET /x/seek/near): joining it
	// starts gameId with its clock; gameId "": it is gone (409). Widening makes the open seek one of any clock.
	Q_INVOKABLE void addNearSeek(const QString& id, const QString& name, int minutes, int increment, const QString& gameId);
	Q_INVOKABLE void clearNearSeeks() { _nearSeeks.clear(); }
	// LI-41, rookrelay mode: who is online (GET /x/online) and the game its TV shows (GET /x/tv; "" none); its site's look
	// (GET /x/theme; "", as at first: 503).
	Q_INVOKABLE void setOnlineNow(int people, int bots, int games, const QString& tvGame) { _people = people; _botsOnline = bots; _tvGames = games; _tvGame = tvGame; }
	Q_INVOKABLE void setSiteTheme(const QString& theme) { _siteTheme = theme; }
	// An unfinished game of the player's, already under way: in /api/account/playing, and its stream
	// starts with these moves (UCI, "e2e4 e7e5"). fen: its position, for the Continue card's picture.
	// variant, startFen: as for challenge().
	Q_INVOKABLE void addOngoingGame(const QString& id, const QString& opponent, const QString& playerColor,
	                                const QString& moves, const QString& fen,
	                                const QString& variant = QStringLiteral("standard"), const QString& startFen = {});
	// LI-14: the game becomes a correspondence game, `days` per move (its gameFull from then on: no clock).
	Q_INVOKABLE void setDaysPerTurn(const QString& gameId, int days);
	// LI-23: the game has no clock (an Unlimited challenge): its gameFull has none, and Your games lists it with the
	// speed "correspondence" and no time left, as rookrelay and Lichess do.
	Q_INVOKABLE void setNoClock(const QString& gameId);
	// LI-26: the game (or the challenge's game, before it is accepted) aborts unless each side's first move comes
	// within `ms`: its states say so as Lichess's do ("expiration": idleMillis, millisToMove) until both have
	// moved. The fake doesn't abort it itself: the test ends it (endGame(id, "aborted", "")).
	Q_INVOKABLE void setFirstMoveTime(const QString& gameId, int ms) { _firstMoveMs.insert(gameId, ms); }
	// LI-20: the game (or the challenge's game, before it is accepted) is rated: its gameFull says so, and its
	// export (GET /game/export/<id>) gives these rating changes once it has ended, after `exportsWithout`
	// exports without them (Lichess still computing them).
	Q_INVOKABLE void setRatingChange(const QString& gameId, int whiteDiff, int blackDiff, int exportsWithout = 0);
	// LI-07: a player's Lichess title ("GM", "BOT", "" none) and rating (0: none) in a game's gameFull from
	// now on. A challenger has the rating of its challenge; TesterChess 1650, the account's rapid rating.
	// LI-11: flair ("activity.lichess", "" none): what POST /api/users says of them; its image is served at
	// flairUrl(flair) (a small WebP, made with Qt's WebP plugin).
	Q_INVOKABLE void setPlayer(const QString& name, const QString& title, int rating, bool provisional,
	                           const QString& flair = {});
	Q_INVOKABLE QString flairUrl(const QString& flair) const { return url() + "/assets/flair/img/" + flair + ".webp"; }
	// LI-30, rookrelay mode: gameFull's "profile": true (a player with an account) for everyone but the guest "Player",
	// until a test says otherwise for a name. Lichess mode never sends it.
	Q_INVOKABLE void setProfile(const QString& name, bool profile) { _profiles.insert(name, profile); }
	// The opponent: a move, a draw offer, or the game's end (status "resign", "mate", "draw", …;
	// winner "white", "black" or "").
	Q_INVOKABLE void play(const QString& gameId, const QString& uciMove);
	Q_INVOKABLE void offerDraw(const QString& gameId);
	Q_INVOKABLE void offerTakeback(const QString& gameId); // LI-25: the opponent asks to take back its move
	// LI-33, rookrelay mode: the player's limits so far (an offer or request made before a rejoin): no draw offer
	// before drawFrom half-moves, this move's takeback request used. The app's own ones set them too.
	Q_INVOKABLE void setOfferLimits(const QString& gameId, int drawFrom, bool takebackUsed);
	Q_INVOKABLE void endGame(const QString& gameId, const QString& status, const QString& winner);
	// The game's stream is cut, and for downMs a new one is refused (503, Lichess restarting).
	Q_INVOKABLE void dropGameStreams(const QString& gameId, int downMs);
	// A line of the server's own on the game's stream, as it is (LI-18 step 5: rookrelay's "opponentLeft").
	Q_INVOKABLE void sendGameLine(const QString& gameId, const QString& json);
	// LI-08: the game's chat (/api/board/game/<id>/chat, GET and POST, also after the game's end). say(): a line of the
	// other side's (`user`) on the game's stream and in the chat GET gives; in rookrelay mode each line has its side,
	// "color" (the player's for the player's name, else the opponent's: LI-30). The app's own POST lands in the chat as
	// the player's line, and echoes on the stream (as chatLine) unless setChatEchoes(false). refuseChat(): the next
	// POSTs are refused with this status and {"error": message}; 0: taken again.
	Q_INVOKABLE void say(const QString& gameId, const QString& user, const QString& text);
	Q_INVOKABLE void setChatEchoes(bool echoes) { _chatEchoes = echoes; }
	Q_INVOKABLE void refuseChat(int status, const QString& message = {});
	Q_INVOKABLE int chatLines(const QString& gameId) const { return int(_games.value(gameId).chat.size()); }
	// LI-09: someone takes the open seek: its game starts (a gameStart of source "lobby" on the event
	// stream, the player White) and its request is closed, as Lichess does; its gameFull has the seek's clock,
	// rating and variant. False without an open seek. LI-40: with `minutes` (needed for a seek of any clock, /x/seek, speed=…) `minutes` +
	// `increment` is its clock; rookrelay names the game in the seek's own answer too.
	Q_INVOKABLE bool pairSeek(const QString& gameId, const QString& opponent, int minutes = 0, int increment = 0);
	// The next seeks are refused with this HTTP status and Lichess's {"error": message}; 0: taken again.
	Q_INVOKABLE void refuseSeeks(int status, const QString& message = {});
	// The list of unfinished games is refused with this HTTP status; 0: given again.
	Q_INVOKABLE void refuseGamesList(int status) { _gamesListRefusal = status; }
	// LI-15: a finished game of the player's in GET /api/games/user/TesterChess (newest first, `max` and `until` as
	// Lichess): SAN moves, the final position (lastFen), a rated Rapid 10+5 begun `minutesAgo`. startFen: a Chess960
	// game's; variant: another one's key. refuseGamesList refuses this list too.
	Q_INVOKABLE void addFinishedGame(const QString& id, const QString& opponent, const QString& playerColor, const QString& sanMoves,
	                                 const QString& lastFen, const QString& status, const QString& winner, int minutesAgo,
	                                 const QString& variant = QStringLiteral("standard"), const QString& startFen = {});
	// LI-13: the next game actions (resign, abort, draw, takeback; not a move) are refused with this HTTP status
	// and Lichess's {"error": message}; 0: taken again.
	Q_INVOKABLE void refuseGameActions(int status, const QString& message = {});
	// LI-24: the player's token is revoked (deleted on the site): the event stream is cut, and every /api/ call
	// from now on is answered 401, as Lichess and rookrelay do; false: taken again.
	Q_INVOKABLE void revokeToken(bool revoked = true);
	// LI-29: the player's account is in kid mode (/api/account's "kid", left out when it is off). The chat paths and
	// the stream go on as for anyone: the app has to keep away from them.
	Q_INVOKABLE void setKidMode(bool on) { _kidMode = on; }
	// How many requests made as `request` the app closed itself ("POST /api/board/seek": a seek canceled).
	Q_INVOKABLE int closedByApp(const QString& request) const { return int(_server.dropped.count(request)); }

	// What the fake has of a game: its moves (UCI, space separated), its status ("" for none).
	Q_INVOKABLE QString moves(const QString& gameId) const;
	Q_INVOKABLE QString status(const QString& gameId) const;
	Q_INVOKABLE bool received(const QString& request) const { return _server.requests.contains(request); }
	Q_INVOKABLE int timesReceived(const QString& request) const { return _server.count(request); }
	// The body of the last request made as `request` ("reason=generic"), "" if none.
	Q_INVOKABLE QString bodyOf(const QString& request) const;

signals:
	void requestsChanged();
	void streamsChanged();

private:
	struct Game
	{
		QString id;
		QString whiteName, blackName;
		QStringList moves;
		QString status = QStringLiteral("started");
		QString winner;
		bool wdraw = false, bdraw = false;
		bool wtakeback = false, btakeback = false; // offerTakeback(): the opponent's request
		int drawFrom = 0; // setOfferLimits (LI-33): the player's
		bool takebackUsed = false;
		QString fen;
		QString variant = QStringLiteral("standard");
		QString initialFen = QStringLiteral("startpos");
		int daysPerTurn = 0; // a correspondence game (setDaysPerTurn)
		bool noClock = false; // setNoClock (LI-23)
		int clockMs = 600000, incrementMs = 5000; // gameFull's clock (a seek's game: the seek's, LI-16)
		bool rated = false;
		qint64 waitingSince = QDateTime::currentMSecsSinceEpoch(); // the last move, or the start (LI-26)
		QList<QPointer<QTcpSocket>> streams;
		QList<QPair<QString, QString>> chat; // LI-08: (user, text), oldest first
	};

	void onRequest(QTcpSocket* socket, const QString& method, const QString& path);
	QByteArray finishedGames(const QString& query) const; // LI-15
	QList<QJsonObject> _finishedGames; // newest first
	void openGameStream(QTcpSocket* socket, const QString& gameId);
	void accept(QTcpSocket* socket, const QString& challengeId);
	void boardAction(QTcpSocket* socket, const QString& gameId, const QStringList& action);
	void chat(QTcpSocket* socket, bool get, const QString& gameId); // LI-08
	QByteArray account() const;
	QByteArray playing() const;
	QJsonObject player(const QString& name) const;
	QByteArray gameFull(const Game& game) const;
	QByteArray gameExport(const Game& game); // LI-20
	QJsonObject gameState(const Game& game) const;
	void sendState(Game& game);
	void sendEvent(const QJsonObject& event);
	QString playerColor(const Game& game) const; // "white" / "black"
	QString colorOf(const Game& game, const QString& user) const; // LI-30: the side of a chat line's user
	void keepAlive();

	LichessTests::FakeLichess _server;
	QHash<QString, QJsonObject> _challenges; // pending, by id: the event stream's "challenge" lines
	QStringList _challengeOrder;
	QString _sentId, _sentTo, _sentColor; // the player's own challenge waiting (LI-37)
	int _sentClockMs = 0, _sentIncrementMs = 0; // LI-39: 0: without a clock
	QPointer<QTcpSocket> _sentSocket;           // its request, held open while it has a clock
	void finishSent(const QByteArray& done);    // {"done": …} on it
	QList<QJsonObject> _bots; // LI-39: as /x/bots lists them
	QStringList _ratedBots;
	struct NearSeek { QString id, name, gameId; int minutes = 0, increment = 0; };
	QList<NearSeek> _nearSeeks; // LI-40
	int _people = 1, _botsOnline = 0, _tvGames = 0; // LI-41
	QString _tvGame, _siteTheme;
	int _sentCount = 0;
	QHash<QString, Game> _games;
	struct Player
	{
		QString title;
		int rating = 0;
		bool provisional = false;
		QString flair; // LI-11
	};
	QHash<QString, Player> _players; // setPlayer(), by name
	QHash<QString, bool> _profiles;  // LI-30: setProfile(), by name
	struct RatingChange // LI-20: setRatingChange()
	{
		int whiteDiff = 0, blackDiff = 0;
		int exportsWithout = 0;
	};
	QHash<QString, RatingChange> _ratingChanges; // by game id
	QHash<QString, int> _firstMoveMs;            // setFirstMoveTime(), by game id
	QList<QPointer<QTcpSocket>> _eventStreams;
	qint64 _streamsDownUntil = 0; // ms since epoch: game streams answer 503 until then
	QPointer<QTcpSocket> _seek;   // the open real-time seek's request
	QString _seekBody;            // and its form
	int _seekRefusal = 0;         // refuseSeeks()
	QString _seekRefusalMessage;
	int _gamesListRefusal = 0;    // refuseGamesList()
	int _actionRefusal = 0;       // refuseGameActions()
	QString _actionRefusalMessage;
	QTimer _keepAlive;
	bool _rookrelay = false; // LI-18 step 5b: rookrelay's own calls, the player a guest
	int _guests = 0;         // POST /x/guest so far
	bool _tokenRevoked = false; // revokeToken()
	bool _kidMode = false;      // setKidMode()
	bool _chatEchoes = true;    // LI-08: the stream sends the app's own chat lines back
	int _chatRefusal = 0;       // refuseChat()
	QString _chatRefusalMessage;
};
