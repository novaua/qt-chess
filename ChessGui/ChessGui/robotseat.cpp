#include "stdafx.h"
#include "robotseat.h"
#include "characterlist.h"
#include "enginelist.h"

#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QThread>

Q_STATIC_LOGGING_CATEGORY(robotTiming, "chess.timing", QtInfoMsg) // frametrace.h's, without its Qt Quick

RobotSeat::~RobotSeat()
{
	stop();
	waitForStopped();
}

void RobotSeat::sit(const std::optional<RobotCharacter>& character, const QString& engineId)
{
	_character = character;
	_engineId = engineId;
}

void RobotSeat::beginGame(int level)
{
	_level = level;
	_engines = RobotEngines();
	_gameCharacter = _character ? GameCharacter(_character->id(), _character->name()) : GameCharacter();
}

void RobotSeat::resumeGame(const std::optional<RobotCharacter>& character, const GameCharacter& gameCharacter, int level,
                           const RobotEngines& engines, const QString& engineId)
{
	sit(character, engineId);
	_level = level;
	_engines = engines;
	_gameCharacter = gameCharacter;
}

void RobotSeat::showEngines(const RobotEngines& engines, const QString& engineId)
{
	_engines = engines;
	_engineId = engineId;
	emit enginesChanged();
}

void RobotSeat::leave()
{
	_character.reset();
	_gameCharacter = GameCharacter();
}

int RobotSeat::replacingLevel() const
{
	return _character && _characters && _characters->engineFor(*_character).isEmpty() ? _character->level() : 0;
}

void RobotSeat::start(const Chess::StartPosition& position, int ply, bool useFen)
{
	const auto mode = useFen ? Chess::PositionMode::FenWindow : Chess::PositionMode::StartPos;
	Chess::PlayStyle style = _character ? _character->style() : Chess::EngineLevel(_level).Style();
	if (style.UsesPolicy()) // BL-54: Maia's network file, on the engine it was added to
		style.WithNetwork(_characters->networkFor(*_character).toStdString());
	ENGINE_TRACE("start thread:" << style.Name() << (useFen ? "FenWindow" : "StartPos"));
	// BL-06: the game's engine (step 3: chosen at the setup, kept by Rematch and Continue; the engine used now
	// when it can't be used), kept for this game (its record, its PGN, the robot's card). One that isn't the
	// engine playing so far (a Continue without it) begins a stretch of its own.
	const EngineList::GameEngine engine = _engineList ? _engineList->gameEngine(_engineId) : EngineList::GameEngine();
	const QString enginePath = engine.path();
	if (_engineList) { // the process starts with its first move, and again after a crash
		_engineList->keepForThisRun(enginePath);
		if (style.UsesPolicy())
			_engineList->keepForThisRun(_characters->networkFor(*_character));
	}
	const RobotEngine robot(engine.name(), engine.author(), engine.bundled());
	RobotEngines engines = _engines;
	const RobotEngine was = engines.current();
	if (engines.isEmpty() || was.bundled() != robot.bundled() || (!robot.bundled() && (was.name() != robot.name() || was.author() != robot.author())))
		engines.append(robot, engines.isEmpty() ? 0 : ply);
	showEngines(engines, engine.id());
	qInfo().noquote() << QStringLiteral("[Robot] a game as %1 against %2 (%3)")
		.arg(QString::fromStdString(style.Name()), robot.shownName(), enginePath.isEmpty() ? QStringLiteral("bundled") : enginePath);
	_worker = new EngineWorker(style, mode, position, enginePath);
	_thread = new QThread(this);
	_worker->moveToThread(_thread);

	connect(_worker, &EngineWorker::moveFound, this, &RobotSeat::onMoveFound);
	connect(_worker, &EngineWorker::moveError, this, &RobotSeat::onMoveError);

	// Destroy the worker on the engine thread when it finishes.
	// Qt processes QEvent::DeferredDelete after emitting finished(), so QProcess
	// is destroyed on its owning thread: no cross-thread QObject event assertion.
	connect(_thread, &QThread::finished, _worker, &QObject::deleteLater);

	_thread->start();
}

void RobotSeat::stop()
{
	if (!_thread)
		return;

	++_request; // an answer still on its way belongs to the old game: drop it
	ENGINE_TRACE("stop thread: was thinking" << _thinking << ", next answer must be" << _request + 1);

	// The old engine's answers no longer reach this game (the request number drops one already queued).
	disconnect(_worker, nullptr, this, nullptr);

	// Don't wait for the thread (BL-16): inside the engine's UCI start it can't be stopped, and the
	// window froze up to a second here (BL-11). It finishes on its own: the worker is deleted on it
	// (finished -> deleteLater), then the thread here. Never QThread::terminate() (TerminateThread):
	// the thread can die inside the heap or the log lock and leave it held (BL-15).
	QThread* thread = _thread;
	QElapsedTimer stopping;
	stopping.start();
	connect(thread, &QThread::finished, this, [stopping] {
		if (stopping.elapsed() > 20)
			qCInfo(robotTiming).noquote() << QStringLiteral("[Timing] engine stop: the old engine finished %1 ms later (not waited for)").arg(stopping.elapsed());
	});
	connect(thread, &QThread::finished, thread, &QObject::deleteLater); // before quit(): it may finish at once

	// Stop the search: the process is terminated through its own handle (BL-15); a request that
	// has not started yet gives up. Never touch QProcess here: it belongs to the engine thread.
	_worker->killEngine();
	thread->quit();
	_thread = nullptr;
	_worker = nullptr;

	_thinking = false;
	emit thinkingChanged();
}

// The app's exit: a running QThread must not be destroyed (it aborts the process). The stopped
// engines' threads are this seat's children until they finish (finished -> deleteLater); a stop
// ends even an engine's start at once (BL-16 review), so they are done in a few ms. Up to 3 s for
// all of them; one still running then is left behind (detached), as before.
void RobotSeat::waitForStopped()
{
	const QDeadlineTimer deadline(3000);
	for (QThread* thread : findChildren<QThread*>(Qt::FindDirectChildrenOnly)) {
		if (thread->wait(deadline))
			continue;
		qWarning() << "Engine thread did not stop within 3 s; leaving it behind";
		thread->setParent(nullptr); // the seat must not delete it
	}
}

void RobotSeat::ask(const Chess::MovesHistory& history, int maxMoveMs)
{
	_thinking = true;
	emit thinkingChanged();
	auto worker = _worker;
	const int request = ++_request;
	ENGINE_TRACE("ask: request" << request << "," << history.size() << "plies, worker" << (const void*)worker);
	const bool posted = QMetaObject::invokeMethod(worker,
		[worker, request, history, maxMoveMs] { worker->findMove(request, history, maxMoveMs); }, Qt::QueuedConnection);
	ENGINE_TRACE("ask: request" << request << (posted ? "posted" : "NOT posted"));
	Q_UNUSED(posted);
}

void RobotSeat::dropAnswer()
{
	++_request;
	if (_thinking)
		answerDone();
}

void RobotSeat::answerDone()
{
	_thinking = false;
	emit thinkingChanged();
}

void RobotSeat::onMoveFound(int request, const QString& move)
{
	if (request != _request) {
		ENGINE_TRACE("answer" << move << "to request" << request << "dropped: waiting for" << _request
			<< ", thinking" << _thinking);
		return;
	}
	emit moveFound(move);
}

void RobotSeat::onMoveError(int request, const QString& message, const QString& details)
{
	if (request != _request) {
		ENGINE_TRACE("error to request" << request << "dropped: waiting for" << _request
			<< ", thinking" << _thinking);
		return;
	}
	emit moveFailed(message, details);
}
