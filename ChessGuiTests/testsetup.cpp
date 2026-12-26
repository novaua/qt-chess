#include "testsetup.h"

#include "AppConfig.h"
#include "appservices.h"
#include "crashdump.h"
#include "enginecatalog.h"
#include "enginesearch.h"
#include "fakedownloads.h"
#include "fakelichessserver.h"
#include "filedownload.h"
#include "gamelibrary.h"
#include "OnlineClient.h"
#include "OnlineHub.h"
#include "UserManager.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QSettings>
#include <QtQml/qqml.h>
#include <cstdlib>

TestSetup::TestSetup()
	: _resultsDir(qEnvironmentVariable("CHESS_UI_TEST_RESULTS"))
	, _stepDelay(qMax(0, qEnvironmentVariableIntValue("CHESS_UI_TEST_STEP_MS")))
	, _watched(qEnvironmentVariableIntValue("CHESS_UI_TEST_WATCHED") != 0)
	, _run(qMax(1, qEnvironmentVariableIntValue("CHESS_UI_TEST_RUN")))
{
}
TestSetup::~TestSetup() = default;

// Before the first test file: a fresh profile folder (users, settings, saves), as --data-dir does,
// then the services, which read it.
void TestSetup::applicationAvailable()
{
	// A test file that runs twice (a restart) gets its folder from Run-UiTests.ps1, the same for both. Else one
	// beside the tests, not in %TEMP%: Windows Defender takes a copy of FakeUci started there for a trojan.
	_dataDir = qEnvironmentVariable("CHESS_UI_TEST_DATA_DIR");
	if (_dataDir.isEmpty()) {
		const QString base = QCoreApplication::applicationDirPath() + QStringLiteral("/test-data");
		QDir().mkpath(base);
		_tempDataDir = std::make_unique<QTemporaryDir>(base + QStringLiteral("/ui-XXXXXX"));
		_dataDir = _tempDataDir->path();
	} else
		QDir().mkpath(_dataDir);

	// The robot is FakeUci, built next to the tests: never Stockfish, which may not be there (GitHub)
	// and doesn't play the same moves twice. An empty one counts as none (BL-37: a shell can hold it empty,
	// and the app then looks for its own engine, Stockfish).
	if (qEnvironmentVariableIsEmpty("CHESS_ENGINE_PATH"))
		qputenv("CHESS_ENGINE_PATH", QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/FakeUci.exe").toUtf8());
	setEngine({});
	EngineSearch::setExtraNames({ QStringLiteral("fakeuci*") }); // its copies are found under its own name

	// BL-39: the tests' compiled QML apart from the app's (the same names): never rewritten under a running app.
	_qmlCachePath = AppConfig::useOwnQmlCache();

	AppConfig::setAppDataDir(_dataDir);
	QSettings::setDefaultFormat(QSettings::IniFormat);
	QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, _dataDir);

	// Children of the app: the QML singletons outlive the test file's engine, as in main.cpp.
	// Lichess is FakeLichess on 127.0.0.1 (BL-05 step 4c): online, but nothing reaches lichess.org,
	// and without linkLichess() there is no token, so nothing is asked of it at all.
	// LI-18: the app's plugins (online\ beside the tests), or none in a file run without them
	// ("// ui-test-online: none": Run-UiTests.ps1 sets CHESS_UI_TEST_ONLINE=none).
	const bool online = qEnvironmentVariable("CHESS_UI_TEST_ONLINE") != QLatin1String("none");
	const QString pluginDir = online ? AppServices::defaultPluginDir() : _dataDir + QStringLiteral("/no-plugins");
	_lichess = new FakeLichessServer(QCoreApplication::instance());
	_rookrelay = new FakeLichessServer(QCoreApplication::instance(), true);
	// BL-53: the Engines dialog asks FakeDownloads for the newest engines, never GitHub.
	_downloads = new FakeDownloads(QCoreApplication::instance());
	EngineCatalog::setSitesForTest(_downloads->url(), _downloads->url(), QStringLiteral("FakeUci*.exe"),
	                               FakeDownloads::networkFile());
	FileDownload::allowLocalHttpForTest(true);
	_services = std::make_unique<AppServices>(QCoreApplication::instance(), false, pluginDir);
	if (OnlineClient* lichess = _services->onlineHub()->client(QStringLiteral("lichess"))) {
		lichess->setBaseUrl(_lichess->url());
		lichess->setAssetBaseUrl(_lichess->url()); // LI-11: the flairs' images too
		// A lost stream is tried again after 0.2 s (then 0.4, 0.8, …), a move without an answer gives up
		// after 3 s; FakeLichess's keep-alive comes every second, well inside the 10 s of silence.
		lichess->setStreamTiming(10000, 200, 3000, 1000, 2000);
	} else if (online) {
		qCritical() << "TestSetup: no Lichess plugin in" << pluginDir;
	}
	// LI-18 step 5b: rookrelay plays at the address its account was linked at (a test links FakeRookrelay.url);
	// until then at the plugin's default, where nothing is asked without a token. The same short waits.
	if (OnlineClient* rookrelay = _services->onlineHub()->client(QStringLiteral("rookrelay"))) {
		rookrelay->setStreamTiming(10000, 200, 3000, 1000, 2000);
		rookrelay->setSeekNearTiming(500, 300); // LI-40
	}
	_services->start();
	_services->registerQmlTypes();
	qmlRegisterSingletonInstance("ChessGuiTests", 1, 0, "TestRun", this);
	qmlRegisterSingletonInstance("ChessGuiTests", 1, 0, "FakeLichess", _lichess);
	qmlRegisterSingletonInstance("ChessGuiTests", 1, 0, "FakeRookrelay", _rookrelay);
	qmlRegisterSingletonInstance("ChessGuiTests", 1, 0, "FakeDownloads", _downloads);
}

// The engine process gets this process's environment when it starts.
void TestSetup::useFakeEngine()
{
	qputenv("CHESS_ENGINE_PATH", QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/FakeUci.exe").toUtf8());
}

void TestSetup::useDownloadedEngine()
{
	qunsetenv("CHESS_ENGINE_PATH");
}

void TestSetup::setEngine(const QString& moves, int delayMs)
{
	qputenv("FAKEUCI_MOVES", moves.toUtf8());
	qputenv("FAKEUCI_DELAY_MS", QByteArray::number(qMax(0, delayMs)));
}

void TestSetup::linkLichess(const QString& username)
{
	// Lichess's account at lichess.org's address (its client's base is FakeLichess's: setBaseUrl), also
	// without the plugin (tst_noOnline: the profile keeps it).
	_services->userManager()->saveAccount(QStringLiteral("lichess"), QStringLiteral("https://lichess.org"),
	                                      QStringLiteral("fake-token"), username);
}

void TestSetup::setRookrelayKind(const QString& kind)
{
	UserManager* users = _services->userManager();
	const QString server = QStringLiteral("rookrelay");
	users->saveAccount(server, _rookrelay->url(), users->accountToken(server, _rookrelay->url()), _rookrelay->username(), kind);
}

void TestSetup::addFinishedGames(int count)
{
	const QDateTime now = QDateTime::currentDateTime();
	for (int i = 0; i < count; ++i) {
		GameRecord r;
		r.kind = QStringLiteral("local");
		r.opponentName = QStringLiteral("Guest");
		r.setMoves({ "f2f3", "e7e5", "g2g4", "d8h4" });
		r.startedAt = now.addDays(-30 - i);
		r.finishedAt = r.startedAt.addSecs(60);
		r.finished = true;
		r.result = QStringLiteral("0-1");
		r.resultText = QStringLiteral("Guest wins by checkmate");
		r.resultRecorded = true;
		_services->gameLibrary()->put(r);
	}
}

QString TestSetup::addLichessGame()
{
	GameRecord r;
	r.id = GameRecord::onlineRecordId(QStringLiteral("lichess"), QStringLiteral("kept0001"));
	r.kind = QStringLiteral("online");
	r.opponentName = QStringLiteral("Magnus");
	r.setMoves({ "e2e4", "e7e5", "g1f3", "b8c6", "f1b5" });
	r.startedAt = QDateTime(QDate(2026, 11, 20), QTime(12, 0));
	r.finishedAt = r.startedAt.addSecs(900);
	r.finished = true;
	r.result = QStringLiteral("1-0");
	r.resultText = QStringLiteral("Magnus resigned");
	r.resultRecorded = true;
	r.clockLimitSec = 600;
	r.clockIncSec = 5;
	r.online = OnlineGameInfo(QStringLiteral("lichess"), QStringLiteral("Lichess"), QStringLiteral("https://lichess.org/kept0001"),
		QStringLiteral("kept0001"), true, QStringLiteral("rapid"), 0,
		OnlinePlayer::fromJson(QJsonObject{ { "id", "testerchess" }, { "name", "TesterChess" }, { "rating", 1650 } }),
		OnlinePlayer::fromJson(QJsonObject{ { "id", "magnus" }, { "name", "Magnus" }, { "title", "GM" }, { "rating", 2850 } }));
	return _services->gameLibrary()->put(r);
}

QString TestSetup::addGoneCharacterGame()
{
	GameRecord r;
	r.kind = QStringLiteral("computer");
	r.opponentName = QStringLiteral("Gone");
	r.opponentAvatar = QStringLiteral("alien");
	r.character = GameCharacter(QStringLiteral("gone"), QStringLiteral("Gone"));
	r.engines = RobotEngines(RobotEngine(QStringLiteral("Stockfish 17.1"), QStringLiteral("the Stockfish developers"), true));
	r.setMoves({ "e2e4", "e7e5" });
	r.startedAt = QDateTime::currentDateTime().addDays(-1);
	return _services->gameLibrary()->put(r);
}

QString TestSetup::addDamagedGame()
{
	GameRecord r;
	r.kind = QStringLiteral("local");
	r.opponentName = QStringLiteral("Guest");
	r.moves = QStringList{ "e2e4", "e7e5", "e4e6", "g8f6" }; // e4-e6: the pawn on e5 is in the way
	r.startedAt = QDateTime::currentDateTime().addDays(-60);
	return _services->gameLibrary()->put(r);
}

void TestSetup::editRatingFile()
{
	QFile file(GameLibrary::ratingFilePathOf(_services->gameLibrary()->userId()));
	if (!file.open(QIODevice::WriteOnly))
		qCritical() << "TestSetup: can't write" << file.fileName();
	file.write(R"({"version":1,"rating":{"games":50,"value":2400},"sig":"1:00"})");
}

QString TestSetup::addEditedGame()
{
	GameLibrary* library = _services->gameLibrary();
	GameRecord r;
	r.kind = QStringLiteral("local");
	r.opponentName = QStringLiteral("Guest");
	r.setMoves({ "f2f3", "e7e5", "g2g4", "d8h4" });
	r.startedAt = QDateTime::currentDateTime().addDays(-60);
	r.finishedAt = r.startedAt.addSecs(60);
	r.finished = true;
	r.result = QStringLiteral("0-1");
	r.resultText = QStringLiteral("Guest wins by checkmate");
	const QString id = library->put(r);
	library->flush();
	QFile file(GameLibrary::gameFilePathOf(library->userId(), id));
	if (!file.open(QIODevice::ReadWrite))
		qCritical() << "TestSetup: can't edit" << file.fileName();
	QByteArray content = file.readAll();
	content.replace("\"result\":\"0-1\"", "\"result\":\"1-0\"");
	file.resize(0);
	file.write(content);
	return id;
}

QUrl TestSetup::fileUrl(const QString& name) const
{
	return QUrl::fromLocalFile(QDir(_dataDir).filePath(name));
}

QString TestSetup::readTextFile(const QUrl& file) const
{
	QFile f(file.toLocalFile());
	return f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();
}

QString TestSetup::clipboardText() const
{
	return QGuiApplication::clipboard()->text();
}

QStringList TestSetup::filesIn(const QString& folder) const
{
	return QDir(folder).entryList(QDir::Files);
}

// The singletons are global, so a second test file in this process would see the first one's
// profile and game: stop, instead of tests that pass or fail by the order they ran in.
void TestSetup::qmlEngineAvailable(QQmlEngine*)
{
	if (++_engines == 1) {
		// BL-60: a crash leaves a dump. Here, not earlier: Qt Test has set its own crash handler by now.
		CrashDump::install(qEnvironmentVariable("CHESS_UI_TEST_DUMP").toStdWString());
		return;
	}
	qCritical() << "ChessGuiTests: one test file per process: -input qml\\tst_<name>.qml"
	               " (scripts\\Run-UiTests.ps1 runs them all that way).";
	std::exit(3);
}

QString TestSetup::copyFakeEngine(const QString& folderName, const QStringList& settings)
{
	const QString folder = _dataDir + QStringLiteral("/test-engines/") + folderName;
	QDir().mkpath(folder);
	const QString exe = folder + QStringLiteral("/FakeUci.exe");
	QFile::remove(exe);
	QFile::copy(QCoreApplication::applicationDirPath() + QStringLiteral("/FakeUci.exe"), exe);
	QFile env(folder + QStringLiteral("/fakeuci.env"));
	if (env.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
		env.write(settings.join(QLatin1Char('\n')).toUtf8() + '\n');
	return QDir::toNativeSeparators(exe);
}

QString TestSetup::writeTestFile(const QString& name, const QString& text) const
{
	const QString path = _dataDir + QLatin1Char('/') + name;
	QFile file(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		file.write(text.toUtf8());
	return QDir::toNativeSeparators(path);
}

bool TestSetup::removeFile(const QString& path) const
{
	return QFile::remove(path) || !QFile::exists(path);
}
