#pragma once
#include <QObject>
#include <QString>
#include <optional>

#include "Game.h"
#include "engineworker.h"
#include "gamelibrary.h"
#include "robotcharacter.h"

class CharacterList;
class EngineList;
class QThread;

// One robot at the board (BL-52): who plays there (a level or a character), on which engine, and that engine's
// worker on its own thread. It never sees the app's Game: ask() gets a copy of the moves, moveFound() gives the
// answer, and ChessConnector plays it.
class RobotSeat : public QObject
{
	Q_OBJECT

public:
	explicit RobotSeat(QObject* parent = nullptr) : QObject(parent) {}
	~RobotSeat() override; // waits for the engines' threads (waitForStopped)

	void setEngines(EngineList* engines) { _engineList = engines; }
	void setCharacters(CharacterList* characters) { _characters = characters; }

	// Who plays the next game: a character, or (none) a level, on that engine of `Engines` ("": the one used now).
	void sit(const std::optional<RobotCharacter>& character, const QString& engineId);
	void beginGame(int level); // a new game of whoever sits here; its engine from its first ply (start)
	// A kept game goes on: its engines so far (start adds a stretch when another one goes on).
	void resumeGame(const std::optional<RobotCharacter>& character, const GameCharacter& gameCharacter, int level,
	                const RobotEngines& engines, const QString& engineId);
	void showEngines(const RobotEngines& engines, const QString& engineId); // a replayed game's
	void leave(); // no character here: a game without a robot

	int level() const { return _level; }
	const std::optional<RobotCharacter>& character() const { return _character; }
	const GameCharacter& gameCharacter() const { return _gameCharacter; }
	const RobotEngines& engines() const { return _engines; }
	RobotSide side() const { return RobotSide(_character ? 0 : _level, _gameCharacter, _engines); } // for the record
	QString engineId() const { return _engineId; }
	// The character's when its engine or its network was taken off the list during the game; 0: it can play.
	int replacingLevel() const;

	// The engine's thread. `ply`: where the game is, the start of the stretch of an engine that is new to it.
	void start(const Chess::StartPosition& position, int ply, bool useFen);
	// Stops the robot without waiting for it (BL-16): its thread, a child of this seat, finishes on its own and is
	// deleted then. Only the app's exit waits for the stopped ones (waitForStopped).
	void stop();
	void waitForStopped();
	bool isRunning() const { return _worker != nullptr; }

	void ask(const Chess::MovesHistory& history, int maxMoveMs); // its turn; maxMoveMs: its clock (0: none)
	void dropAnswer();  // the answer awaited is no longer wanted (a takeback)
	void answerDone();  // its move is on the board, or none is coming
	bool isThinking() const { return _thinking; } // from ask() until answerDone(): also while the answer waits for the board
	int  request() const { return _request; }

signals:
	void moveFound(const QString& move); // UCI; only the answer to the last ask()
	void moveFailed(const QString& message, const QString& details);
	void thinkingChanged();
	void enginesChanged(); // engines(), engineId()

private:
	void onMoveFound(int request, const QString& move);
	void onMoveError(int request, const QString& message, const QString& details);

	EngineList* _engineList = nullptr;    // BL-06
	CharacterList* _characters = nullptr; // BL-54

	int _level = Chess::EngineLevel().Level();
	std::optional<RobotCharacter> _character; // who plays now; none: _level
	GameCharacter _gameCharacter;             // who the game was begun against (the record's `character`)
	RobotEngines _engines;                    // the engines of this game (the record's `engines`)
	QString _engineId;                        // the one playing now, in `Engines` ("": the one used now)

	QThread* _thread = nullptr;
	EngineWorker* _worker = nullptr;
	int  _request = 0; // the answer we wait for; older ones are dropped
	bool _thinking = false;
};
