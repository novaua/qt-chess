#pragma once

#include <QObject>
#include <QString>
#include <memory>

#include "enginecatalog.h"
#include "enginecheck.h"

class FileDownload;
class QLockFile;
class QProcess;

// Downloads an engine or a network and puts it into <data>\engines\ (BL-53, docs/BL-53-DownloadEnginesPlan.md):
// the file (FileDownload: its SHA-256 before anything else), unpacked by Windows' own tar.exe, checked (EngineCheck,
// the engine's full check or the network's), then moved to its place:
//   <data>\engines\stockfish-19\          an engine's folder ("-2" after it when that one is there)
//   <data>\engines\networks\maia-1100.pb.gz
// Everything before the move is in a folder of its own under <data>\engines\.partial\, so that half an engine is
// never found; it goes when the job ends, and cleanUp() deletes what a crash left there. One job at a time, and one
// Chess++ at a time (a lock file). All of it runs beside the GUI thread's work: signals tell how it goes.
class EngineInstaller : public QObject
{
	Q_OBJECT

public:
	enum class Step { None, Downloading, Unpacking, Checking, Moving };

	explicit EngineInstaller(QObject* parent = nullptr);
	~EngineInstaller() override; // a running job is cancelled, its folder deleted

	// False (nothing started) while a job runs, or for a download that isn't ready. `enginePath`: the engine that a
	// network is checked with. Everything else is told by finished().
	bool install(const EngineDownload& download, const QString& enginePath = QString());
	void cancel(); // finished(id, false, "")

	Step step() const { return _step; }
	bool running() const { return _step != Step::None; }
	QString id() const { return _download.id(); } // the job's, or the last one's
	qint64 received() const { return _received; }

	static QString enginesDir();  // <data>/engines
	static QString networksDir(); // <data>/engines/networks
	// At the app's start: deletes what a crash left in .partial, unless another Chess++ is at work there.
	static void cleanUp();
	// The downloaded folder that `path` is in (<data>/engines/stockfish-19), "" when it is in none.
	static QString downloadFolder(const QString& path);
	// Deletes a folder of downloadFolder()'s, whole or not at all: false while a program in it runs.
	static bool removeDownload(const QString& folder);
	// `path` with "/" when it is a file in <data>/engines/networks, else "".
	static QString downloadedNetwork(const QString& path);
	// Deletes a file of downloadedNetwork()'s: false while an engine reads it.
	static bool removeNetwork(const QString& path);
	static qint64 folderSize(const QString& folder);

signals:
	void stepChanged();
	void progress(qint64 received, qint64 size);
	// The engine's exe or the network's file, in its place, with its check; before finished(id, true, "").
	void installed(const EngineDownload& download, const QString& path, const EngineCheckResult& check);
	void finished(const QString& id, bool ok, const QString& error); // error "": cancelled

private:
	static constexpr int MoveTries = 25; // 200 ms apart: an antivirus may still read a new exe

	static QString partialDir();
	static QString tarPath(); // System32's: the first tar on PATH may be another one, that can't read a zip
	static QString findExe(const QString& folder, const QString& pattern);
	static QString freeFolder(const QString& name);
	static std::unique_ptr<QLockFile> lock(); // null: another Chess++ holds it
	static void removeFolder(const QString& folder, int tries); // again later while a file in it is still open

	void setStep(Step step);
	void begin();
	void unpack();
	void check(const QString& path);
	void move();
	void end(bool ok, const QString& error);
	QString downloadedFile() const;
	QString unpackedFolder() const { return _work + QStringLiteral("/unpacked"); }

	EngineDownload _download;
	QString _enginePath;       // a network's
	QString _work;             // this job's folder in .partial
	QString _file;             // the exe or the network in _work
	EngineCheckResult _checked;
	Step _step = Step::None;
	qint64 _received = 0;
	int _movesTried = 0;
	int _request = 0;          // a tar or a move of a job that is over is ignored
	std::unique_ptr<QLockFile> _lock;
	FileDownload* _downloader;
	QProcess* _tar = nullptr;
	EngineCheck* _check;
};
