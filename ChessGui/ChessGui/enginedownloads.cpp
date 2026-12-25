#include "stdafx.h"
#include "enginedownloads.h"

#include "enginelist.h"

#include <QRegularExpression>
#include <QTimer>
#include <QVersionNumber>

EngineDownloads::EngineDownloads(EngineList* engines, QObject* parent)
	: QAbstractListModel(parent)
	, _engines(engines)
	, _catalog(new EngineCatalog(this))
	, _installer(new EngineInstaller(this))
{
	connect(_catalog, &EngineCatalog::changed, this, &EngineDownloads::rowsChanged);
	connect(_engines, &EngineList::engineChanged, this, &EngineDownloads::rowsChanged);
	connect(_engines, &EngineList::listChanged, this, [this] {
		if (_updating && _installer->step() != EngineInstaller::Step::None && !_engines->hasDownloaded(_catalog->find(_installer->id()).name()))
			cancel(); // removed: its update isn't wanted either
		if (!_networksEngine.isEmpty() && _engines->networkEnginePath(_networksEngine).isEmpty()) { // removed
			if (networksRunning())
				cancel();
			_networksEngine.clear(); // its id may be another's one day
			_networksError.clear();
			emit runningChanged();
		}
		rowsChanged();
	});
	connect(_installer, &EngineInstaller::stepChanged, this, [this] {
		emit runningChanged();
		emit progressChanged();
		rowsChanged();
	});
	// Many a second: QML hears of it when the text changes.
	connect(_installer, &EngineInstaller::progress, this, [this] {
		if (progressText() == _progressShown)
			return;
		_progressShown = progressText();
		emit progressChanged();
	});
	connect(_installer, &EngineInstaller::installed, this, &EngineDownloads::onInstalled);
	connect(_installer, &EngineInstaller::finished, this, [this](const QString& id, bool ok, const QString& error) {
		if (networksRunning()) {
			onNetworkFinished(ok, error);
			return;
		}
		if (!error.isEmpty())
			_errors.insert(id, error);
		rowsChanged();
		if (ok)
			emit finished(true, _message);
		else if (!error.isEmpty())
			emit finished(false, QStringLiteral("%1 wasn't downloaded. %2").arg(_catalog->find(id).name(), error));
	});
}

void EngineDownloads::start()
{
	QTimer::singleShot(0, this, [] { EngineInstaller::cleanUp(); });
}

// ── The model ────────────────────────────────────────────────────────────────

int EngineDownloads::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : (int)_ids.size();
}

QVariant EngineDownloads::data(const QModelIndex& index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= _ids.size())
		return {};
	const EngineDownload d = _catalog->find(_ids[index.row()]);
	switch (role) {
	case IdRole:         return d.id();
	case NameRole:       return d.name();
	case AboutRole:      return d.about();
	case StateRole:      return state(d);
	case ErrorRole:      return _errors.contains(d.id()) ? _errors.value(d.id()) : _catalog->error(d.id());
	case UpdateRole:     return isOlder(d);
	case VersionRole:    return d.version();
	case SizeRole:       return d.isReady() ? EngineDownload::megabytes(d.size()) : QString();
	case SourceRole:     return QString(QStringLiteral("github.com/") + d.repository());
	case PageRole:       return d.page();
	case LicenceRole:    return d.licence();
	case LicenceUrlRole: return d.licenceUrl();
	}
	return {};
}

QHash<int, QByteArray> EngineDownloads::roleNames() const
{
	return {
		{ IdRole, "downloadId" }, { NameRole, "name" }, { AboutRole, "about" }, { StateRole, "state" },
		{ ErrorRole, "error" }, { UpdateRole, "update" }, { VersionRole, "version" }, { SizeRole, "size" },
		{ SourceRole, "source" }, { PageRole, "page" }, { LicenceRole, "licence" }, { LicenceUrlRole, "licenceUrl" },
	};
}

void EngineDownloads::rowsChanged()
{
	emit dataChanged(index(0), index(rowCount() - 1));
}

QString EngineDownloads::state(const EngineDownload& d) const
{
	if (running() && _installer->id() == d.id())
		return QStringLiteral("running");
	if (_errors.contains(d.id()) && (isMissing(d) || isOlder(d))) // not once it came another way
		return QStringLiteral("failed");
	// Here, but which version isn't known (still looked at, a dev build, another engine): nothing to compare.
	if (!isMissing(d) && installedVersion(d).isEmpty())
		return {};
	switch (_catalog->state(d.id())) {
	case EngineCatalog::State::NotAsked: return {};
	case EngineCatalog::State::Asking:   return QStringLiteral("asking");
	case EngineCatalog::State::Failed:   return QStringLiteral("unreachable");
	case EngineCatalog::State::NotFound: return QStringLiteral("none");
	case EngineCatalog::State::Ready:    break;
	}
	return isMissing(d) || isOlder(d) ? QStringLiteral("offer") : QString();
}

// ── What is here ─────────────────────────────────────────────────────────────

bool EngineDownloads::isMissing(const EngineDownload& d) const
{
	return d.id() == QLatin1String("stockfish") ? _engines->bundledState() == QLatin1String("missing")
	                                            : !_engines->hasEngine(d.name());
}

QString EngineDownloads::installedVersion(const EngineDownload& d) const
{
	if (d.id() != QLatin1String("stockfish"))
		return versionOf(_engines->downloadedIdName(d.name()), d.name()); // one added by hand: the player's to update
	return _engines->bundledState() == QLatin1String("ok") ? versionOf(_engines->bundledIdName(), d.name()) : QString();
}

// static
QString EngineDownloads::versionOf(const QString& idName, const QString& engineName)
{
	const QRegularExpression re(QStringLiteral("^%1 v?([0-9]+(?:\\.[0-9]+)*)$").arg(QRegularExpression::escape(engineName)));
	return re.match(idName.trimmed()).captured(1);
}

bool EngineDownloads::isOlder(const EngineDownload& d) const
{
	const QString here = installedVersion(d);
	return !here.isEmpty() && !d.version().isEmpty()
		&& QVersionNumber::fromString(here).normalized() < QVersionNumber::fromString(d.version()).normalized();
}

// ── A download ───────────────────────────────────────────────────────────────

void EngineDownloads::refresh()
{
	if (!_offline)
		_catalog->refresh();
}

bool EngineDownloads::download(const QString& id)
{
	const EngineDownload d = _catalog->find(id);
	if (!_ids.contains(id) || running() || !d.isReady())
		return false;
	_errors.remove(id);
	_progressShown.clear();
	_updating = _engines->hasDownloaded(d.name());
	return _installer->install(d);
}

void EngineDownloads::cancel()
{
	_installer->cancel();
}

void EngineDownloads::onInstalled(const EngineDownload& d, const QString& path, const EngineCheckResult& check)
{
	if (d.kind() == EngineDownload::Kind::Network) {
		_engines->addDownloadedNetwork(_networksEngine, path, check);
		return;
	}
	if (d.id() != QLatin1String("stockfish")) {
		_engines->addDownloaded(d.name(), path, check);
		_message = QStringLiteral("%1 %2 is here, in the list of engines.").arg(d.name(), d.version());
		return;
	}
	_engines->setOwnEngine(path, check);
	_message = _engines->bundled()
		? QStringLiteral("%1 %2 is here: the robot plays it from the next game on.").arg(d.name(), d.version())
		: QStringLiteral("%1 %2 is here.").arg(d.name(), d.version());
}

// ── The Maia networks ────────────────────────────────────────────────────────

QList<EngineDownload> EngineDownloads::lacking(const QString& engineId) const
{
	QList<EngineDownload> list = _catalog->networks();
	list.removeIf([&](const EngineDownload& d) { return !_engines->lacksNetwork(engineId, d.name()); });
	return list;
}

QVariantMap EngineDownloads::missingNetworks(const QString& engineId) const
{
	const QList<EngineDownload> list = lacking(engineId);
	if (list.isEmpty())
		return { { QStringLiteral("count"), 0 } };
	qint64 size = 0;
	for (const EngineDownload& d : list)
		size += d.size();
	return {
		{ QStringLiteral("count"),      (int)list.size() },
		{ QStringLiteral("size"),       EngineDownload::megabytes(size) },
		{ QStringLiteral("source"),     QString(list.first().page().host() + list.first().page().path()) },
		{ QStringLiteral("licence"),    list.first().licence() },
		{ QStringLiteral("licenceUrl"), list.first().licenceUrl() },
	};
}

bool EngineDownloads::downloadNetworks(const QString& engineId)
{
	const QList<EngineDownload> list = lacking(engineId);
	if (running() || list.isEmpty() || !_engines->usable(engineId))
		return false;
	_networks = list;
	_networksDone = 0;
	_networksEngine = engineId;
	_networksError.clear();
	_progressShown.clear();
	_updating = false;
	if (installNetwork()) // it tells runningChanged
		return true;
	_networks.clear();
	return false;
}

bool EngineDownloads::installNetwork()
{
	return _installer->install(_networks[_networksDone], _engines->networkEnginePath(_networksEngine));
}

// The next one starts from here: `running` stays true between them.
void EngineDownloads::onNetworkFinished(bool ok, const QString& error)
{
	QString why = error;
	if (ok && ++_networksDone < _networks.size()) {
		if (installNetwork())
			return;
		ok = false;
		why = QStringLiteral("Their engine can't be used any more.");
	}
	_networks.clear();
	_networksError = why;
	emit runningChanged();
	emit progressChanged();
	rowsChanged();
	if (ok)
		emit finished(true, QStringLiteral("The Maia networks are here: their characters are among the computer's opponents."));
	else if (!why.isEmpty())
		emit finished(false, QStringLiteral("The Maia networks weren't all downloaded. %1").arg(why));
}

// ── How it goes ──────────────────────────────────────────────────────────────

QString EngineDownloads::runningName() const
{
	return networksRunning() ? QStringLiteral("The Maia networks") : running() ? _catalog->find(_installer->id()).name() : QString();
}

qreal EngineDownloads::progress() const
{
	if (networksRunning()) {
		qint64 size = 0, here = 0;
		for (int i = 0; i < _networks.size(); ++i) {
			size += _networks[i].size();
			if (i < _networksDone)
				here += _networks[i].size();
			else if (i == _networksDone)
				here += _installer->step() == EngineInstaller::Step::Downloading ? _installer->received() : _networks[i].size();
		}
		return size > 0 ? qMin(1.0, (qreal)here / size) : 0;
	}
	const qint64 size = _catalog->find(_installer->id()).size();
	if (!running() || size <= 0)
		return 0;
	return _installer->step() == EngineInstaller::Step::Downloading ? qMin(1.0, (qreal)_installer->received() / size) : 1;
}

QString EngineDownloads::progressText() const
{
	if (networksRunning())
		return QStringLiteral("%1 %2 (%3 of %4)…").arg(_installer->step() == EngineInstaller::Step::Downloading
			? QStringLiteral("Downloading") : QStringLiteral("Checking"), _networks[qMin(_networksDone, (int)_networks.size() - 1)].name())
			.arg(qMin(_networksDone + 1, (int)_networks.size())).arg(_networks.size());
	switch (_installer->step()) {
	case EngineInstaller::Step::None:        return {};
	case EngineInstaller::Step::Downloading: break;
	case EngineInstaller::Step::Unpacking:   return QStringLiteral("Unpacking…");
	case EngineInstaller::Step::Checking:
	case EngineInstaller::Step::Moving:      return QStringLiteral("Checking…");
	}
	return QStringLiteral("Downloading: %1 of %2").arg(_installer->received() / 1000000)
		.arg(EngineDownload::megabytes(_catalog->find(_installer->id()).size()));
}
