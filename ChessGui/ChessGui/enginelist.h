#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>

#include "enginecheck.h"
#include "enginesearch.h"

// The chess engines the robot and the analysis can use (BL-06, docs/BL-06-EnginesPlan.md): QML singleton
// `Engines`. The bundled Stockfish is always first (BL-53: the one the app downloaded, `setOwnEngine`; else
// `engines\stockfish.exe` beside the app, else one on PATH;
// CHESS_ENGINE_PATH stands in for it in the tests) and can't be removed; the engines the player added by
// their path follow. One of them is the default, for this computer (not per profile).
//
// The robot and the analysis use the default once its check passed, else the bundled one (`state`, `name`,
// `path`… describe the engine used now). At start the default is looked at: its file gone, or failing its
// quick look, it is "missing" or "failed" and the robot plays the bundled one (`fallbackMessage`); the choice
// stays, so a drive plugged back in works again. A file changed since its check is checked again.
//
// Kept in <data>/engines.json, written with AppConfig::writeFileAtomically:
//   { "version": 1, "chosen": "lc0-1", "engines": [ { "id", "path", "origin": "added", "name", "author",
//     "check": EngineCheckResult::toJson, "networks": [ { "name", "path", "origin", "check" } ] } ] }
// origin: "added", "found" (Find engines), or "downloaded" by the app (BL-53: Lc0, the Maia networks). Remove deletes a
// downloaded one's files too, at a later start when something still runs them; any other's stay where they are.
// networks (BL-54): the network files added to an engine that plays with them (Lc0's WeightsFile), known by their
// file's name (a character asks for "maia-1100.pb.gz"); only a character's game uses one, else the engine's own.
// own (BL-53): the Stockfish that the app downloaded, and the downloads (folders, networks) still to be deleted:
//   "own": { "path": "…/engines/stockfish-19/…exe", "replaced": [ "…/engines/stockfish-18" ] }
// Otherwise the bundled engine isn't stored. No file is ever copied, and only what the app downloaded is deleted.
class EngineList : public QAbstractListModel
{
	Q_OBJECT
	Q_PROPERTY(int count READ count NOTIFY listChanged)
	Q_PROPERTY(QString defaultId READ defaultId NOTIFY listChanged)   // BundledId unless an added engine was chosen
	Q_PROPERTY(bool adding READ adding NOTIFY addingChanged)          // add() is checking an engine
	Q_PROPERTY(QString addingPath READ addingPath NOTIFY addingChanged)
	// The engine used now: "checking" (looked for at start), "ok", "missing" (none answered).
	Q_PROPERTY(QString state READ state NOTIFY engineChanged)
	Q_PROPERTY(bool found READ found NOTIFY engineChanged)
	Q_PROPERTY(QString name READ name NOTIFY engineChanged)           // "Stockfish 17.1", "Lc0 v0.32.1"
	Q_PROPERTY(QString author READ author NOTIFY engineChanged)
	Q_PROPERTY(QString path READ path NOTIFY engineChanged)           // native separators
	Q_PROPERTY(bool bundled READ bundled NOTIFY engineChanged)
	Q_PROPERTY(bool playsChess960 READ playsChess960 NOTIFY engineChanged)
	Q_PROPERTY(bool hasStrengthLimit READ hasStrengthLimit NOTIFY engineChanged) // UCI_Elo: levels 3–5 use it
	// The default can't be used: "Lc0 wasn't found at D:\…; the robot plays Stockfish." ("" when it can).
	Q_PROPERTY(QString fallbackMessage READ fallbackMessage NOTIFY engineChanged)
	Q_PROPERTY(QString bundledName READ bundledName NOTIFY listChanged) // "Stockfish 17.1", or "Stockfish"
	// BL-06 step 3: the engines a robot game can be set up with (the computer-game dialog's Engine box): those
	// whose check passed, the one used now first; each engineInfo().
	Q_PROPERTY(QVariantList gameEngines READ gameEngines NOTIFY gameEnginesChanged)
	// BL-06 step 4: Find engines. `finding` while it looks and gives each file found its quick look;
	// `foundEngines` the ones that answered and aren't in the list, { path, name, author, abilities };
	// `findStatus` what it does now ("Looking in D:\Tools…", "Checking lc0.exe…") or what it came to.
	Q_PROPERTY(bool finding READ finding NOTIFY foundChanged)
	Q_PROPERTY(QVariantList foundEngines READ foundEngines NOTIFY foundChanged)
	Q_PROPERTY(QString findStatus READ findStatus NOTIFY foundChanged)

public:
	static constexpr const char* BundledId = "bundled";

	// One engine for a robot game (BL-06 step 3): its id in the list, its path for UciConnector ("" the bundled
	// one: UciConnector::EngineCandidates), what it said of itself.
	class GameEngine
	{
	public:
		GameEngine() = default;
		GameEngine(const QString& id, const QString& path, const QString& name, const QString& author, bool bundled)
			: _id(id), _path(path), _name(name), _author(author), _bundled(bundled) {}
		QString id() const { return _id; }
		QString path() const { return _path; }
		QString name() const { return _name; }
		QString author() const { return _author; }
		bool    bundled() const { return _bundled; }
	private:
		QString _id = QString::fromLatin1(BundledId);
		QString _path, _name, _author;
		bool    _bundled = true;
	};

	enum Roles {
		IdRole = Qt::UserRole + 1,
		NameRole,      // "Lc0 v0.32.1" (the file's name until it answered)
		AuthorRole,
		PathRole,      // native separators
		BundledRole,
		StateRole,     // "ok", "checking", "failed", "missing"
		ErrorRole,     // why it failed or is missing
		AbilitiesRole, // EngineCheckResult::abilities()
		IsDefaultRole,
		InUseRole,     // the robot and the analysis use it now
		TakesNetworksRole, // BL-54: network files can be added to it
		NetworksRole,  // [{ name, path, state, error, download }], the states as the engine's, `download` as below
		DownloadRole,  // BL-53: "41 MB", what Remove deletes of an engine that the app downloaded; "" for any other
	};

	explicit EngineList(QObject* parent = nullptr);

	// Reads engines.json, looks for the bundled engine and at the default (once the event loop runs).
	void start();
	// <data>/engines.json (AppConfig::appDataDir at the call).
	static QString filePath();

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	int count() const { return (int)_entries.size(); }
	QString defaultId() const { return _defaultId; }
	bool adding() const { return !_addingPath.isEmpty(); }
	QString addingPath() const { return _addingPath; }
	QString state() const;
	bool found() const { return state() == QLatin1String("ok"); }
	QString name() const;
	QString author() const;
	QString path() const;
	bool bundled() const { return usedIndex() == 0; }
	bool playsChess960() const;
	bool hasStrengthLimit() const;
	QString fallbackMessage() const;
	QString bundledName() const;
	QString bundledState() const { return _entries[0].state; }
	QString bundledIdName() const { return _entries[0].check.name(); } // its `id name`, "" until one answered

	// BL-53: the Stockfish that the app downloaded and checked is its bundled one from now on; the one downloaded
	// before is deleted once nothing runs it (at the next start at the latest).
	void setOwnEngine(const QString& path, const EngineCheckResult& check);
	// BL-53: an engine that the app downloaded and checked joins the list; the one of that name ("Lc0") downloaded before
	// is replaced: its id, its networks and the choice of it stay, its folder goes as Stockfish's does.
	void addDownloaded(const QString& engineName, const QString& path, const EngineCheckResult& check);
	// A network downloaded and checked with that engine; one of its name there is replaced. False: no such engine.
	bool addDownloadedNetwork(const QString& engineId, const QString& path, const EngineCheckResult& check);
	// A game or an analysis was given this engine or network, and may start it any time: a download is deleted at a later
	// start then, not in this run.
	void keepForThisRun(const QString& path);
	bool hasDownloaded(const QString& engineName) const { return downloadedRow(engineName) > 0; }
	bool hasEngine(const QString& engineName) const;         // one of that name can be used, or is looked at
	QString downloadedIdName(const QString& engineName) const; // the downloaded one's `id name`, "" unless it can be used
	bool lacksNetwork(const QString& engineId, const QString& name) const; // not there, missing or failed
	QString networkEnginePath(const QString& engineId) const; // a listed engine that takes networks (usable() or not), else ""

	// The engine for a robot game or an analysis that starts now: its path for UciConnector, "" for the
	// bundled one (UciConnector::EngineCandidates, as before BL-06).
	QString enginePathForGame() const { return bundled() ? QString() : _entries[usedIndex()].path; }

	// BL-06 step 3: the engine a robot game was set up with. usable(id): the bundled one, or one whose check
	// passed. gameEngine(id): that engine when usable, else the one used now ("" too: the one used now).
	QVariantList gameEngines() const;
	QString usedId() const { return _entries[usedIndex()].id; }
	bool usable(const QString& id) const;
	GameEngine gameEngine(const QString& id) const;
	// A kept game's engine (it has no path: matched by its name and author): the bundled one for a bundled
	// engine, else the first usable one of that name; else a downloaded one whose version alone differs (BL-53: the app
	// updated it since); "" when none is.
	QString idOf(const QString& name, const QString& author, bool bundled) const;
	// { engineId, name, bundled, isDefault, playsChess960, hasStrengthLimit, takesNetworks } ("" or an id not listed: the
	// engine used now): the setup dialog, the levels help.
	Q_INVOKABLE QVariantMap engineInfo(const QString& id) const;

	// Adds an engine by its exe (a path or a file: URL) once its full check passed: addFinished(ok, message).
	// False (nothing started) for one already in the list, a file that isn't there, or while another is added.
	Q_INVOKABLE bool add(const QString& pathOrUrl);
	Q_INVOKABLE void remove(const QString& id);       // from the list, and a download's files; the bundled one stays
	Q_INVOKABLE bool choose(const QString& id);       // the default; only one whose check passed
	Q_INVOKABLE void check(const QString& id);        // Check again (the bundled one: its quick look)
	// BL-54: an engine's network files. addNetwork: added once the engine has played a move with it, told by
	// addFinished as add() is; false (nothing started) for an engine that takes none or isn't usable, a name it has
	// already, a file that isn't there, or while something is added. removeNetwork: as remove().
	Q_INVOKABLE bool addNetwork(const QString& engineId, const QString& pathOrUrl);
	Q_INVOKABLE void removeNetwork(const QString& engineId, const QString& name);
	Q_INVOKABLE void checkNetwork(const QString& engineId, const QString& name);
	// Its file, "" unless both the engine and the network can be used now.
	QString networkPath(const QString& engineId, const QString& name) const;

	// Looks again while the engine used now is missing (Settings, a game page's moves panel: AppInfo).
	Q_INVOKABLE void probe();

	// BL-06 step 4: looks for known engines (EngineSearch): "" the usual places, else that folder (a path or a
	// file: URL), two levels down. Each file found that isn't in the list gets the quick look (`uci`); those that
	// answer are `foundEngines`, which add() takes with the full check (then off the found list). A new find
	// stops the one running. findFinished(found, message) when done.
	Q_INVOKABLE void find(const QString& folderOrUrl = QString());
	Q_INVOKABLE void stopFinding();
	bool finding() const { return _finding; }
	QVariantList foundEngines() const { return _found; }
	QString findStatus() const { return _findStatus; }

signals:
	void listChanged();
	void engineChanged();
	void addingChanged();
	void gameEnginesChanged();
	void addFinished(bool ok, const QString& message); // ok: "Lc0 v0.32.1 was added."; else why not
	void foundChanged();
	void findFinished(int found, const QString& message); // found: the engines listed in foundEngines

private:
	struct Network
	{
		QString name, path, state, error; // state "ok", "checking", "failed", "missing"
		QString origin;                   // "added" or "downloaded"
		EngineCheckResult check;
	};
	struct Entry
	{
		QString id, path, origin; // origin "bundled", "added", "found" or "downloaded"
		qint64 folderSize = 0;    // a downloaded one's
		QString name, author;
		QString state = QStringLiteral("checking");
		QString error;
		EngineCheckResult check;
		QList<Network> networks;
	};
	// A full check waiting or running: an engine's, or one of its networks'.
	struct CheckJob
	{
		QString engineId, network;
		bool operator==(const CheckJob&) const = default;
	};

	static QString entryName(const Entry& e); // its `id name`, else its file's name
	int usedIndex() const;         // the default when its check passed, else 0 (the bundled one)
	int indexOf(const QString& id) const;
	int indexOfPath(const QString& path) const;
	void load();
	void save() const;
	void probeBundled();
	void probeBundledNext();
	void useOwnEngine(bool on);    // UciConnector's first candidate
	void setBundled(const EngineCheckResult& result);
	void removeReplaced();
	void removeReplacedSoon();     // now, and once more when an engine was just being stopped
	bool usesDownload(const QString& download) const; // a folder or a network that something here still needs
	int downloadedRow(const QString& engineName) const; // -1: none
	static bool isNamed(const Entry& e, const QString& engineName);
	static bool isDownload(const QString& path); // a folder or a network that _replaced may name
	static QString downloadText(const Entry& e); // DownloadRole
	void lookAtDefault();          // at start, and when probe() looks again
	void quickLook(const QString& id);
	void runChecks();              // the queue of full checks, one at a time
	void setState(int row, const QString& state, const QString& error = QString());
	void rowChanged(int row);
	void onCheckFinished(const QString& path, const EngineCheckResult& result);
	void onAddChecked(const QString& path, const EngineCheckResult& result);
	void onNetworkAddChecked(const QString& engineId, const QString& path, const EngineCheckResult& result);
	Network* findNetwork(const QString& engineId, const QString& name); // null when there is none
	static Network networkFromJson(const QJsonObject& o);
	static QString localPath(const QString& pathOrUrl); // absolute, native; "" for ""
	QString newId(const QString& path) const;
	void logUsed() const;
	void onSearchFinished(const QStringList& paths);
	void lookAtFoundNext();
	void endFind();
	int indexOfFound(const QString& path) const;

	QList<Entry> _entries;          // [0]: the bundled engine
	QString _defaultId = QString::fromLatin1(BundledId);
	QString _addingPath;
	QStringList _bundledCandidates; // not tried yet
	bool _probingBundled = false;
	int _bundledRequest = 0;        // the answer to a probe that was overtaken is ignored
	QString _ownPath;               // BL-53: the downloaded Stockfish (native separators), "" none
	QStringList _replaced;          // downloads (folders, networks) replaced or removed, to be deleted
	QStringList _kept;              // keepForThisRun()'s downloads
	QList<CheckJob> _toCheck;
	CheckJob _checking;             // no engineId: none
	QString _addingTo;              // addNetwork(): the engine's id
	EngineCheck* _checker;          // Check again, a changed file
	EngineCheck* _adder;            // add()
	mutable int _lastUsed = -1;     // what logUsed() said last
	mutable QString _lastFallback;
	EngineSearch* _search;          // find()
	bool _finding = false;
	int _findRequest = 0;           // a handshake of a find stopped or replaced is ignored
	QString _findWhere;             // "" the usual places, else the folder (native separators)
	QStringList _toLookAt;          // files found, not looked at yet
	int _foundListed = 0, _foundSilent = 0; // in the list already; no answer to `uci`
	QVariantList _found;
	QString _findStatus;
};
