#include "stdafx.h"
#include "enginesearch.h"

#include "AppConfig.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QThread>

// static
QList<EngineSearch::Place> EngineSearch::usualPlaces()
{
	QList<Place> places{
		Place(QCoreApplication::applicationDirPath() + QStringLiteral("/engines"), 1),
		Place(AppConfig::appDataDir() + QStringLiteral("/engines"), 1),
	};
	for (const QString& folder : qEnvironmentVariable("PATH").split(QDir::listSeparator(), Qt::SkipEmptyParts))
		places.append(Place(folder.trimmed(), 0));
	return places;
}

QStringList EngineSearch::_extraNames;

// static
void EngineSearch::setExtraNames(const QStringList& patterns)
{
	_extraNames = patterns;
}

// static
QStringList EngineSearch::knownNames()
{
	QFile file(QStringLiteral(":/engines/known-engines.txt"));
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		qWarning() << "Engines: the list of known engines isn't in the app";
		return {};
	}
	QStringList patterns;
	for (const QString& line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
		const QString pattern = line.trimmed();
		if (!pattern.isEmpty() && !pattern.startsWith(QLatin1Char('#')))
			patterns.append(pattern.toLower());
	}
	return patterns + _extraNames;
}

// static
bool EngineSearch::isKnownEngine(const QString& fileName, const QStringList& patterns)
{
	if (!fileName.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive))
		return false;
	const QString name = fileName.left(fileName.size() - 4).toLower();
	bool known = false;
	for (const QString& pattern : patterns) {
		const bool leaveOut = pattern.startsWith(QLatin1Char('!'));
		const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(leaveOut ? pattern.mid(1) : pattern,
			QRegularExpression::NonPathWildcardConversion));
		if (!re.match(name).hasMatch())
			continue;
		if (leaveOut)
			return false;
		known = true;
	}
	return known;
}

// static
QStringList EngineSearch::search(const QList<Place>& places, const QStringList& patterns, const std::atomic<bool>* stop)
{
	QStringList found, seen; // seen: the files found, canonical and lower case
	int folders = 0;
	for (const Place& place : places) {
		if (place.folder().isEmpty())
			continue;
		searchFolder(QDir::cleanPath(place.folder()), place.depth(), patterns, stop, found, seen, folders);
		if ((stop && stop->load()) || found.size() >= MaxFound || folders >= MaxFolders)
			break;
	}
	return found;
}

// static
void EngineSearch::searchFolder(const QString& folder, int depth, const QStringList& patterns,
                                const std::atomic<bool>* stop, QStringList& found, QStringList& seen, int& folders)
{
	if ((stop && stop->load()) || found.size() >= MaxFound || folders >= MaxFolders)
		return;
	const QDir dir(folder);
	if (!dir.exists())
		return;
	++folders;
	// Files and their links (WinGet's Links are symbolic links); no hidden ones.
	for (const QFileInfo& file : dir.entryInfoList({ QStringLiteral("*.exe") }, QDir::Files, QDir::Name | QDir::IgnoreCase)) {
		if (!isKnownEngine(file.fileName(), patterns))
			continue;
		const QString canonical = (file.canonicalFilePath().isEmpty() ? file.absoluteFilePath() : file.canonicalFilePath()).toLower();
		if (seen.contains(canonical))
			continue;
		seen.append(canonical);
		found.append(QDir::toNativeSeparators(file.absoluteFilePath()));
		if (found.size() >= MaxFound)
			return;
	}
	if (depth <= 0)
		return;
	// Its folders, not through links (no loops, no other drives).
	for (const QFileInfo& sub : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase))
		searchFolder(sub.absoluteFilePath(), depth - 1, patterns, stop, found, seen, folders);
}

// ── On a thread ──────────────────────────────────────────────────────────────

EngineSearch::EngineSearch(QObject* parent)
	: QObject(parent)
{
}

// The app's exit: a running QThread must not be destroyed (EngineCheck's way).
EngineSearch::~EngineSearch()
{
	stop();
	const QDeadlineTimer deadline(3000);
	for (QThread* thread : findChildren<QThread*>(Qt::FindDirectChildrenOnly)) {
		if (thread->wait(deadline))
			continue;
		qWarning() << "Engine search thread did not stop within 3 s; leaving it behind";
		thread->setParent(nullptr);
	}
}

void EngineSearch::start(const QList<Place>& places)
{
	stop();
	const int request = ++_request;
	auto stopFlag = std::make_shared<std::atomic<bool>>(false);
	_stop = stopFlag;
	const QStringList patterns = knownNames(); // the resource is read here, not on the thread
	auto result = std::make_shared<QStringList>();
	QThread* thread = QThread::create([places, patterns, stopFlag, result] { *result = search(places, patterns, stopFlag.get()); });
	thread->setParent(this);
	_thread = thread;
	connect(thread, &QThread::finished, this, [this, thread, request, result] {
		thread->deleteLater();
		if (request != _request)
			return; // stopped, or another search started
		_thread = nullptr;
		_stop.reset();
		emit finished(*result);
	});
	thread->start();
}

void EngineSearch::stop()
{
	if (!_thread)
		return;
	++_request;
	_stop->store(true);
	_stop.reset();
	_thread = nullptr; // it finishes on its own and is deleted then
}
