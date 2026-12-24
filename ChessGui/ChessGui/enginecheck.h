#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

class QFileInfo;
class QThread;
class UciConnector;

// What a UCI engine's check found (BL-06): ok, or the step that failed and why; who it is (`id name`,
// `id author`); what it can do (Chess960, MultiPV, a strength limit and its Elo range); how long it took to
// start and to make its first move; and the file it checked (its size and time: a changed file is checked
// again). Kept in engines.json (toJson / fromJson). A network's check (BL-54) has the same: ok or why not, the
// network file's size and time, and its first move's.
class EngineCheckResult
{
public:
	EngineCheckResult() = default;

	bool ok() const { return _ok; }
	QString failedStep() const { return _failedStep; } // "start", "ready", "moves", "multipv", "chess960", "network"; "" when ok
	QString error() const { return _error; }           // a sentence: "It didn't answer uci within 10 s."
	QString name() const { return _name; }
	QString author() const { return _author; }
	bool chess960() const { return _chess960; }
	bool multiPv() const { return _multiPv; }
	bool strengthLimit() const { return _strengthLimit; } // UCI_LimitStrength and UCI_Elo
	bool takesNetworks() const { return _takesNetworks; } // UciConnector::TakesNetworks (BL-54)
	int eloMin() const { return _eloMin; }
	int eloMax() const { return _eloMax; }
	int startMs() const { return _startMs; }
	int firstMoveMs() const { return _firstMoveMs; }   // 0: not measured (the quick handshake)
	QDateTime checkedAt() const { return _checkedAt; }
	qint64 fileSize() const { return _fileSize; }
	QDateTime fileModified() const { return _fileModified; }

	// The file is the one checked: the same size and time.
	bool sameFile(const QFileInfo& file) const;
	// "Chess960 · strength limit 1320–3190 · started in 0.2 s, first move in 0.3 s"
	QString abilities() const;

	QJsonObject toJson() const;
	static EngineCheckResult fromJson(const QJsonObject& o);
	static EngineCheckResult failed(const QString& step, const QString& error);

private:
	friend class EngineCheck;

	bool _ok = false;
	QString _failedStep, _error;
	QString _name, _author;
	bool _chess960 = false, _multiPv = false, _strengthLimit = false, _takesNetworks = false;
	int _eloMin = 0, _eloMax = 0;
	int _startMs = 0, _firstMoveMs = 0;
	QDateTime _checkedAt;
	qint64 _fileSize = 0;
	QDateTime _fileModified;
};

// Checks a UCI engine before the robot or the analysis uses it (BL-06, docs/BL-06-EnginesPlan.md point 5),
// with the same UciConnector they use: started in its own folder, `uci` within 10 s, `isready` within 30 s,
// six plies against itself at 200 ms a move, each legal (ChessCore), three lines with MultiPV 3 when it has
// MultiPV, a move from a Chess960 start when it has UCI_Chess960, then `quit`.
//
// run() does it where it is called (the tests); start() on a thread of its own, finished() when done.
// One check at a time per object; a new start() stops the one running.
class EngineCheck : public QObject
{
	Q_OBJECT

public:
	static constexpr int Plies = 6;
	static constexpr int MoveTimeMs = 200;

	// Stops a check from another thread: the engine process is killed (UciConnector::Kill, thread-safe).
	class Stopper
	{
		std::mutex _mutex;
		UciConnector* _connector = nullptr;
		std::atomic<bool> _stopped{ false };
	public:
		void stop();
		bool stopped() const { return _stopped.load(); }
		void attach(UciConnector* connector); // the check's thread, around the engine's life
	};

	explicit EngineCheck(QObject* parent = nullptr);
	~EngineCheck() override; // stops a running check and waits for its thread (3 s at most)

	// The whole check, here. `stopper` (any thread) ends it: the engine is killed, the result a failure.
	static EngineCheckResult run(const QString& path, Stopper* stopper = nullptr);

	// A network file for an engine that takes them (BL-54): the engine starts, loads it and plays its first
	// move from the start position. Lc0 takes any file, and says that it is broken only then.
	static EngineCheckResult runNetwork(const QString& path, const QString& network, Stopper* stopper = nullptr);

	// The quick look (at start, BL-25/BL-49): `uci` → `uciok` within 5 s of the process's start, no move.
	// `done` gets ok with the name, the author and what its options say it can do, or a failure; it is
	// called once, on `context`'s thread, unless `context` is gone or being destroyed (never from inside its
	// destructor: the process, its child, goes with it). The process quits on its own ("quit" is sent), or
	// is killed.
	static void handshake(QObject* context, const QString& path, std::function<void(const EngineCheckResult&)> done);

	void start(const QString& path, const QString& network = QString()); // network: runNetwork()
	void stop();
	bool running() const { return _thread != nullptr; }
	QString path() const { return _path; }

signals:
	void finished(const QString& path, const EngineCheckResult& result);

private:
	void stopThread();

	QThread* _thread = nullptr;
	QString _path;
	int _request = 0;
	std::shared_ptr<Stopper> _stopper;
};

Q_DECLARE_METATYPE(EngineCheckResult)
