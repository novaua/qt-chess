#pragma once

#include <QDate>
#include <QString>
#include <optional>
#include <string>
#include <vector>
#include "StartPosition.h"

struct GameRecord;
class OnlineGameInfo;
class RobotEngines;
class GameCharacter;
class RobotSide;

// A game as PGN (BL-19): the tags that say what game it was, then its moves in SAN. The game on the
// board (ChessConnector::pgn) and a kept game (a Games card's Export PGN) are both written by it, so
// the two say the same about the same game.
//
// Tags: the seven of the PGN standard (Event, Site, Date, Round, White, Black, Result), then the
// robot's Elo (WhiteElo or BlackElo; the player's in a rated game: the rating before it, BL-19 step 5) and
// TimeControl ("300+2", "-" for none; left out for the Lichess game on the board: Lichess's own PGN has it;
// a kept Lichess game has its players' Elo and its TimeControl, LI-14, and a rated one's WhiteRatingDiff and
// BlackRatingDiff once they came, "+8" / "-8" as Lichess writes them, LI-20). A Chess960
// game (LI-01A) adds Variant "Chess960", SetUp "1" and its start FEN, as lichess.org writes them.
class GamePgn
{
public:
	GamePgn(const QString& white, const QString& black, std::vector<std::string> sanMoves);

	// A kept game of the active profile, whose name is playerName. Empty when its moves can't be
	// played (a damaged record).
	static std::optional<GamePgn> ofRecord(const GameRecord& record, const QString& playerName);

	void setDate(const QDate& date) { _date = date; }
	void setResult(const QString& result) { _result = result; } // "1-0", "0-1", "1/2-1/2"; "" while unfinished ("*")
	// vs the robot: the Event names the level, the robot's tag its engine (BL-06); the level's Elo is tagged
	// for the bundled engine only.
	void setRobot(int level, bool robotPlaysWhite, const RobotEngines& engine);
	// vs a character (BL-54): "Casual game vs Ember", the robot's tag "Ember (Stockfish 17.1)", never an Elo.
	void setCharacter(const GameCharacter& character, bool robotPlaysWhite, const RobotEngines& engine);
	// BL-52, robot vs robot: "Ember (Stockfish 17.1)", "Stockfish 17.1 level 3"; a level's Elo as in setRobot.
	void setRobots(const RobotSide& white, const RobotSide& black);
	void setTwoPlayers();                            // two players at this computer
	void setPlayerElo(int elo, bool playerPlaysWhite); // the player's rating before a rated game (after setRobot)
	void setOnlineGame(const QString& url);          // Site: the game's page on its server
	// LI-14: a kept online game: Site (its page), the Event as lichess.org names it ("Rated Rapid game", a
	// Chess960 one "Rated Chess960 game"), both players' ratings from before the game and their changes when
	// known (LI-20). Its TimeControl is the record's (setTimeControl).
	void setOnlineRecord(const OnlineGameInfo& info, bool chess960);
	void setTimeControl(int limitSec, int incSec);   // a local game's clock; 0 and 0: none
	void setStartPosition(const Chess::StartPosition& start); // a Chess960 one is tagged

	QString event() const { return _event; }
	QString timeControl() const { return _timeControl; }
	int whiteElo() const { return _whiteElo; }
	int blackElo() const { return _blackElo; }
	std::optional<int> whiteRatingDiff() const { return _whiteRatingDiff; }
	std::optional<int> blackRatingDiff() const { return _blackRatingDiff; }

	QString text() const;     // the whole game, ending with a newline
	QString fileName() const; // e.g. "Alice vs Bob 2026-10-29.pgn", without characters Windows refuses

private:
	QString _white;
	QString _black;
	std::vector<std::string> _san;
	QString _event = QStringLiteral("Casual game");
	QString _site = QStringLiteral("Chess++");
	QDate   _date;
	QString _result;
	QString _timeControl; // "" = no tag
	int _whiteElo = 0;    // 0 = no tag
	int _blackElo = 0;
	std::optional<int> _whiteRatingDiff; // none = no tag (LI-20)
	std::optional<int> _blackRatingDiff;
	QString _chess960Fen; // "" = the standard game
};
