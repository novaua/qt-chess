#include "stdafx.h"
#include "recentgames.h"

#include "OnlineClient.h"
#include "OnlineHub.h"
#include "San.h"

#include <QDebug>
#include <QHash>
#include <algorithm>

// ── OnlineGameResult ─────────────────────────────────────────────────────────

namespace
{
	const QHash<QString, QString>& loserTexts()
	{
		static const QHash<QString, QString> texts = {
			{ QStringLiteral("resign"),    QStringLiteral(" resigned") },
			{ QStringLiteral("outoftime"), QStringLiteral(" ran out of time") },
			{ QStringLiteral("timeout"),   QStringLiteral(" left the game") },
			{ QStringLiteral("noStart"),   QStringLiteral(" didn't move") },
		};
		return texts;
	}
}

OnlineGameResult::OnlineGameResult(const QString& status, const QString& winner)
	: _status(status), _whiteWon(winner == QLatin1String("white")), _blackWon(winner == QLatin1String("black"))
{
}

QString OnlineGameResult::result() const
{
	if (_status == QLatin1String("aborted"))
		return QStringLiteral("*");
	if (!hasWinner())
		return QStringLiteral("1/2-1/2");
	return _whiteWon ? QStringLiteral("1-0") : QStringLiteral("0-1");
}

bool OnlineGameResult::loserKnown() const
{
	return hasWinner() && loserTexts().contains(_status);
}

QString OnlineGameResult::text(const QString& whiteName, const QString& blackName) const
{
	if (_status == QLatin1String("aborted"))
		return QStringLiteral("Game aborted");
	if (loserKnown())
		return (_whiteWon ? blackName : whiteName) + loserTexts().value(_status);
	if (hasWinner())
		return (_whiteWon ? whiteName : blackName)
			+ (_status == QLatin1String("mate") ? QStringLiteral(" wins by checkmate") : QStringLiteral(" wins"));
	if (_status == QLatin1String("stalemate"))
		return QStringLiteral("Draw by stalemate");
	return QStringLiteral("Draw"); // without a winner, e.g. time ran out against a bare king
}

// ── RecentOnlineGame ─────────────────────────────────────────────────────────

std::optional<RecentOnlineGame> RecentOnlineGame::fromJson(const QJsonObject& game, const OnlineClient& client)
{
	const QString id = game.value(QStringLiteral("id")).toString();
	const QString status = game.value(QStringLiteral("status")).toString();
	RecentOnlineGame g;
	g._san = game.value(QStringLiteral("moves")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
	if (id.isEmpty() || g._san.isEmpty() || status == QLatin1String("aborted") || status == QLatin1String("created")
			|| status == QLatin1String("started"))
		return std::nullopt;

	// The export has a player's name, title and flair in "user", the rest beside it.
	auto playerOf = [&](const QString& side) {
		const QJsonObject json = game.value(QStringLiteral("players")).toObject().value(side).toObject();
		QJsonObject merged = json;
		const QJsonObject user = json.value(QStringLiteral("user")).toObject();
		for (auto it = user.begin(); it != user.end(); ++it)
			merged.insert(it.key(), it.value());
		auto player = OnlinePlayer::fromJson(merged);
		player.setFlairUrl(client.flairUrl(user.value(QStringLiteral("flair")).toString()));
		return player;
	};
	const OnlinePlayer white = playerOf(QStringLiteral("white"));
	const OnlinePlayer black = playerOf(QStringLiteral("black"));
	const QString me = client.username();
	const bool isWhite = !me.isEmpty() && white.name().compare(me, Qt::CaseInsensitive) == 0;
	if (!isWhite && (me.isEmpty() || black.name().compare(me, Qt::CaseInsensitive) != 0))
		return std::nullopt;

	const OnlineServer& server = client.server();
	const QString variant = game.value(QStringLiteral("variant")).toString(QStringLiteral("standard"));
	g._playable = server.playsVariant(variant);
	if (variant != QLatin1String("standard"))
		g._variantName = OnlineClient::variantName(variant);

	auto nameOf = [](const OnlinePlayer& p) { return p.name().isEmpty() ? QStringLiteral("Anonymous") : p.name(); };
	const OnlineGameResult result(status, game.value(QStringLiteral("winner")).toString());
	const QJsonObject clock = game.value(QStringLiteral("clock")).toObject(); // in seconds here
	GameRecord& r = g._record;
	r.id = GameRecord::onlineRecordId(server.id(), id);
	r.kind = QStringLiteral("online");
	r.finished = true;
	r.startedAt = QDateTime::fromMSecsSinceEpoch(game.value(QStringLiteral("createdAt")).toInteger());
	const qint64 ended = game.value(QStringLiteral("lastMoveAt")).toInteger();
	r.finishedAt = ended > 0 ? QDateTime::fromMSecsSinceEpoch(ended) : r.startedAt;
	r.playerPlaysWhite = isWhite;
	r.opponentName = nameOf(isWhite ? black : white);
	r.clockLimitSec = clock.value(QStringLiteral("initial")).toInt();
	r.clockIncSec = clock.value(QStringLiteral("increment")).toInt();
	r.fen = game.value(QStringLiteral("lastFen")).toString();
	r.result = result.result();
	r.resultText = result.text(nameOf(white), nameOf(black));
	if (variant == QLatin1String("chess960")) {
		const QString startFen = OnlineClient::startFenOf(game);
		r.start = startFen.isEmpty() ? Chess::StartPosition::Chess960(Chess::StartPosition::StandardNumber) // "startpos": #518
		                             : Chess::StartPosition::FromFen(startFen.toStdString());
		if (r.start)
			r.setStartPosition(*r.start);
	}
	r.online = OnlineGameInfo(server.id(), server.name(), server.gameUrl(id), id, game.value(QStringLiteral("rated")).toBool(),
		game.value(QStringLiteral("speed")).toString(), game.value(QStringLiteral("daysPerTurn")).toInt(), white, black);
	return g;
}

QVariantMap RecentOnlineGame::toVariant() const
{
	QVariantMap map = _record.toVariant();
	map[QStringLiteral("plyCount")] = (int)_san.size();
	map[QStringLiteral("variantName")] = _variantName;
	map[QStringLiteral("canOpen")] = canOpen();
	return map;
}

std::optional<GameRecord> RecentOnlineGame::record() const
{
	if (!canOpen())
		return std::nullopt;
	Chess::SanReader reader(*_record.start);
	for (const QString& san : _san) {
		if (!reader.Play(san.toStdString())) {
			qWarning() << "RecentOnlineGame:" << _record.id << "can't play" << san << "after" << reader.UciMoves().size() << "half-moves";
			return std::nullopt;
		}
	}
	GameRecord r = _record;
	for (const std::string& uci : reader.UciMoves())
		r.moves.append(QString::fromStdString(uci));
	r.fen = QString::fromStdString(reader.MakeFen());
	return r;
}

// ── RecentGames ──────────────────────────────────────────────────────────────

RecentGames::RecentGames(OnlineHub* hub, QObject* parent)
	: QObject(parent)
	, _hub(hub)
{
	connect(_hub, &OnlineHub::currentChanged, this, &RecentGames::follow);
	follow();
}

void RecentGames::follow()
{
	if (_client == _hub->current())
		return;
	if (_client)
		disconnect(_client, nullptr, this, nullptr);
	_client = _hub->current();
	if (_client)
		connect(_client, &OnlineClient::recentGamesChanged, this, &RecentGames::rebuild);
	rebuild();
}

void RecentGames::rebuild()
{
	QList<RecentOnlineGame> games;
	QVariantList rows;
	if (_client)
		for (const QJsonObject& json : _client->recentGames())
			if (const auto game = RecentOnlineGame::fromJson(json, *_client)) {
				games.append(*game);
				rows.append(game->toVariant());
			}
	_games = games;
	if (rows == _rows)
		return; // e.g. only loading: the cards stay
	_rows = rows;
	emit gamesChanged();
}

std::optional<RecentOnlineGame> RecentGames::find(const QString& recordId) const
{
	const auto it = std::find_if(_games.begin(), _games.end(), [&](const RecentOnlineGame& g) { return g.recordId() == recordId; });
	return it == _games.end() ? std::nullopt : std::optional(*it);
}
