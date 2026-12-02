#include "firstmovetimer.h"

FirstMoveTimer::FirstMoveTimer(QObject* parent)
	: QObject(parent)
{
	_timer.setInterval(250); // the shown second changes close to when it should
	connect(&_timer, &QTimer::timeout, this, &FirstMoveTimer::update);
}

void FirstMoveTimer::start(qint64 msLeft, int ply)
{
	if (msLeft < 0) {
		stop();
		return;
	}
	_deadline = QDeadlineTimer(msLeft);
	_ply = ply;
	_running = true;
	if (!_frozen)
		_timer.start();
	update();
}

void FirstMoveTimer::stop()
{
	_running = false;
	_timer.stop();
	setSeconds(-1);
}

void FirstMoveTimer::freeze()
{
	_frozen = true;
	_timer.stop();
}

void FirstMoveTimer::update()
{
	if (!_running)
		return;
	const qint64 ms = qMax<qint64>(0, _deadline.remainingTime());
	setSeconds(int((ms + 999) / 1000));
	if (ms == 0)
		_timer.stop(); // it stays at 0 until the server ends the game
}

void FirstMoveTimer::setSeconds(int seconds)
{
	if (_seconds == seconds)
		return;
	_seconds = seconds;
	emit secondsLeftChanged();
}
