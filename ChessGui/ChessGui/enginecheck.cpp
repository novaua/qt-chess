#include "stdafx.h"
#include "enginecheck.h"

#include "Game.h"
#include "StartPosition.h"
#include "UciConnector.h"

#include <QDeadlineTimer>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>
#include <QThread>

// ── EngineCheckResult ────────────────────────────────────────────────────────

bool EngineCheckResult::sameFile(const QFileInfo& file) const
{
	return file.isFile() && file.size() == _fileSize && file.lastModified().toUTC() == _fileModified.toUTC();
}

static QString seconds(int ms)
{
	return QString::number(ms / 1000.0, 'f', 1) + QStringLiteral(" s");
}

QString EngineCheckResult::abilities() const
{
	QStringList parts;
	parts << (_chess960 ? QStringLiteral("Chess960") : QStringLiteral("no Chess960"));
	if (_strengthLimit)
		parts << (_eloMin > 0 && _eloMax > 0 ? QStringLiteral("strength limit %1–%2").arg(_eloMin).arg(_eloMax)
		                                      : QStringLiteral("strength limit"));
	else
		parts << QStringLiteral("no strength limit");
	if (!_multiPv)
		parts << QStringLiteral("no MultiPV");
	if (_firstMoveMs > 0)
		parts << QStringLiteral("started in %1, first move in %2").arg(seconds(_startMs), seconds(_firstMoveMs));
	return parts.join(QStringLiteral(" · "));
}

QJsonObject EngineCheckResult::toJson() const
{
	QJsonObject o;
	o[QStringLiteral("ok")] = _ok;
	if (!_ok) {
		o[QStringLiteral("step")] = _failedStep;
		o[QStringLiteral("error")] = _error;
	}
	o[QStringLiteral("at")] = _checkedAt.toUTC().toString(Qt::ISODate);
	o[QStringLiteral("size")] = _fileSize;
	o[QStringLiteral("modified")] = _fileModified.toUTC().toString(Qt::ISODateWithMs);
	o[QStringLiteral("chess960")] = _chess960;
	o[QStringLiteral("multiPv")] = _multiPv;
	o[QStringLiteral("takesNetworks")] = _takesNetworks;
	if (_strengthLimit) {
		QJsonObject elo;
		elo[QStringLiteral("min")] = _eloMin;
		elo[QStringLiteral("max")] = _eloMax;
		o[QStringLiteral("elo")] = elo;
	} else {
		o[QStringLiteral("elo")] = QJsonValue::Null;
	}
	o[QStringLiteral("startMs")] = _startMs;
	o[QStringLiteral("firstMoveMs")] = _firstMoveMs;
	return o;
}

EngineCheckResult EngineCheckResult::fromJson(const QJsonObject& o)
{
	EngineCheckResult r;
	r._ok = o.value(QStringLiteral("ok")).toBool(false);
	r._failedStep = o.value(QStringLiteral("step")).toString();
	r._error = o.value(QStringLiteral("error")).toString();
	r._checkedAt = QDateTime::fromString(o.value(QStringLiteral("at")).toString(), Qt::ISODate);
	r._fileSize = o.value(QStringLiteral("size")).toInteger(0);
	r._fileModified = QDateTime::fromString(o.value(QStringLiteral("modified")).toString(), Qt::ISODateWithMs);
	r._chess960 = o.value(QStringLiteral("chess960")).toBool(false);
	r._multiPv = o.value(QStringLiteral("multiPv")).toBool(false);
	r._takesNetworks = o.value(QStringLiteral("takesNetworks")).toBool(false);
	const QJsonObject elo = o.value(QStringLiteral("elo")).toObject();
	r._strengthLimit = !elo.isEmpty();
	r._eloMin = elo.value(QStringLiteral("min")).toInt(0);
	r._eloMax = elo.value(QStringLiteral("max")).toInt(0);
	r._startMs = o.value(QStringLiteral("startMs")).toInt(0);
	r._firstMoveMs = o.value(QStringLiteral("firstMoveMs")).toInt(0);
	return r;
}

EngineCheckResult EngineCheckResult::failed(const QString& step, const QString& error)
{
	EngineCheckResult r;
	r._failedStep = step;
	r._error = error;
	r._checkedAt = QDateTime::currentDateTimeUtc();
	return r;
}

// ── EngineCheck ──────────────────────────────────────────────────────────────

void EngineCheck::Stopper::stop()
{
	_stopped.store(true);
	std::lock_guard<std::mutex> lock(_mutex);
	if (_connector)
		_connector->Kill(); // thread-safe: terminates the process, never touches QProcess
}

void EngineCheck::Stopper::attach(UciConnector* connector)
{
	std::lock_guard<std::mutex> lock(_mutex);
	_connector = connector;
	if (_connector && _stopped.load())
		_connector->Kill();
}

EngineCheck::EngineCheck(QObject* parent)
	: QObject(parent)
{
	qRegisterMetaType<EngineCheckResult>();
}

// The app's exit: a running QThread must not be destroyed (GameAnalyzer's way). A stop kills the engine,
// so its thread ends in a few ms.
EngineCheck::~EngineCheck()
{
	stopThread();
	const QDeadlineTimer deadline(3000);
	for (QThread* thread : findChildren<QThread*>(Qt::FindDirectChildrenOnly)) {
		if (thread->wait(deadline))
			continue;
		qWarning() << "Engine check thread did not stop within 3 s; leaving it behind";
		thread->setParent(nullptr);
	}
}

// UciConnector's messages say what went wrong for a log; the check's say it to the player.
static QString startError(const std::string& what)
{
	const QString text = QString::fromStdString(what);
	if (text.contains(QStringLiteral("within 10 s")))
		return QStringLiteral("It didn't answer uci within 10 s: it may not be a UCI chess engine.");
	if (text.contains(QStringLiteral("failed to start")))
		return QStringLiteral("It didn't start.");
	if (text.contains(QStringLiteral("isn't there")))
		return QStringLiteral("The file isn't there.");
	return text;
}

EngineCheckResult EngineCheck::run(const QString& path, Stopper* stopper)
{
	const QFileInfo file(path);
	if (!file.isFile())
		return EngineCheckResult::failed(QStringLiteral("start"), QStringLiteral("The file isn't there."));

	EngineCheckResult r;
	r._fileSize = file.size();
	r._fileModified = file.lastModified().toUTC();
	auto fail = [&r](const QString& step, const QString& error) {
		r._ok = false;
		r._failedStep = step;
		r._error = error;
		r._checkedAt = QDateTime::currentDateTimeUtc();
		return r;
	};
	auto stopped = [stopper] { return stopper && stopper->stopped(); };

	auto connector = std::make_unique<UciConnector>(QDir::toNativeSeparators(file.absoluteFilePath()).toStdString());
	if (stopper)
		stopper->attach(connector.get());
	struct Detach { Stopper* s; ~Detach() { if (s) s->attach(nullptr); } } detach{ stopper }; // before the engine goes

	QString step = QStringLiteral("start");
	try {
		QElapsedTimer startTime;
		startTime.start();
		try {
			connector->Init();
		} catch (const std::exception& e) {
			return fail(step, stopped() ? QStringLiteral("The check was stopped.") : startError(e.what()));
		}
		if (stopped())
			return fail(step, QStringLiteral("The check was stopped."));
		if (!connector->IsRunning())
			return fail(step, QStringLiteral("It stopped while it started: it may not be a UCI chess engine, or it needs files that aren't beside it."));
		r._name = QString::fromStdString(connector->Name());
		r._author = QString::fromStdString(connector->Author());
		r._chess960 = connector->PlaysChess960();
		r._multiPv = connector->HasOption("MultiPV");
		r._strengthLimit = connector->HasStrengthLimit();
		r._takesNetworks = connector->TakesNetworks();
		if (const UciOption* elo = connector->Option("UCI_Elo"); elo && elo->HasRange()) {
			r._eloMin = elo->Min();
			r._eloMax = elo->Max();
		}
		step = QStringLiteral("ready");
		if (!connector->IsInitialized())
			return fail(step, QStringLiteral("It didn't answer isready within 30 s."));
		r._startMs = (int)startTime.elapsed();

		// A short game against itself: every move must be legal where it is played.
		step = QStringLiteral("moves");
		connector->NewGame();
		StartPosMoveRequest request;
		for (int ply = 0; ply < Plies; ++ply) {
			if (stopped())
				return fail(step, QStringLiteral("The check was stopped."));
			QElapsedTimer moveTime;
			moveTime.start();
			const std::string move = connector->GetEngineMove(request, std::chrono::milliseconds(MoveTimeMs)).BestMove;
			if (ply == 0)
				r._firstMoveMs = std::max<int>(1, (int)moveTime.elapsed());
			request.Moves.push_back(move);
			try {
				Chess::Game game;
				game.Restart();
				game.LoadMoves(request.Moves);
			} catch (const std::exception&) {
				return fail(step, QStringLiteral("Its move %1 isn't legal there.").arg(QString::fromStdString(move)));
			}
		}

		// The robot's weakest levels pick among its best moves.
		if (r._multiPv) {
			step = QStringLiteral("multipv");
			const auto lines = connector->GetCandidateMoves(StartPosMoveRequest(), 3, 10, std::chrono::milliseconds(500));
			if (lines.size() < 3)
				return fail(step, QStringLiteral("Asked for its 3 best moves (MultiPV 3), it gave %1.").arg(lines.size()));
		}

		if (r._chess960) {
			step = QStringLiteral("chess960");
			connector->SetChess960(true);
			const auto start = Chess::StartPosition::Chess960(0);
			StartPosMoveRequest from960;
			from960.Fen = start.Fen();
			const std::string move = connector->GetEngineMove(from960, std::chrono::milliseconds(MoveTimeMs)).BestMove;
			try {
				Chess::Game game;
				game.Restart(true, start);
				game.LoadMoves({ move });
			} catch (const std::exception&) {
				return fail(step, QStringLiteral("Its move %1 from a Chess960 start isn't legal there.").arg(QString::fromStdString(move)));
			}
		}
	} catch (const std::exception& e) {
		if (stopped())
			return fail(step, QStringLiteral("The check was stopped."));
		qWarning().noquote() << "Engine check of" << path << "failed at" << step << ":" << e.what();
		if (dynamic_cast<const EngineError*>(&e))
			return fail(step, QStringLiteral("It said: %1").arg(QString::fromStdString(e.what())));
		return fail(step, !connector->IsRunning()
			? QStringLiteral("It stopped (crashed or quit) during the check.")
			: QStringLiteral("It didn't answer in time."));
	}
	r._ok = true;
	r._checkedAt = QDateTime::currentDateTimeUtc();
	return r; // the connector's destructor sends quit, and kills it if it is still running 3 s later
}

EngineCheckResult EngineCheck::runNetwork(const QString& path, const QString& network, Stopper* stopper)
{
	const QString step = QStringLiteral("network");
	const QFileInfo file(network);
	if (!file.isFile())
		return EngineCheckResult::failed(step, QStringLiteral("The file isn't there."));

	EngineCheckResult r;
	r._fileSize = file.size();
	r._fileModified = file.lastModified().toUTC();
	auto fail = [&](const QString& error) {
		r._failedStep = step;
		r._error = stopper && stopper->stopped() ? QStringLiteral("The check was stopped.") : error;
		r._checkedAt = QDateTime::currentDateTimeUtc();
		return r;
	};

	auto connector = std::make_unique<UciConnector>(QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toStdString());
	if (stopper)
		stopper->attach(connector.get());
	struct Detach { Stopper* s; ~Detach() { if (s) s->attach(nullptr); } } detach{ stopper }; // before the engine goes

	try {
		QElapsedTimer time;
		time.start();
		connector->Init();
		if (!connector->IsInitialized())
			return fail(QStringLiteral("The engine didn't start."));
		if (!connector->TakesNetworks())
			return fail(QStringLiteral("The engine doesn't play with a network file."));
		r._name = QString::fromStdString(connector->Name());
		r._startMs = (int)time.restart();
		connector->SetNetwork(QDir::toNativeSeparators(file.absoluteFilePath()).toStdString());
		const PolicyMove move = connector->GetPolicyMoves(StartPosMoveRequest()).front();
		r._firstMoveMs = std::max<int>(1, (int)time.elapsed());
		if (move.Percent() <= 0)
			return fail(QStringLiteral("The engine doesn't say which moves the network prefers."));
		try {
			Chess::Game game;
			game.Restart();
			game.LoadMoves({ move.Move() });
		} catch (const std::exception&) {
			return fail(QStringLiteral("Its move %1 isn't legal there.").arg(QString::fromStdString(move.Move())));
		}
	} catch (const EngineError& e) {
		qWarning().noquote() << "Network check of" << network << "failed:" << e.what();
		return fail(QString::fromStdString(e.what())); // "The file is truncated."
	} catch (const std::exception& e) {
		qWarning().noquote() << "Network check of" << network << "failed:" << e.what();
		return fail(connector->IsRunning() ? QStringLiteral("The engine didn't answer in time.")
		                                   : QStringLiteral("The engine stopped (crashed or quit) with it."));
	}
	r._ok = true;
	r._checkedAt = QDateTime::currentDateTimeUtc();
	return r;
}

void EngineCheck::handshake(QObject* context, const QString& path, std::function<void(const EngineCheckResult&)> done)
{
	const QFileInfo file(path);
	auto* probe = new QProcess(context);
	auto buffer = std::make_shared<QByteArray>();
	auto result = std::make_shared<EngineCheckResult>();
	result->_fileSize = file.size();
	result->_fileModified = file.lastModified().toUTC();
	auto finished = std::make_shared<bool>(false);
	auto networkOptions = std::make_shared<int>(0); // of the three UciConnector::TakesNetworks asks for
	// The process is the context's child: when the context is deleted, ~QProcess reads what is left in the
	// pipe and emits readyRead, from inside the context's destructor (BL-59). A QPointer is null from the
	// start of ~QObject, so nothing is read or called then.
	const QPointer<QObject> owner(context);
	// Once: an answer is the engine, anything else a failure. The process is left to quit on its own
	// ("quit" was sent) or killed if it never answered.
	auto finish = [probe, result, finished, done, owner](bool ok) {
		if (*finished)
			return;
		*finished = true;
		if (!owner)
			return; // being destroyed with its context
		QObject::connect(probe, &QProcess::finished, probe, &QObject::deleteLater);
		if (probe->state() == QProcess::NotRunning)
			probe->deleteLater();
		else if (!ok)
			probe->kill();
		else
			QTimer::singleShot(2000, probe, [probe]() { probe->kill(); });
		result->_ok = ok;
		result->_checkedAt = QDateTime::currentDateTimeUtc();
		if (!ok) {
			result->_failedStep = QStringLiteral("start");
			result->_error = QStringLiteral("It didn't answer uci.");
		} else if (result->_name.isEmpty()) {
			result->_name = QStringLiteral("UCI engine");
		}
		done(*result);
	};

	QObject::connect(probe, &QProcess::readyReadStandardOutput, probe, [probe, buffer, result, networkOptions, finish, owner]() {
		if (!owner)
			return;
		static const QRegularExpression optionLine(QStringLiteral("^option name (.*) type (.*)$"));
		buffer->append(probe->readAllStandardOutput());
		qsizetype end;
		while ((end = buffer->indexOf('\n')) >= 0) {
			const QString line = QString::fromUtf8(buffer->left(end)).trimmed();
			buffer->remove(0, end + 1);
			if (line.startsWith(QStringLiteral("id name ")))
				result->_name = line.mid(8);
			else if (line.startsWith(QStringLiteral("id author ")))
				result->_author = line.mid(10);
			else if (const auto m = optionLine.match(line); m.hasMatch()) {
				const QString name = m.captured(1);
				const UciOption option(m.captured(2).toStdString());
				if (name == QLatin1String("UCI_Chess960"))
					result->_chess960 = true;
				else if (name == QLatin1String("MultiPV"))
					result->_multiPv = true;
				else if (name == QLatin1String("WeightsFile") || name == QLatin1String("VerboseMoveStats")
				         || name == QLatin1String("PolicyTemperature"))
					result->_takesNetworks = ++*networkOptions == 3;
				else if (name == QLatin1String("UCI_LimitStrength"))
					result->_strengthLimit = true; // with UCI_Elo below; Lc0 has neither
				else if (name == QLatin1String("UCI_Elo") && option.HasRange()) {
					result->_eloMin = option.Min();
					result->_eloMax = option.Max();
				}
			} else if (line == QStringLiteral("uciok")) {
				if (result->_eloMax == 0)
					result->_strengthLimit = false; // UCI_LimitStrength alone isn't enough
				probe->write("quit\n");
				finish(true);
				return;
			}
		}
	});
	QObject::connect(probe, &QProcess::errorOccurred, probe, [finish](QProcess::ProcessError error) {
		if (error == QProcess::FailedToStart)
			finish(false);
	});
	QObject::connect(probe, &QProcess::finished, probe, [finish]() { finish(false); });
	// Stockfish answers in milliseconds once it runs; don't wait forever on something that isn't a UCI
	// engine. Counted from its start (BL-49): the time Windows takes to start it (a busy machine, an
	// antivirus scanning a new exe) isn't the engine's.
	QObject::connect(probe, &QProcess::started, probe, [probe, finish]() {
		QTimer::singleShot(5000, probe, [finish]() { finish(false); });
	});

	probe->setWorkingDirectory(file.absolutePath()); // in its own folder, as UciConnector starts it
	probe->start(file.absoluteFilePath(), {});
	probe->write("uci\n");
}

void EngineCheck::start(const QString& path, const QString& network)
{
	stopThread();
	_path = path;
	auto stopper = std::make_shared<Stopper>();
	_stopper = stopper;
	const int request = ++_request;
	auto result = std::make_shared<EngineCheckResult>();
	QThread* thread = QThread::create([path, network, stopper, result] {
		*result = network.isEmpty() ? run(path, stopper.get()) : runNetwork(path, network, stopper.get());
	});
	thread->setParent(this);
	_thread = thread;
	// finished comes from the check's thread; this slot runs here, and not at all once this object is gone.
	connect(thread, &QThread::finished, this, [this, thread, request, path, result] {
		thread->deleteLater();
		if (request != _request)
			return; // stopped, or another check started
		_thread = nullptr;
		_stopper.reset();
		emit finished(path, *result);
	});
	thread->start();
}

void EngineCheck::stop()
{
	stopThread();
}

void EngineCheck::stopThread()
{
	if (!_thread)
		return;
	++_request;
	_stopper->stop();
	_stopper.reset();
	_thread = nullptr; // it finishes on its own and is deleted then
}
