#include "stdafx.h"
#include "gamepgn.h"

#include "gamelibrary.h"
#include "EngineLevel.h"
#include "Game.h"
#include "San.h"

#include <QRegularExpression>

GamePgn::GamePgn(const QString& white, const QString& black, std::vector<std::string> sanMoves)
	: _white(white), _black(black), _san(std::move(sanMoves))
{
}

std::optional<GamePgn> GamePgn::ofRecord(const GameRecord& record, const QString& playerName)
{
	const auto game = record.replay();
	if (!game)
		return std::nullopt;
	QString player = playerName;
	QString opponent = record.opponentName.isEmpty() ? QStringLiteral("Guest") : record.opponentName;
	if (record.isOnline()) { // LI-14: the server's names, as lichess.org's PGN has them
		const QString me = record.online.player(record.playerPlaysWhite).name();
		const QString them = record.online.player(!record.playerPlaysWhite).name();
		if (!me.isEmpty())
			player = me;
		opponent = !them.isEmpty() ? them : record.opponentName.isEmpty() ? QStringLiteral("Anonymous") : record.opponentName;
	}
	GamePgn pgn(record.playerPlaysWhite ? player : opponent,
	            record.playerPlaysWhite ? opponent : player,
	            Chess::Game::FormatHistorySan(game->GetGameRecord(), game->GetStartPosition()));
	pgn.setStartPosition(game->GetStartPosition());
	pgn.setDate(record.startedAt.date());
	pgn.setResult(record.result);
	if (record.isOnline()) {
		pgn.setOnlineRecord(record.online, record.chess960());
	} else if (record.kind == QLatin1String("computer")) {
		if (record.character.isNone())
			pgn.setRobot(record.level, !record.playerPlaysWhite, record.engines);
		else
			pgn.setCharacter(record.character, !record.playerPlaysWhite, record.engines);
		if (record.rated)
			pgn.setPlayerElo(record.ratingBefore, record.playerPlaysWhite);
	} else if (record.isRobots())
		pgn.setRobots(record.white, record.black);
	else
		pgn.setTwoPlayers();
	pgn.setTimeControl(record.clockLimitSec, record.clockIncSec);
	return pgn;
}

void GamePgn::setRobot(int level, bool robotPlaysWhite, const RobotEngines& engine)
{
	const Chess::EngineLevel robot(level);
	_event = QStringLiteral("Casual game vs the robot, level %1 (%2)").arg(robot.Level()).arg(QString::fromUtf8(robot.Name()));
	// BL-06: the engine plays ("Stockfish 17.1"; step 3: "Lc0 v0.32.1, then Stockfish 17.1" after a Continue without it)
	(robotPlaysWhite ? _white : _black) = engine.shownName();
	// The levels' Elo is the bundled Stockfish's: another engine's game has none.
	const int elo = engine.bundled() ? robot.DisplayElo() : 0;
	_whiteElo = robotPlaysWhite ? elo : 0;
	_blackElo = robotPlaysWhite ? 0 : elo;
}

void GamePgn::setCharacter(const GameCharacter& character, bool robotPlaysWhite, const RobotEngines& engine)
{
	_event = QStringLiteral("Casual game vs %1").arg(character.name());
	(robotPlaysWhite ? _white : _black) = QStringLiteral("%1 (%2)").arg(character.name(), engine.shownName());
	_whiteElo = _blackElo = 0; // nobody has measured it
}

void GamePgn::setRobots(const RobotSide& white, const RobotSide& black)
{
	_event = QStringLiteral("Casual robot vs robot game");
	auto name = [](const RobotSide& side) {
		return side.character().isNone() ? side.name()
			: QStringLiteral("%1 (%2)").arg(side.character().name(), side.engines().shownName());
	};
	auto elo = [](const RobotSide& side) {
		return side.character().isNone() && side.engines().bundled() ? Chess::EngineLevel(side.level()).DisplayElo() : 0;
	};
	_white = name(white);
	_black = name(black);
	_whiteElo = elo(white);
	_blackElo = elo(black);
}

void GamePgn::setPlayerElo(int elo, bool playerPlaysWhite)
{
	(playerPlaysWhite ? _whiteElo : _blackElo) = elo;
}

void GamePgn::setTwoPlayers()
{
	_event = QStringLiteral("Casual two-player game");
	_whiteElo = _blackElo = 0;
}

void GamePgn::setOnlineGame(const QString& url)
{
	_site = url;
	_timeControl.clear();
}

void GamePgn::setOnlineRecord(const OnlineGameInfo& info, bool chess960)
{
	_site = info.url();
	// lichess.org names a variant's game by the variant ("Rated Chess960 game"), a standard one by its speed.
	QString kind = chess960 ? QStringLiteral("Chess960") : info.speed();
	if (!kind.isEmpty())
		kind = kind.left(1).toUpper() + kind.mid(1) + QLatin1Char(' ');
	_event = (info.rated() ? QStringLiteral("Rated ") : QStringLiteral("Casual ")) + kind + QStringLiteral("game");
	_whiteElo = info.player(true).rating();
	_blackElo = info.player(false).rating();
	const OnlinePlayer& white = info.player(true);
	const OnlinePlayer& black = info.player(false);
	_whiteRatingDiff = white.hasRatingDiff() ? std::optional<int>(white.ratingDiff()) : std::nullopt;
	_blackRatingDiff = black.hasRatingDiff() ? std::optional<int>(black.ratingDiff()) : std::nullopt;
}

void GamePgn::setTimeControl(int limitSec, int incSec)
{
	_timeControl = limitSec > 0 || incSec > 0 ? QStringLiteral("%1+%2").arg(limitSec).arg(incSec)
	                                          : QStringLiteral("-");
}

void GamePgn::setStartPosition(const Chess::StartPosition& start)
{
	_chess960Fen = start.IsChess960() ? QString::fromStdString(start.Fen()) : QString();
}

QString GamePgn::text() const
{
	const QString result = _result.isEmpty() ? QStringLiteral("*") : _result;
	auto tag = [](const char* name, const QString& value) {
		return Chess::PgnTag{ name, value.toStdString() };
	};
	std::vector<Chess::PgnTag> tags = {
		tag("Event",  _event),
		tag("Site",   _site),
		tag("Date",   _date.isValid() ? _date.toString(QStringLiteral("yyyy.MM.dd")) : QStringLiteral("????.??.??")),
		tag("Round",  QStringLiteral("-")),
		tag("White",  _white),
		tag("Black",  _black),
		tag("Result", result),
	};
	if (!_chess960Fen.isEmpty())
		tags.push_back(tag("Variant", QStringLiteral("Chess960")));
	if (_whiteElo > 0)
		tags.push_back(tag("WhiteElo", QString::number(_whiteElo)));
	if (_blackElo > 0)
		tags.push_back(tag("BlackElo", QString::number(_blackElo)));
	// As Lichess writes them: "+8", "-8", "+0".
	auto diff = [](int d) { return (d >= 0 ? QStringLiteral("+") : QString()) + QString::number(d); };
	if (_whiteRatingDiff)
		tags.push_back(tag("WhiteRatingDiff", diff(*_whiteRatingDiff)));
	if (_blackRatingDiff)
		tags.push_back(tag("BlackRatingDiff", diff(*_blackRatingDiff)));
	if (!_timeControl.isEmpty())
		tags.push_back(tag("TimeControl", _timeControl));
	if (!_chess960Fen.isEmpty()) {
		tags.push_back(tag("SetUp", QStringLiteral("1")));
		tags.push_back(tag("FEN", _chess960Fen));
	}
	return QString::fromStdString(Chess::FormatPgn(tags, _san, result.toStdString()));
}

QString GamePgn::fileName() const
{
	QString name = _white + QStringLiteral(" vs ") + _black
		+ (_date.isValid() ? QLatin1Char(' ') + _date.toString(Qt::ISODate) : QString())
		+ QStringLiteral(".pgn");
	static const QRegularExpression notInFileNames(QStringLiteral("[<>:\"/\\\\|?*]"));
	return name.replace(notInFileNames, QStringLiteral("_"));
}
