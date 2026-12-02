#pragma once
#include <QDeadlineTimer>
#include <QObject>
#include <QTimer>

// LI-26: the time left for an online game's first move. While a side's first move is awaited, the server's
// state says how long it may take (Lichess's `expiration`: millisToMove, of which idleMillis are gone; 30 s on
// Lichess, rookrelay may give more), and then it aborts the game. Counted down here in whole seconds for the
// side to move's card; ChessConnector owns one.
class FirstMoveTimer : public QObject
{
	Q_OBJECT

public:
	explicit FirstMoveTimer(QObject* parent = nullptr);

	// The server's time left for the first move, in ms, with the game's plies then (0: White's, 1: Black's);
	// msLeft < 0: none is awaited (the countdown stops).
	void start(qint64 msLeft, int ply);
	void stop();
	void freeze(); // the screenshot mode: the countdown stands still (the same scene, the same picture)

	int  secondsLeft() const { return _seconds; } // -1: no first move awaited
	int  ply()         const { return _running ? _ply : -1; } // the plies before the move it waits for
	// It ran out (give or take the network's delay both ways): an abort now is the first move not made in time.
	// Not seconds before: the opponent may abort the game on purpose then (review of #279).
	bool expired() const { return _running && _deadline.remainingTime() <= ExpiredSlackMs; }

signals:
	void secondsLeftChanged();

private:
	static constexpr qint64 ExpiredSlackMs = 500;

	void update();
	void setSeconds(int seconds);

	QTimer _timer;
	QDeadlineTimer _deadline;
	int  _seconds = -1;
	int  _ply = -1;
	bool _running = false;
	bool _frozen = false;
};
