#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <deque>
#include <functional>

// BL-14 (docs/BL-14-MovePacingPlan.md): holds the moves that come from outside — the robot's
// answer, the Lichess opponent's move — and lets them through one at a time, only when the board is
// idle: the page has settled and isn't turning (setStageReady), the last slide is over plus a short
// pause (moveShown), and the robot's answer also waits a little longer so it doesn't look instant.
// ChessConnector owns one and plays each move when release() comes, then calls moveShown().
class MoveGate : public QObject
{
	Q_OBJECT

public:
	enum class Source { Robot, Online };

	struct Timing {
		int slideMs = 250;    // Theme.slow: one piece's slide
		int pauseMs = 150;    // a beat after the slide
		int robotMinMs = 400; // the robot's answer never comes right after the player's move
	};

	explicit MoveGate(QObject* parent = nullptr);

	void setTiming(const Timing& timing);
	Timing timing() const { return _timing; }
	// LI-06: false in a real-time Lichess game, where our clock runs on Lichess while a move waits:
	// the opponent's moves then don't wait for the board (only for the page, setStageReady).
	void setHoldOnline(bool hold);
	// BL-52, robot vs robot: each move at least `ms` after the one before (0: a game with a player, robotMinMs), and
	// nothing is let through while paused (also a review).
	void setRobotPace(int ms);
	void setPaused(bool paused);
	void setStageReady(bool ready);       // the page has settled and the board isn't turning
	void moveShown(bool byRobot = false); // a move was played, or the pieces slide (a takeback): the board is busy for slideMs + pauseMs
	void playerMoveShown();               // the player's own move: as moveShown(), but a real-time opponent's reply needn't wait for it
	void push(const QString& uciMove, Source source);
	void push(const QStringList& uciMoves, Source source); // together: more than two make one batch
	void releaseAll();                    // let everything held through now (the board is about to show another position)
	void clear();                         // new game, takeback, leaving the game, review
	bool holding() const { return !_queue.empty(); }
	bool isIdle() const;                  // nothing waits and the board has settled
	bool stageReady() const { return _stageReady; }

	// Tests: the time now comes from this clock (ms); call tick() after moving it forward.
	void setClock(std::function<qint64()> clock);
	void tick();

signals:
	void release(const QString& uciMove, MoveGate::Source source);
	void releaseBatch(const QStringList& uciMoves); // a Lichess resync (more than two at once): all at once
	void idle(); // nothing waits and the board has settled

private:
	struct HeldMove { QString uciMove; Source source; };
	qint64 allowedAt(Source source) const;
	void updateBusy();
	void releaseFront(qint64 now); // one move, or all of them for a resync

	Timing _timing;
	std::deque<HeldMove> _queue;
	QTimer _timer;
	QElapsedTimer _elapsed;
	std::function<qint64()> _clock;
	qint64 _busyUntil = 0;
	qint64 _otherBusyUntil = 0; // as _busyUntil, without the player's own moves (setHoldOnline(false))
	qint64 _robotEarliest = 0;
	qint64 _shownAt = 0;       // when the last move was shown
	qint64 _otherShownAt = 0;  // when the last move or slide that wasn't the player's own move was shown
	qint64 _playerShownAt = 0; // when the player's last move was shown
	bool _stageReady = false;
	bool _holdOnline = true;
	bool _wasIdle = false;
	bool _paused = false;
	int  _robotPaceMs = 0;
};
