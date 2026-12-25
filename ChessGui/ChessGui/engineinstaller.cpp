#include "stdafx.h"
#include "engineinstaller.h"

#include "AppConfig.h"
#include "filedownload.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QProcess>
#include <QStorageInfo>
#include <QTimer>
#include <QUuid>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

EngineInstaller::EngineInstaller(QObject* parent)
	: QObject(parent)
	, _downloader(new FileDownload(this))
	, _check(new EngineCheck(this))
{
	connect(_downloader, &FileDownload::progress, this, [this](qint64 received, qint64 size) {
		_received = received;
		emit progress(received, size);
	});
	connect(_downloader, &FileDownload::finished, this, [this](bool ok, const QString& error) {
		if (_step != Step::Downloading)
			return; // cancelled before a refusal was told
		if (!ok)
			end(false, error);
		else if (_download.kind() == EngineDownload::Kind::Network)
			check(downloadedFile());
		else
			unpack();
	});
	connect(_check, &EngineCheck::finished, this, [this](const QString&, const EngineCheckResult& result) {
		if (!result.ok()) {
			end(false, QStringLiteral("It didn't pass its check. %1").arg(result.error()));
			return;
		}
		_checked = result;
		setStep(Step::Moving);
		move();
	});
}

EngineInstaller::~EngineInstaller()
{
	if (!running())
		return;
	++_request;
	_downloader->cancel();
	if (_tar) {
		_tar->disconnect(this);
		_tar->kill();
		_tar->waitForFinished(1000);
	}
	delete _check; // kills the engine and waits for its thread
	QDir(_work).removeRecursively(); // a file still held: cleanUp()'s, at the next start
}

// ── The places ───────────────────────────────────────────────────────────────

// static
QString EngineInstaller::enginesDir()
{
	return AppConfig::appDataDir() + QStringLiteral("/engines");
}

// static
QString EngineInstaller::networksDir()
{
	return enginesDir() + QStringLiteral("/networks");
}

// static
QString EngineInstaller::partialDir()
{
	return enginesDir() + QStringLiteral("/.partial");
}

// static
QString EngineInstaller::tarPath()
{
	wchar_t system[MAX_PATH] = {};
	GetSystemDirectoryW(system, MAX_PATH);
	return QString::fromWCharArray(system) + QStringLiteral("\\tar.exe");
}

QString EngineInstaller::downloadedFile() const
{
	return _work + QLatin1Char('/')
		+ (_download.kind() == EngineDownload::Kind::Network ? _download.name() : QStringLiteral("download.zip"));
}

// static
QString EngineInstaller::findExe(const QString& folder, const QString& pattern)
{
	QDirIterator it(folder, { pattern }, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
	return it.hasNext() ? it.next() : QString();
}

// A version downloaded before stays as it is (its engine may be running): the new one goes beside it.
// static
QString EngineInstaller::freeFolder(const QString& name)
{
	const QString folder = enginesDir() + QLatin1Char('/') + name;
	QString free = folder;
	for (int n = 2; QFileInfo::exists(free); ++n)
		free = folder + QLatin1Char('-') + QString::number(n);
	return free;
}

// static
std::unique_ptr<QLockFile> EngineInstaller::lock()
{
	auto lock = std::make_unique<QLockFile>(partialDir() + QStringLiteral("/lock"));
	lock->setStaleLockTime(0); // stale only when its process is gone: a download may take an hour
	return lock->tryLock(0) ? std::move(lock) : nullptr;
}

// static
void EngineInstaller::cleanUp()
{
	QDir dir(partialDir());
	if (!dir.exists())
		return;
	const auto held = lock();
	if (!held)
		return;
	for (const QString& job : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
		if (!QDir(dir.filePath(job)).removeRecursively())
			qWarning().noquote() << "Engines: a download that was left can't be deleted:" << dir.filePath(job);
}

// static
void EngineInstaller::removeFolder(const QString& folder, int tries)
{
	if (QDir(folder).removeRecursively() || tries <= 1)
		return;
	QTimer::singleShot(200, qApp, [folder, tries] { removeFolder(folder, tries - 1); });
}

// static
QString EngineInstaller::downloadFolder(const QString& path)
{
	const QString relative = QDir(enginesDir()).relativeFilePath(QDir::cleanPath(QDir::fromNativeSeparators(path)));
	const qsizetype slash = relative.indexOf(QLatin1Char('/'));
	// Not in a folder of its own there ("..", another drive's "D:"), or in one that holds other things.
	const QString name = relative.left(qMax<qsizetype>(0, slash));
	if (name.isEmpty() || name.startsWith(QLatin1Char('.')) || name.contains(QLatin1Char(':')) || name == QLatin1String("networks"))
		return {};
	return QDir::cleanPath(QDir::fromNativeSeparators(enginesDir())) + QLatin1Char('/') + name;
}

// Out of its place in one step, which fails while anything in it is open; then deleted, by cleanUp() if not now.
// static
bool EngineInstaller::removeDownload(const QString& folder)
{
	if (folder.isEmpty() || downloadFolder(folder + QStringLiteral("/x")) != QDir::cleanPath(QDir::fromNativeSeparators(folder)))
		return false;
	if (!QFileInfo::exists(folder))
		return true;
	QDir().mkpath(partialDir());
	const QString gone = partialDir() + QStringLiteral("/old-") + QUuid::createUuid().toString(QUuid::Id128).left(8);
	if (!QDir().rename(folder, gone))
		return false;
	removeFolder(gone, MoveTries);
	return true;
}

// static
QString EngineInstaller::downloadedNetwork(const QString& path)
{
	const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
	const QString name = QDir(networksDir()).relativeFilePath(clean);
	if (name.isEmpty() || name.startsWith(QLatin1Char('.')) || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char(':')))
		return {};
	return QDir::cleanPath(QDir::fromNativeSeparators(networksDir())) + QLatin1Char('/') + name;
}

// static
bool EngineInstaller::removeNetwork(const QString& path)
{
	const QString file = downloadedNetwork(path);
	return !file.isEmpty() && !QFileInfo(file).isDir() && (!QFileInfo::exists(file) || QFile::remove(file));
}

// static
qint64 EngineInstaller::folderSize(const QString& folder)
{
	qint64 size = 0;
	for (QDirIterator it(folder, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories); it.hasNext();)
		size += it.nextFileInfo().size();
	return size;
}

// ── A job ────────────────────────────────────────────────────────────────────

bool EngineInstaller::install(const EngineDownload& download, const QString& enginePath)
{
	const bool network = download.kind() == EngineDownload::Kind::Network;
	if (running() || !download.isReady() || (network && enginePath.isEmpty()))
		return false;
	_download = download;
	_enginePath = enginePath;
	_received = 0;
	_file.clear();
	_checked = EngineCheckResult();
	_work.clear();
	const int request = ++_request;
	setStep(Step::Downloading);
	// From the event loop, so that finished() never comes from inside install().
	QMetaObject::invokeMethod(this, [this, request] {
		if (request == _request)
			begin();
	}, Qt::QueuedConnection);
	return true;
}

void EngineInstaller::begin()
{
	QDir().mkpath(partialDir());
	_lock = lock();
	if (!_lock) {
		end(false, QFileInfo(partialDir()).isWritable()
			? QStringLiteral("Another Chess++ is downloading an engine.")
			: QStringLiteral("The folder %1 can't be written.").arg(QDir::toNativeSeparators(enginesDir())));
		return;
	}
	const bool network = _download.kind() == EngineDownload::Kind::Network;
	// The zip and what is in it: Lc0's unpacks to 1.7 times its size.
	const qint64 room = network ? _download.size() : _download.size() * 3;
	const qint64 available = QStorageInfo(partialDir()).bytesAvailable();
	if (available >= 0 && available < room) {
		end(false, QStringLiteral("There isn't enough room on the disk: it needs %1 MB.").arg(room / 1000000 + 1));
		return;
	}
	_work = partialDir() + QLatin1Char('/') + QUuid::createUuid().toString(QUuid::Id128).left(8);
	if (!QDir().mkpath(unpackedFolder())) {
		end(false, QStringLiteral("The folder %1 can't be written.").arg(QDir::toNativeSeparators(enginesDir())));
		return;
	}
	qInfo().noquote() << "Engines: downloading" << _download.url().toString();
	_downloader->start(_download.url(), downloadedFile(), _download.size(), _download.sha256());
}

void EngineInstaller::unpack()
{
	setStep(Step::Unpacking);
	auto* tar = new QProcess(this);
	_tar = tar;
	const int request = _request;
	auto done = [this, tar, request](bool ok) {
		tar->deleteLater();
		if (request != _request || _tar != tar)
			return;
		_tar = nullptr;
		if (!ok) {
			qWarning().noquote() << "Engines: unpacking failed:" << QString::fromLocal8Bit(tar->readAllStandardError()).trimmed();
			end(false, QStringLiteral("The download can't be unpacked."));
			return;
		}
		const QString exe = findExe(unpackedFolder(), _download.exePattern());
		if (exe.isEmpty())
			end(false, QStringLiteral("There is no engine in the download. An antivirus may have taken it away."));
		else
			check(exe);
	};
	connect(tar, &QProcess::finished, this, [done](int code, QProcess::ExitStatus status) {
		done(status == QProcess::NormalExit && code == 0);
	});
	connect(tar, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
		if (error == QProcess::FailedToStart)
			done(false);
	});
	// Relative paths: whatever letters the profile's folder has, tar needn't read them.
	tar->setWorkingDirectory(unpackedFolder());
	tar->start(tarPath(), { QStringLiteral("-xf"), QStringLiteral("../download.zip") });
}

void EngineInstaller::check(const QString& path)
{
	_file = path;
	setStep(Step::Checking);
	if (_download.kind() == EngineDownload::Kind::Network)
		_check->start(_enginePath, path);
	else
		_check->start(path);
}

void EngineInstaller::move()
{
	const bool network = _download.kind() == EngineDownload::Kind::Network;
	QString target;
	bool moved = false;
	if (network) {
		QDir().mkpath(networksDir());
		target = networksDir() + QLatin1Char('/') + _download.name();
		// One downloaded before is replaced in one step: it stays when that fails.
		moved = MoveFileExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(_file).utf16()),
			reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(target).utf16()), MOVEFILE_REPLACE_EXISTING) != 0;
	} else {
		const QString folder = freeFolder(_download.folderName());
		target = folder + QLatin1Char('/') + QDir(unpackedFolder()).relativeFilePath(_file);
		moved = QDir().rename(unpackedFolder(), folder);
	}
	if (!moved) {
		if (++_movesTried >= MoveTries) {
			end(false, QStringLiteral("It can't be put into %1.").arg(QDir::toNativeSeparators(enginesDir())));
			return;
		}
		const int request = _request;
		QTimer::singleShot(200, this, [this, request] {
			if (request == _request)
				move();
		});
		return;
	}
	const QString path = QDir::toNativeSeparators(target);
	qInfo().noquote() << "Engines: downloaded" << _checked.name() << "to" << path;
	emit installed(_download, path, _checked);
	end(true, QString());
}

void EngineInstaller::cancel()
{
	if (!running())
		return;
	_downloader->cancel();
	_check->stop();
	if (_tar) {
		_tar->kill(); // deleted by its finished
		_tar = nullptr;
	}
	end(false, QString());
}

void EngineInstaller::end(bool ok, const QString& error)
{
	++_request;
	_movesTried = 0;
	if (!_work.isEmpty())
		removeFolder(_work, MoveTries); // a killed engine or tar may hold its files a moment more
	_lock.reset();
	if (!ok && !error.isEmpty())
		qWarning().noquote() << "Engines: the download of" << _download.id() << "failed:" << error;
	setStep(Step::None);
	emit finished(_download.id(), ok, error);
}

void EngineInstaller::setStep(Step step)
{
	if (_step == step)
		return;
	_step = step;
	emit stepChanged();
}
