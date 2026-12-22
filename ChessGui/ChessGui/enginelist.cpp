#include "stdafx.h"
#include "enginelist.h"

#include "AppConfig.h"
#include "UciConnector.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>

EngineList::EngineList(QObject* parent)
	: QAbstractListModel(parent)
	, _checker(new EngineCheck(this))
	, _adder(new EngineCheck(this))
	, _search(new EngineSearch(this))
{
	Entry bundled;
	bundled.id = QString::fromLatin1(BundledId);
	bundled.origin = QStringLiteral("bundled");
	bundled.name = QStringLiteral("Stockfish");
	_entries.append(bundled);
	connect(_checker, &EngineCheck::finished, this, &EngineList::onCheckFinished);
	connect(_adder, &EngineCheck::finished, this, &EngineList::onAddChecked);
	connect(_search, &EngineSearch::finished, this, &EngineList::onSearchFinished);
	connect(this, &EngineList::listChanged, this, &EngineList::gameEnginesChanged);
}

// static
QString EngineList::filePath()
{
	return AppConfig::appDataDir() + QStringLiteral("/engines.json");
}

void EngineList::start()
{
	load();
	// Once the event loop runs (BL-25): the Analyse buttons are enabled only for an engine that answered.
	QTimer::singleShot(0, this, [this] {
		probeBundled();
		lookAtDefault();
		logUsed();
	});
}

// ── The model ────────────────────────────────────────────────────────────────

int EngineList::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : count();
}

QVariant EngineList::data(const QModelIndex& index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= count())
		return {};
	const Entry& e = _entries[index.row()];
	switch (role) {
	case IdRole:        return e.id;
	case NameRole:      return e.name.isEmpty() ? QFileInfo(e.path).completeBaseName() : e.name;
	case AuthorRole:    return e.author;
	case PathRole:      return QDir::toNativeSeparators(e.path);
	case BundledRole:   return index.row() == 0;
	case StateRole:     return e.state;
	case ErrorRole:     return e.error;
	case AbilitiesRole: return e.check.name().isEmpty() && e.state != QLatin1String("ok") ? QString() : e.check.abilities();
	case IsDefaultRole: return e.id == _defaultId;
	case InUseRole:     return index.row() == usedIndex();
	}
	return {};
}

QHash<int, QByteArray> EngineList::roleNames() const
{
	return {
		{ IdRole, "engineId" }, { NameRole, "name" }, { AuthorRole, "author" }, { PathRole, "path" },
		{ BundledRole, "bundled" }, { StateRole, "state" }, { ErrorRole, "error" },
		{ AbilitiesRole, "abilities" }, { IsDefaultRole, "isDefault" }, { InUseRole, "inUse" },
	};
}

// ── The engine used now ──────────────────────────────────────────────────────

int EngineList::usedIndex() const
{
	const int row = indexOf(_defaultId);
	return row > 0 && _entries[row].state == QLatin1String("ok") ? row : 0;
}

QString EngineList::state() const
{
	const QString& s = _entries[usedIndex()].state;
	return s == QLatin1String("ok") || s == QLatin1String("checking") ? s : QStringLiteral("missing");
}

QString EngineList::name() const
{
	const Entry& e = _entries[usedIndex()];
	return e.name.isEmpty() ? QFileInfo(e.path).completeBaseName() : e.name;
}

QString EngineList::author() const
{
	return _entries[usedIndex()].author;
}

QString EngineList::path() const
{
	return QDir::toNativeSeparators(_entries[usedIndex()].path);
}

// The bundled engine before it answered is taken for Stockfish, which has both.
bool EngineList::playsChess960() const
{
	const Entry& e = _entries[usedIndex()];
	return e.state == QLatin1String("ok") ? e.check.chess960() : true;
}

bool EngineList::hasStrengthLimit() const
{
	const Entry& e = _entries[usedIndex()];
	return e.state == QLatin1String("ok") ? e.check.strengthLimit() : true;
}

// ── A game's engine (BL-06 step 3) ───────────────────────────────────────────

bool EngineList::usable(const QString& id) const
{
	const int row = indexOf(id);
	return row == 0 || (row > 0 && _entries[row].state == QLatin1String("ok"));
}

EngineList::GameEngine EngineList::gameEngine(const QString& id) const
{
	const int row = usable(id) ? indexOf(id) : usedIndex();
	const Entry& e = _entries[row];
	return GameEngine(e.id, row == 0 ? QString() : e.path, entryName(e), e.author, row == 0);
}

QString EngineList::idOf(const QString& name, const QString& author, bool bundled) const
{
	if (bundled)
		return QString::fromLatin1(BundledId);
	for (int i = 1; i < count(); ++i) {
		const Entry& e = _entries[i];
		if (e.state == QLatin1String("ok") && e.name == name && (author.isEmpty() || e.author == author))
			return e.id;
	}
	return {};
}

QVariantMap EngineList::engineInfo(const QString& id) const
{
	const int row = indexOf(id) >= 0 ? indexOf(id) : usedIndex();
	const Entry& e = _entries[row];
	// The bundled engine before it answered is taken for Stockfish, which has both.
	const bool checked = e.state == QLatin1String("ok");
	return QVariantMap{
		{ QStringLiteral("engineId"),         e.id },
		{ QStringLiteral("name"),             entryName(e) },
		{ QStringLiteral("bundled"),          row == 0 },
		{ QStringLiteral("isDefault"),        e.id == _defaultId },
		{ QStringLiteral("playsChess960"),    checked ? e.check.chess960() : true },
		{ QStringLiteral("hasStrengthLimit"), checked ? e.check.strengthLimit() : true },
	};
}

QVariantList EngineList::gameEngines() const
{
	QVariantList list{ engineInfo(usedId()) };
	for (int i = 0; i < count(); ++i)
		if (i != usedIndex() && usable(_entries[i].id))
			list.append(engineInfo(_entries[i].id));
	return list;
}

// static
QString EngineList::entryName(const Entry& e)
{
	return e.name.isEmpty() ? QFileInfo(e.path).completeBaseName() : e.name;
}

QString EngineList::bundledName() const
{
	return _entries[0].state == QLatin1String("ok") ? _entries[0].name : QStringLiteral("Stockfish");
}

QString EngineList::fallbackMessage() const
{
	const int row = indexOf(_defaultId);
	if (row <= 0)
		return {};
	const Entry& e = _entries[row];
	const QString name = e.name.isEmpty() ? QFileInfo(e.path).completeBaseName() : e.name;
	if (e.state == QLatin1String("missing"))
		return QStringLiteral("%1 wasn't found at %2; the robot plays %3.")
			.arg(name, QDir::toNativeSeparators(e.path), bundledName());
	if (e.state == QLatin1String("failed"))
		return QStringLiteral("%1 didn't pass its check (%2); the robot plays %3.")
			.arg(name, e.error, bundledName());
	return {};
}

// ── Changes ──────────────────────────────────────────────────────────────────

bool EngineList::add(const QString& pathOrUrl)
{
	QString path = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
	if (path.trimmed().isEmpty() || adding())
		return false;
	path = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
	if (!QFileInfo(path).isFile()) {
		emit addFinished(false, QStringLiteral("%1 isn't there.").arg(path));
		return false;
	}
	if (indexOfPath(path) >= 0) {
		emit addFinished(false, QStringLiteral("%1 is in the list already.").arg(QFileInfo(path).fileName()));
		return false;
	}
	_addingPath = path;
	emit addingChanged();
	qInfo().noquote() << "Engines: checking" << path << "to add it";
	_adder->start(path);
	return true;
}

void EngineList::onAddChecked(const QString& path, const EngineCheckResult& result)
{
	_addingPath.clear();
	emit addingChanged();
	const QString file = QFileInfo(path).fileName();
	if (!result.ok()) {
		qWarning().noquote() << "Engines:" << path << "wasn't added, its check failed at" << result.failedStep() << ":" << result.error();
		emit addFinished(false, QStringLiteral("%1 wasn't added: %2").arg(file, result.error()));
		return;
	}
	if (indexOfPath(path) >= 0) { // added twice meanwhile (it can't be from QML, but stay sound)
		emit addFinished(false, QStringLiteral("%1 is in the list already.").arg(file));
		return;
	}
	Entry e;
	e.id = newId(path);
	e.path = path;
	const int found = indexOfFound(path);
	e.origin = found >= 0 ? QStringLiteral("found") : QStringLiteral("added");
	if (found >= 0) {
		_found.removeAt(found);
		emit foundChanged();
	}
	e.name = result.name();
	e.author = result.author();
	e.state = QStringLiteral("ok");
	e.check = result;
	beginInsertRows({}, count(), count());
	_entries.append(e);
	endInsertRows();
	save();
	qInfo().noquote() << "Engines: added" << e.name << "(" + path + ")," << result.abilities();
	emit listChanged();
	emit addFinished(true, QStringLiteral("%1 was added.").arg(e.name));
}

void EngineList::remove(const QString& id)
{
	const int row = indexOf(id);
	if (row <= 0)
		return; // not there, or the bundled one
	if (_checkingId == id) {
		_checker->stop();
		_checkingId.clear();
	}
	_toCheck.removeAll(id);
	const bool wasDefault = _defaultId == id;
	beginRemoveRows({}, row, row);
	_entries.removeAt(row);
	endRemoveRows();
	if (wasDefault)
		_defaultId = QString::fromLatin1(BundledId);
	save();
	qInfo().noquote() << "Engines: removed" << id << "from the list";
	emit listChanged();
	rowChanged(0);
	emit engineChanged();
	logUsed();
	runChecks();
}

bool EngineList::choose(const QString& id)
{
	const int row = indexOf(id);
	if (row < 0 || (row > 0 && _entries[row].state != QLatin1String("ok")))
		return false;
	if (_defaultId == _entries[row].id)
		return true;
	_defaultId = _entries[row].id;
	save();
	emit listChanged();
	rowChanged(0);
	emit engineChanged();
	logUsed();
	return true;
}

void EngineList::check(const QString& id)
{
	const int row = indexOf(id);
	if (row < 0)
		return;
	if (row == 0) {
		if (!_probingBundled) {
			setState(0, QStringLiteral("checking"));
			probeBundled();
		}
		return;
	}
	if (!QFileInfo(_entries[row].path).isFile()) {
		setState(row, QStringLiteral("missing"), QStringLiteral("The file isn't there any more."));
		return;
	}
	if (_checkingId == id || _toCheck.contains(id))
		return;
	setState(row, QStringLiteral("checking"));
	_toCheck.append(id);
	runChecks();
}

void EngineList::probe()
{
	if (_entries[0].state == QLatin1String("missing") && !_probingBundled)
		probeBundled();
	const int row = indexOf(_defaultId);
	if (row > 0 && (_entries[row].state == QLatin1String("missing") || _entries[row].state == QLatin1String("failed")))
		lookAtDefault();
}

// ── Find engines (BL-06 step 4) ──────────────────────────────────────────────

void EngineList::find(const QString& folderOrUrl)
{
	stopFinding();
	++_findRequest;
	QString folder = folderOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(folderOrUrl).toLocalFile() : folderOrUrl;
	folder = folder.trimmed().isEmpty() ? QString() : QDir::toNativeSeparators(QFileInfo(folder).absoluteFilePath());
	_findWhere = folder;
	_found.clear();
	_toLookAt.clear();
	_foundListed = _foundSilent = 0;
	_finding = true;
	_findStatus = folder.isEmpty() ? QStringLiteral("Looking in the engines folders and on PATH…")
	                               : QStringLiteral("Looking in %1…").arg(folder);
	emit foundChanged();
	const QList<EngineSearch::Place> places = folder.isEmpty() ? EngineSearch::usualPlaces()
		: QList<EngineSearch::Place>{ EngineSearch::Place(folder, EngineSearch::FolderDepth) };
	qInfo().noquote() << "Engines: looking for engines" << (folder.isEmpty() ? QStringLiteral("in the usual places") : "in " + folder);
	_search->start(places);
}

void EngineList::stopFinding()
{
	if (!_finding)
		return;
	++_findRequest;
	_search->stop();
	_toLookAt.clear();
	_finding = false;
	_findStatus.clear();
	emit foundChanged();
}

void EngineList::onSearchFinished(const QStringList& paths)
{
	for (const QString& path : paths) {
		if (indexOfPath(path) >= 0)
			++_foundListed;
		else
			_toLookAt.append(path);
	}
	qInfo().noquote() << "Engines: found" << paths.size() << "known engine files," << _foundListed << "in the list already";
	lookAtFoundNext();
}

// One at a time: a handshake runs the engine for a moment, and a few engines found shouldn't all start at once.
void EngineList::lookAtFoundNext()
{
	if (_toLookAt.isEmpty()) {
		endFind();
		return;
	}
	const QString path = _toLookAt.takeFirst();
	_findStatus = QStringLiteral("Checking %1…").arg(QFileInfo(path).fileName());
	emit foundChanged();
	const int request = _findRequest;
	EngineCheck::handshake(this, path, [this, path, request](const EngineCheckResult& result) {
		if (request != _findRequest)
			return; // stopped, or another find started
		if (!result.ok()) {
			++_foundSilent;
			qInfo().noquote() << "Engines:" << path << "was found but didn't answer uci:" << result.error();
		} else if (indexOfPath(path) < 0 && indexOfFound(path) < 0) { // not added meanwhile
			_found.append(QVariantMap{
				{ QStringLiteral("path"),      QDir::toNativeSeparators(path) },
				{ QStringLiteral("name"),      result.name().isEmpty() ? QFileInfo(path).completeBaseName() : result.name() },
				{ QStringLiteral("author"),    result.author() },
				{ QStringLiteral("abilities"), result.abilities() },
			});
			qInfo().noquote() << "Engines: found" << result.name() << "(" + path + ")";
		}
		lookAtFoundNext();
	});
}

void EngineList::endFind()
{
	const int found = (int)_found.size();
	const QString where = _findWhere.isEmpty() ? QStringLiteral("in the engines folders or on PATH")
	                                           : QStringLiteral("in %1").arg(_findWhere);
	QStringList parts;
	if (found > 0)
		parts << (found == 1 ? QStringLiteral("Found 1 engine") : QStringLiteral("Found %1 engines").arg(found));
	else
		parts << QStringLiteral("No new engine was found %1").arg(where);
	if (_foundListed > 0)
		parts << (_foundListed == 1 ? QStringLiteral("1 is in the list already")
		                            : QStringLiteral("%1 are in the list already").arg(_foundListed));
	if (_foundSilent > 0)
		parts << (_foundSilent == 1 ? QStringLiteral("1 didn't answer as a UCI engine")
		                            : QStringLiteral("%1 didn't answer as UCI engines").arg(_foundSilent));
	QString message = parts.join(QStringLiteral("; ")) + QLatin1Char('.');
	if (found == 0 && _findWhere.isEmpty())
		message += QStringLiteral(" Look in a folder, or add an engine by its file.");
	_finding = false;
	_findStatus = message;
	emit foundChanged();
	qInfo().noquote() << "Engines:" << message;
	emit findFinished(found, message);
}

int EngineList::indexOfFound(const QString& path) const
{
	const QString wanted = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
	for (int i = 0; i < _found.size(); ++i)
		if (QDir::cleanPath(QFileInfo(_found[i].toMap().value(QStringLiteral("path")).toString()).absoluteFilePath())
			.compare(wanted, Qt::CaseInsensitive) == 0)
			return i;
	return -1;
}

// ── Looking at the engines ───────────────────────────────────────────────────

// The candidates UciConnector would run (BL-25: the Analyse buttons wait for one that answered). While it
// is "missing", a later probe() looks again: a first start slower than the 5 s (an antivirus scanning a new
// stockfish.exe) mustn't turn the robot off for the session. The state stays "missing" while it looks again.
void EngineList::probeBundled()
{
	if (_probingBundled)
		return;
	_probingBundled = true;
	_bundledCandidates.clear();
	for (const std::string& path : UciConnector::EngineCandidates())
		_bundledCandidates.append(QString::fromStdString(path));
	probeBundledNext();
}

void EngineList::probeBundledNext()
{
	if (_bundledCandidates.isEmpty()) {
		_probingBundled = false;
		if (_entries[0].state != QLatin1String("missing")) // once, not for each look again
			qWarning() << "Engines: no UCI engine answered" << _entries[0].path;
		setState(0, QStringLiteral("missing"), QStringLiteral("No chess engine answered."));
		return;
	}
	const QString path = _bundledCandidates.takeFirst();
	_entries[0].path = QDir::toNativeSeparators(path);
	EngineCheck::handshake(this, path, [this](const EngineCheckResult& result) {
		if (!result.ok()) {
			probeBundledNext(); // like UciConnector::Init(): the next candidate
			return;
		}
		_probingBundled = false;
		_entries[0].name = result.name();
		_entries[0].author = result.author();
		_entries[0].check = result;
		setState(0, QStringLiteral("ok"));
		emit listChanged(); // bundledName
	});
}

void EngineList::lookAtDefault()
{
	const int row = indexOf(_defaultId);
	if (row <= 0)
		return;
	const Entry& e = _entries[row];
	const QFileInfo file(e.path);
	if (!file.isFile())
		setState(row, QStringLiteral("missing"), QStringLiteral("The file isn't there any more."));
	else if (!e.check.sameFile(file))
		check(e.id); // updated: the full check again, the bundled one plays meanwhile
	else if (!e.check.ok())
		setState(row, QStringLiteral("failed"), e.check.error());
	else
		quickLook(e.id);
}

void EngineList::quickLook(const QString& id)
{
	const int row = indexOf(id);
	setState(row, QStringLiteral("checking"));
	EngineCheck::handshake(this, _entries[row].path, [this, id](const EngineCheckResult& result) {
		const int at = indexOf(id);
		if (at <= 0 || _entries[at].state != QLatin1String("checking"))
			return; // removed, or checked another way meanwhile
		if (result.ok())
			setState(at, QStringLiteral("ok"));
		else
			setState(at, QStringLiteral("failed"), QStringLiteral("It didn't answer uci at start."));
	});
}

void EngineList::runChecks()
{
	if (_checker->running() || _toCheck.isEmpty())
		return;
	_checkingId = _toCheck.takeFirst();
	const int row = indexOf(_checkingId);
	qInfo().noquote() << "Engines: checking" << _entries[row].path;
	_checker->start(_entries[row].path);
}

void EngineList::onCheckFinished(const QString& path, const EngineCheckResult& result)
{
	const int row = indexOf(_checkingId);
	_checkingId.clear();
	if (row > 0 && _entries[row].path == path) {
		Entry& e = _entries[row];
		e.check = result;
		if (result.ok()) {
			e.name = result.name();
			e.author = result.author();
			qInfo().noquote() << "Engines:" << e.name << "passed its check," << result.abilities();
		} else {
			qWarning().noquote() << "Engines:" << path << "failed its check at" << result.failedStep() << ":" << result.error();
		}
		save();
		setState(row, result.ok() ? QStringLiteral("ok") : QStringLiteral("failed"), result.error());
	}
	runChecks();
}

void EngineList::setState(int row, const QString& state, const QString& error)
{
	if (row < 0 || row >= count())
		return;
	Entry& e = _entries[row];
	if (e.state == state && e.error == error)
		return;
	e.state = state;
	e.error = state == QLatin1String("ok") || state == QLatin1String("checking") ? QString() : error;
	rowChanged(row);
	emit engineChanged();
	logUsed();
}

// Every row: the default's state moves InUse between rows.
void EngineList::rowChanged(int)
{
	if (count() > 0)
		emit dataChanged(index(0), index(count() - 1));
	emit gameEnginesChanged();
}

// The app log says which engine the robot uses, and why it isn't the default (BL-06 D): a bug report then
// says which engine it was.
void EngineList::logUsed() const
{
	const int used = usedIndex();
	const QString fallback = fallbackMessage();
	if (fallback != _lastFallback && !fallback.isEmpty())
		qWarning().noquote() << "Engines:" << fallback;
	_lastFallback = fallback;
	if (used == _lastUsed || _entries[used].state == QLatin1String("checking"))
		return;
	_lastUsed = used;
	qInfo().noquote() << "Engines: the robot and the analysis use" << name() << "(" + path() + ")"
		<< (used == 0 ? "(bundled)" : "(added)");
}

// ── engines.json ─────────────────────────────────────────────────────────────

int EngineList::indexOf(const QString& id) const
{
	for (int i = 0; i < count(); ++i)
		if (_entries[i].id == id)
			return i;
	return -1;
}

int EngineList::indexOfPath(const QString& path) const
{
	const QString wanted = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
	for (int i = 0; i < count(); ++i)
		if (!_entries[i].path.isEmpty()
			&& QDir::cleanPath(QFileInfo(_entries[i].path).absoluteFilePath()).compare(wanted, Qt::CaseInsensitive) == 0)
			return i;
	return -1;
}

QString EngineList::newId(const QString& path) const
{
	QString base = QFileInfo(path).completeBaseName().toLower();
	base.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
	base = base.left(24);
	if (base.isEmpty() || base == QLatin1String(BundledId))
		base = QStringLiteral("engine");
	for (int n = 1;; ++n) {
		const QString id = QStringLiteral("%1-%2").arg(base).arg(n);
		if (indexOf(id) < 0)
			return id;
	}
}

void EngineList::load()
{
	QFile file(filePath());
	if (!file.exists())
		return;
	if (!file.open(QIODevice::ReadOnly)) {
		qWarning().noquote() << "Engines: can't read" << filePath();
		return;
	}
	QJsonParseError error;
	const QJsonObject root = QJsonDocument::fromJson(file.readAll(), &error).object();
	if (error.error != QJsonParseError::NoError) {
		qWarning().noquote() << "Engines:" << filePath() << "can't be read:" << error.errorString();
		return;
	}
	beginResetModel();
	_entries.erase(_entries.begin() + 1, _entries.end());
	for (const QJsonValue& value : root.value(QStringLiteral("engines")).toArray()) {
		const QJsonObject o = value.toObject();
		Entry e;
		e.id = o.value(QStringLiteral("id")).toString();
		e.path = QDir::toNativeSeparators(o.value(QStringLiteral("path")).toString());
		if (e.id.isEmpty() || e.id == QLatin1String(BundledId) || e.path.isEmpty() || indexOf(e.id) >= 0)
			continue;
		e.origin = o.value(QStringLiteral("origin")).toString(QStringLiteral("added"));
		e.name = o.value(QStringLiteral("name")).toString();
		e.author = o.value(QStringLiteral("author")).toString();
		e.check = EngineCheckResult::fromJson(o.value(QStringLiteral("check")).toObject());
		// The default is looked at once the event loop runs (lookAtDefault); the others aren't run at start.
		const QFileInfo exe(e.path);
		if (!exe.isFile()) {
			e.state = QStringLiteral("missing");
			e.error = QStringLiteral("The file isn't there any more.");
		} else if (!e.check.sameFile(exe)) {
			e.state = QStringLiteral("failed");
			e.error = QStringLiteral("The file changed since its check: check it again.");
		} else if (!e.check.ok()) {
			e.state = QStringLiteral("failed");
			e.error = e.check.error();
		} else {
			e.state = QStringLiteral("ok");
		}
		_entries.append(e);
	}
	const QString chosen = root.value(QStringLiteral("chosen")).toString();
	_defaultId = indexOf(chosen) > 0 ? chosen : QString::fromLatin1(BundledId);
	if (indexOf(_defaultId) > 0)
		_entries[indexOf(_defaultId)].state = QStringLiteral("checking");
	endResetModel();
	emit listChanged();
	emit engineChanged();
}

void EngineList::save() const
{
	QJsonArray engines;
	for (int i = 1; i < count(); ++i) {
		const Entry& e = _entries[i];
		QJsonObject o;
		o[QStringLiteral("id")] = e.id;
		o[QStringLiteral("path")] = QDir::fromNativeSeparators(e.path);
		o[QStringLiteral("origin")] = e.origin;
		o[QStringLiteral("name")] = e.name;
		o[QStringLiteral("author")] = e.author;
		o[QStringLiteral("check")] = e.check.toJson();
		engines.append(o);
	}
	QJsonObject root;
	root[QStringLiteral("version")] = 1;
	if (_defaultId != QLatin1String(BundledId))
		root[QStringLiteral("chosen")] = _defaultId;
	root[QStringLiteral("engines")] = engines;
	QString error;
	if (!AppConfig::writeFileAtomically(filePath(), QJsonDocument(root).toJson(QJsonDocument::Indented), &error))
		qWarning().noquote() << "Engines: engines.json wasn't written:" << error;
}
