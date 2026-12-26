#pragma once

#include <QObject>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>

class AppServices;
class FakeDownloads;
class FakeLichessServer;
class QQmlEngine;

// Qt Quick Test's setup object (BL-05): the app's services on a fresh data folder, made by the
// app's own AppServices, so a test runs what main.cpp runs. One test file per process: the
// services and their profile are the file's own (scripts\Run-UiTests.ps1 runs them one by one).
// Also the run's options for the tests, QML singleton `TestRun` (`import ChessGuiTests`), from the
// environment Run-UiTests.ps1 sets.
class TestSetup : public QObject
{
	Q_OBJECT
	// Where a failed test function leaves its picture: <resultsDir>/<file>-<function>.png ("": nowhere)
	Q_PROPERTY(QString resultsDir READ resultsDir CONSTANT)
	// A pause after each action, to watch a run in a real window (-Visible), ms
	Q_PROPERTY(int stepDelay READ stepDelay CONSTANT)
	// Watched (-Visible): the window on the screen, centred, and after a failure it stays up until closed
	Q_PROPERTY(bool watched READ watched CONSTANT)
	// Which run of a test file that runs more than once on the same data folder ("// ui-test-runs: 2":
	// a restart), from 1
	Q_PROPERTY(int run READ run CONSTANT)
	// BL-39: the folder of the tests' compiled QML (QML_DISK_CACHE_PATH), not the app's
	Q_PROPERTY(QString qmlCachePath READ qmlCachePath CONSTANT)

public:
	TestSetup();
	~TestSetup() override;

	QString resultsDir() const { return _resultsDir; }
	int stepDelay() const { return _stepDelay; }
	bool watched() const { return _watched; }
	int run() const { return _run; }
	QString qmlCachePath() const { return _qmlCachePath; }

	// The robot of the next game (FakeUci, read when its engine starts): the game it follows, in UCI
	// ("e2e4 e7e5 …", it plays its own half), and how long it thinks before each answer.
	Q_INVOKABLE void setEngine(const QString& moves, int delayMs = 0);
	// From now on the engine is FakeUci, in a file run without one (// ui-test-engine: none): as if it
	// was found late, e.g. a first start slower than the look at start (BL-25 review).
	Q_INVOKABLE void useFakeEngine();
	// BL-53: no engine is named any more (CHESS_ENGINE_PATH), so the one that the app downloaded (FakeDownloads') is its
	// engine. Only where it is there, or comes next: else the app would find a real Stockfish.
	Q_INVOKABLE void useDownloadedEngine();
	// The active profile linked to Lichess as `username` (FakeLichess's player), as the sign-in ends:
	// the account, the ongoing games and the event stream follow, from FakeLichess. Lichess's sign-in
	// page itself (LichessAuth) is lichess.org's: not in a test.
	Q_INVOKABLE void linkLichess(const QString& username);
	// The profile's account at FakeRookrelay.url becomes a "user" or "guest", its token and name kept.
	Q_INVOKABLE void setRookrelayKind(const QString& kind);
	// BL-19: that many finished two-player games (Fool's mate, vs Guest) in the active profile's library,
	// a day apart and older than any game played in the test: many games without playing them.
	Q_INVOKABLE void addFinishedGames(int count);
	// LI-14: a kept Lichess game (lichess-kept0001): a rated Rapid 10+5 win as White vs GM Magnus (2850),
	// 1. e4 e5 2. Nf3 Nc6 3. Bb5, on 20 Nov 2026; its id.
	Q_INVOKABLE QString addLichessGame();
	// BL-54: an unfinished game (1. e4 e5) against a character this version doesn't have, "Gone"; its id.
	Q_INVOKABLE QString addGoneCharacterGame();
	// An unfinished two-player game whose third move can't be played (a damaged record); its id.
	Q_INVOKABLE QString addDamagedGame();
	// BL-20: a finished two-player game whose file is then edited on disk (its result turned round), as a
	// player might: the next start sets it aside. Its id.
	Q_INVOKABLE QString addEditedGame();
	// BL-20 step 2: the active profile's rating.json written by hand (2400 after 50 games, a made-up
	// signature): the next start restores the rating (no rated game kept: it starts again).
	Q_INVOKABLE void editRatingFile();
	// A file in the test's data folder, as a URL (e.g. for Export PGN), and a text file's contents.
	Q_INVOKABLE QUrl fileUrl(const QString& name) const;
	Q_INVOKABLE QString readTextFile(const QUrl& file) const;
	// The clipboard's text (LI-10: a game's Copy link).
	Q_INVOKABLE QString clipboardText() const;
	// The names of the files in a folder (BL-39: the compiled QML in qmlCachePath).
	Q_INVOKABLE QStringList filesIn(const QString& folder) const;
	// BL-06: FakeUci copied as another engine, <data>/test-engines/<folder>/FakeUci.exe (never renamed), with its own modes
	// (fakeuci.env: "FAKEUCI_NAME=Lc0 v0.32.1 (fake)", "FAKEUCI_WITHOUT=UCI_Elo …"); its native path.
	Q_INVOKABLE QString copyFakeEngine(const QString& folderName, const QStringList& settings);
	// BL-54: a text file in the data folder (a network for a FAKEUCI_NETWORKS=1 copy); its native path.
	Q_INVOKABLE QString writeTestFile(const QString& name, const QString& text) const;
	// A file gone (an engine's exe: a drive unplugged); false while it can't be (a process still has it).
	Q_INVOKABLE bool removeFile(const QString& path) const;

public slots:
	void applicationAvailable();
	void qmlEngineAvailable(QQmlEngine* engine);

private:
	std::unique_ptr<QTemporaryDir> _tempDataDir;
	QString _dataDir; // the temporary one, or CHESS_UI_TEST_DATA_DIR (kept from one run to the next)
	std::unique_ptr<AppServices> _services;
	FakeLichessServer* _lichess = nullptr; // the app's Lichess in every test file: never lichess.org
	FakeLichessServer* _rookrelay = nullptr; // LI-18 step 5b: a rookrelay server, at the address a test links
	FakeDownloads* _downloads = nullptr; // BL-53: GitHub, for the engines' downloads
	int _engines = 0;
	QString _resultsDir;
	int _stepDelay = 0;
	bool _watched = false;
	int _run = 1;
	QString _qmlCachePath;
};
