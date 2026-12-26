#include "stdafx.h"

#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QtQml/qqml.h>
#include "chessconnector.h"
#include "appservices.h"
#include "applog.h"
#include "frametrace.h"
#include "guiwatchdog.h"
#include "sceneinput.h"
#include "AppInfo.h"
#include "AppConfig.h"
#include "AvatarProvider.h"
#include "UserManager.h"
#include "OnlineClient.h"
#include "OnlineHub.h"
#include "enginecatalog.h"
#include "enginedownloads.h"
#include "enginelist.h"
#include "filedownload.h"
#include "gamelibrary.h"
#include "gameanalysis.h"

#include <QQuickStyle>
#include <QQuickWindow>
#include <QCommandLineParser>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTextStream>
#include <QDateTime>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QDir>
#include <memory>
#include <optional>
#include <windows.h>

void customLogMessageHandler(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
	static const char* typeStr[] = { "DEBUG", "WARN ", "CRIT ", "FATAL", "INFO " };
	AppLog::write(typeStr[type], msg);
	OutputDebugStringW(reinterpret_cast<const WCHAR*>((msg + u'\n').utf16()));
}

// Screenshot scenes with several profiles, a linked Lichess account, statistics or backups. No network:
// the token is a placeholder and the account isn't refreshed in screenshot mode.
static void seedScreenshotProfiles(UserManager* um, const OnlineClient* lichess, QVariantMap& sceneMap)
{
	const QString scene = sceneMap.value("scene").toString();
	if (scene == "restore") { // two backups: the profiles before Alice, and now (the same as users.json)
		um->createUser("Bob", "fox");
		um->createUser("Tester", "wizard");
		um->backupNow();
		um->createUser("Alice", "girl");
		um->login(um->users().first().toMap().value("id").toString());
		um->backupNow();
		// Fixed times (the list shows them), so the picture is the same on every run.
		for (const auto& [n, time] : { std::pair{ 1, QTime(9, 30) }, std::pair{ 2, QTime(9, 0) } }) {
			QFile backup(UserManager::backupFilePath(n));
			if (backup.open(QIODevice::ReadWrite))
				backup.setFileTime(QDateTime(QDate::currentDate(), time), QFileDevice::FileModificationTime);
		}
		return;
	}
	// The Online page's "Your games" and Home's Continue (LI-04): fixed rows, no network.
	if (scene == "online" || scene == "online-game-menu" || scene == "continue" || scene == "continue-online" || scene == "continue-list"
	    || scene == "continue-list-online" || scene == "continue-list-starting" || scene == "continue-starting") {
		sceneMap["ongoingGames"] = lichess->parseOngoingGames(QJsonDocument::fromJson(R"({ "nowPlaying": [
			{ "gameId": "aEPqtBMc", "color": "white", "isMyTurn": true, "secondsLeft": 540,
			  "fen": "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3", "lastMove": "b8c6",
			  "opponent": { "id": "friend", "username": "Friend", "rating": 1650 },
			  "speed": "rapid", "source": "friend", "variant": { "key": "standard" } },
			{ "gameId": "OHp33WmD", "color": "black", "isMyTurn": false, "secondsLeft": 190000,
			  "fen": "rnbqkb1r/pppppppp/5n2/8/3P4/8/PPP1PPPP/RNBQKBNR", "lastMove": "g8f6",
			  "opponent": { "id": null, "username": "Anonymous" },
			  "speed": "correspondence", "source": "friend", "variant": { "key": "standard" } },
			{ "gameId": "rvaeSdJE", "color": "white", "isMyTurn": true,
			  "fen": "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR",
			  "opponent": { "id": null, "username": "AI", "ai": 3 },
			  "speed": "correspondence", "source": "ai", "variant": { "key": "standard" } },
			{ "gameId": "TiGeHdSm", "color": "black", "isMyTurn": false, "secondsLeft": 150,
			  "fen": "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR", "lastMove": "c7c5",
			  "opponent": { "id": "speedy", "username": "Speedy", "rating": 1890 },
			  "speed": "blitz", "source": "lobby", "variant": { "key": "standard" } }
		] })").object());
		// Home's Continue rejoins only the one game there is (with more it opens the list).
		if (scene == "continue-starting")
			sceneMap["ongoingGames"] = QVariantList{ sceneMap["ongoingGames"].toList().first() };
	}
	if (!QStringList{ "profiles", "login", "profile", "profile-local", "profile-expired", "import",
	                  "online", "online-game-menu", "online-recent", "online-empty", "online-blitz", "online-challenge", "online-960", "online-days", "continue", "continue-online",
	                  "quick-pairing", "quick-pairing-waiting", "quick-pairing-nearby", "quick-pairing-indicator", "seek-dialog", "seek-dialog-blitz", "seek-dialog-days", "continue-list", "continue-list-online", "continue-list-starting", "continue-starting", "takeback",
	                  "clock-online", "clock-correspondence", "premove", "premove-capture", "premove-played", "premove-dropped", "reconnecting", "rejoin",
	                  "challenge", "challenge-accepting", "challenge-unplayable", "challenge-ingame", "online-challenges", "online-challenges-decline",
	                  "draw-offer", "messages", "opponent-left", "opponent-left-claim", "opponent-left-turn",
	                  "opponent-left-error", "lichess-result", "lichess-new-opponent", "first-move", "first-move-aborted", "chat-badge", "chat-open", "chat-open-ended", "games", "games-empty", "games-filter", "games-lichess", "analysis", "robots-game", "games-robots" }.contains(scene))
		return;
	um->createUser("Bob", "fox");
	const QString bob = um->activeUserId();
	um->createUser("Alice", "girl");
	const QString alice = um->activeUserId();
	um->createUser("Tester", "wizard");
	const QString me = um->activeUserId();
	if (scene != "profile-local") {
		const QString server = lichess->server().id();
		um->saveAccount(server, lichess->server().apiUrl(), "screenshot-token", "TesterChess");
		um->setAccountState(server, "TesterChess", {
			{ "blitz",     QVariantMap{ { "rating", 1612 }, { "games", 214 }, { "prov", false } } },
			{ "rapid",     QVariantMap{ { "rating", 1688 }, { "games", 57 },  { "prov", false } } },
			{ "classical", QVariantMap{ { "rating", 1500 }, { "games", 3 },   { "prov", true } } },
			{ "chess960",  QVariantMap{ { "rating", 1534 }, { "games", 9 },   { "prov", true } } }, // LI-01A stage 2
		});
		if (scene == "profile-expired")
			um->setAccountExpired(server);
	}
	const struct { QString key; QString name; int outcome; } games[] = {
		{ UserManager::computerKey(1), "Robot", 1 }, { UserManager::computerKey(1), "Robot", 1 },
		{ UserManager::computerKey(3), "Robot", 1 }, { UserManager::computerKey(3), "Robot", -1 },
		{ UserManager::computerKey(3), "Robot", 0 }, { UserManager::computerKey(5), "Robot", -1 },
		{ UserManager::userKey(bob), "Bob", 1 },     { UserManager::userKey(bob), "Bob", -1 },
		{ "guest", "Guest", 1 },                     { "lichess", "Lichess", -1 },
	};
	for (const auto& g : games)
		um->recordResult(me, g.outcome, g.key, g.name);
	um->recordResult(bob, 1, UserManager::userKey(alice), "Alice"); // Bob: last played today
	if (scene == "profiles" || scene == "login" || scene == "import")
		um->logout();
	if (scene == "import") {
		const QString file = AppConfig::appDataDir() + "/Bob.chessprofile";
		um->exportProfile(bob, QUrl::fromLocalFile(file));
		sceneMap["importFile"] = QUrl::fromLocalFile(file);
	}
}

// Scene "takeback" (LI-03 check, not in `all`): a Lichess game fed to the stream parser as the Board
// API sends it: four moves, then the list after an accepted takeback of two. The window is grabbed
// once the board has shown that. No network.
static void playTakebackScene(ChessConnector* connector, OnlineClient* lichess)
{
	lichess->setCurrentGameId(QStringLiteral("takeback1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"takeback1",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 e7e5 g1f3 b8c6","status":"started"}})");
	auto step = std::make_shared<int>(0);
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		if (++*step == 1)
			lichess->handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started"})");
		else if (*step == 2)
			emit connector->screenshotSceneReady();
	});
}

// Scenes "clock-online" and "clock-correspondence" (LI-02): a Lichess game with its clock (clock-online:
// the players' titles and ratings on the cards, LI-07), fed to the
// stream parser as the Board API sends it. Time stands still, so the times are the ones sent here.
static void playClockScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("clock1"));
	lichess->handleGameStreamLine(scene == "clock-online"
		? R"({"type":"gameFull","id":"clock1","clock":{"initial":600000,"increment":5000},
			"white":{"id":"testerchess","name":"TesterChess","rating":1523,"provisional":true},
			"black":{"id":"friend","name":"Friend","title":"FM","rating":2105,"provisional":false},
			"state":{"moves":"e2e4 e7e5 g1f3 b8c6","wtime":431000,"btime":8400,"winc":5000,"binc":5000,"status":"started"}})"
		: R"({"type":"gameFull","id":"clock1","daysPerTurn":3,
			"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
			"state":{"moves":"e2e4 e7e5 g1f3 b8c6","wtime":190800000,"btime":259200000,"winc":0,"binc":0,"status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess,
		[=]() { emit connector->screenshotSceneReady(); }, Qt::SingleShotConnection);
}

// Scenes "premove", "premove-played" and "premove-dropped" (LI-05): a Lichess game fed to the stream
// parser, White (us) after 1. e4 e5 2. Nf3, Black to move. premove: Bf1-c4 waits, the d2 pawn shows
// where it may go (premove-capture: the f3 knight, which may take on e5, BL-21). premove-played: Black's Nc6 comes, then Bc4 is played (not posted: offline).
// premove-dropped: e4-e5 waits, and after Nc6 the pawn can't move there: the premove is gone.
static void playPremoveScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("premove1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"premove1",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 e7e5 g1f3","status":"started"}})");
	auto step = std::make_shared<int>(0);
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		if (++*step == 1) {
			const bool dropped = scene == "premove-dropped";
			connector->figureSelected(dropped ? Chess::e4 : Chess::f1);
			connector->figureSelected(dropped ? Chess::e5 : Chess::c4);
			if (scene == "premove" || scene == "premove-capture") {
				connector->figureSelected(scene == "premove" ? Chess::d2 : Chess::f3);
				emit connector->screenshotSceneReady();
			}
			else
				lichess->handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3 b8c6","status":"started"})");
		}
		else if (*step == 2 && scene != "premove" && scene != "premove-capture")
			emit connector->screenshotSceneReady();
	});
}

// Scenes "engines-networks" and "computer-maia" (BL-54): Lc0 in the engines' list with two Maia networks, one of
// them changed since its check. Placeholder files, never run (only the default engine is looked at at start), in
// a folder of the same name each time: the dialog shows it.
static void seedScreenshotEngines(const QString& scene)
{
	if (scene != "engines-networks" && scene != "computer-maia")
		return;
	const QString folder = QDir::tempPath() + "/chesspp-scene-lc0/";
	QDir().mkpath(folder);
	const auto checked = [&folder](const QString& name, bool changed) {
		QFile file(folder + name);
		if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
			file.write("placeholder");
		file.close();
		const QFileInfo info(folder + name);
		return QJsonObject{ { "ok", true }, { "size", info.size() + (changed ? 1 : 0) },
			{ "modified", info.lastModified().toUTC().toString(Qt::ISODateWithMs) },
			{ "chess960", true }, { "multiPv", true }, { "takesNetworks", true }, { "startMs", 200 }, { "firstMoveMs", 300 } };
	};
	const auto network = [&](const QString& name, bool changed) {
		return QJsonObject{ { "name", name }, { "path", folder + name }, { "check", checked(name, changed) } };
	};
	const QJsonObject lc0{ { "id", "lc0-1" }, { "path", folder + "lc0.exe" }, { "origin", "added" }, { "name", "Lc0 v0.32.1" },
		{ "author", "The LCZero Authors." }, { "check", checked("lc0.exe", false) },
		{ "networks", QJsonArray{ network("maia-1100.pb.gz", false), network("maia-1900.pb.gz", true) } } };
	AppConfig::writeFileAtomically(EngineList::filePath(),
		QJsonDocument(QJsonObject{ { "version", 1 }, { "engines", QJsonArray{ lc0 } } }).toJson());
}

// Scenes "games" and "games-filter" (BL-19): the Games page with kept games of Tester (Bob and Alice
// are main.cpp's profiles). Fixed days, so the cards read the same on every run. Also "profile": its two
// finished robot games are rated (step 5), the Statistics card shows the rating.
static void seedScreenshotGames(GameLibrary* library, const OnlineClient* lichess, const QString& scene)
{
	if (scene == "analysis") {
		// BL-19 step 7: a game with the engine's analysis, made up so it reads the same every run: 3… Qa5?!,
		// 8. Nd5? and 10… Bxc2?? (the scene shows that one: "Best was Bb4").
		GameRecord r;
		r.kind = QStringLiteral("local");
		r.opponentName = QStringLiteral("Bob");
		r.startedAt = QDateTime(QDate(2026, 11, 15), QTime(18, 0));
		const QStringList moves = QStringLiteral("e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 "
		                                         "c1d2 c7c6 c3d5 a5d8 d5f6 d8f6 d1e2 f5c2").split(' ');
		r.setMoves(moves);
		QStringList best = moves;
		best[5] = QStringLiteral("d5d8");
		best[14] = QStringLiteral("e1g1");
		best[19] = QStringLiteral("f8b4");
		best.append(QString());
		const QList<int> evals = { 20, 30, 40, 45, 40, 50, 120, 110, 115, 100, 105, 95, 100, 90, 85,
		                           -30, -20, -25, -20, -30, 250 };
		r.analysis = GameAnalysis(14, evals, best, moves).toJson();
		library->put(r);
		return;
	}
	if (scene == "games-lichess") {
		// LI-14: three kept Lichess games (the Lichess filter): a rated Rapid win vs a GM, a casual
		// correspondence loss vs an anonymous player, a Chess960 Blitz draw vs a provisional FM.
		struct Kept {
			const char* id; bool white; const char* opponent; const char* title; int rating; bool provisional;
			QDate day; const char* moves; const char* result; bool rated; const char* speed; int limitSec, incSec, days;
			int chess960 = -1;
		};
		const Kept kept[] = {
			{ "kept0001", true, "Magnus", "GM", 2850, false, QDate(2026, 11, 20), "e2e4 e7e5 g1f3 b8c6 f1b5",
			  "1-0", true, "rapid", 600, 5, 0 },
			{ "kept0002", false, "", "", 0, false, QDate(2026, 11, 18), "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6",
			  "1-0", false, "correspondence", 0, 0, 3 },
			{ "kept0003", true, "FriendlyRival", "FM", 1712, true, QDate(2026, 11, 16), "f1g1 f8g8 e2e4 e7e5",
			  "1/2-1/2", true, "blitz", 180, 2, 0, 3 },
		};
		for (const auto& k : kept) {
			GameRecord r;
			r.id = GameRecord::onlineRecordId(lichess->server().id(), QString::fromLatin1(k.id));
			r.kind = QStringLiteral("online");
			r.playerPlaysWhite = k.white;
			r.opponentName = *k.opponent ? QString::fromLatin1(k.opponent) : QStringLiteral("Anonymous");
			r.startedAt = QDateTime(k.day, QTime(18, 0));
			r.finishedAt = r.startedAt.addSecs(20 * 60);
			if (k.chess960 >= 0)
				r.setStartPosition(Chess::StartPosition::Chess960(k.chess960));
			r.setMoves(QString::fromLatin1(k.moves).split(' '));
			r.result = QString::fromLatin1(k.result);
			r.finished = true;
			r.resultRecorded = true;
			r.clockLimitSec = k.limitSec;
			r.clockIncSec = k.incSec;
			QJsonObject opponent{ { "rating", k.rating }, { "provisional", k.provisional } };
			if (*k.opponent) {
				opponent["id"] = QString::fromLatin1(k.opponent).toLower();
				opponent["name"] = QString::fromLatin1(k.opponent);
			}
			if (*k.title)
				opponent["title"] = QString::fromLatin1(k.title);
			const OnlinePlayer me = OnlinePlayer::fromJson(QJsonObject{ { "id", "testerchess" }, { "name", "TesterChess" }, { "rating", 1688 } });
			const OnlinePlayer them = OnlinePlayer::fromJson(opponent);
			r.online = OnlineGameInfo(lichess->server().id(), lichess->server().name(),
			                          lichess->server().gameUrl(QString::fromLatin1(k.id)), QString::fromLatin1(k.id),
			                          k.rated, QString::fromLatin1(k.speed), k.days, k.white ? me : them, k.white ? them : me);
			library->put(r);
		}
		return;
	}
	if (scene == "robots-game" || scene == "games-robots") {
		// BL-52: robot vs robot: a finished one, then Ember against Stockfish at level 3, left after ten moves
		// (robots-game continues it: paused).
		const auto keep = [library](const RobotSide& white, const RobotSide& black, const QString& whiteAvatar, const QString& blackAvatar,
		                            QDate day, const char* moves, const char* result, const char* resultText) {
			GameRecord r;
			r.kind = QStringLiteral("robots");
			r.white = white;
			r.black = black;
			r.opponentName = black.name();
			r.playerAvatar = whiteAvatar;
			r.opponentAvatar = blackAvatar;
			r.startedAt = QDateTime(day, QTime(18, 0));
			r.setMoves(QString::fromLatin1(moves).split(' '));
			r.result = QString::fromLatin1(result);
			r.resultText = QString::fromLatin1(resultText);
			r.finished = !r.result.isEmpty();
			r.resultRecorded = r.finished;
			if (r.finished)
				r.finishedAt = r.startedAt.addSecs(20 * 60);
			library->put(r);
		};
		const RobotSide ember(0, GameCharacter(QStringLiteral("ember"), QStringLiteral("Ember")), {});
		const RobotSide merlin(0, GameCharacter(QStringLiteral("merlin"), QStringLiteral("Merlin")), {});
		const RobotSide level3(3, {}, {});
		keep(ember, merlin, QStringLiteral("dragon"), QStringLiteral("wizard"), QDate(2026, 11, 18),
		     "f2f3 e7e5 g2g4 d8h4", "0-1", "Merlin wins by checkmate");
		keep(ember, level3, QStringLiteral("dragon"), QStringLiteral("robot"), QDate(2026, 11, 20),
		     "e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 c1d2 c7c6 c3d5 a5d8 d5f6 d8f6 d1e2 f5c2", "", "");
		return;
	}
	if (scene != "games" && scene != "games-filter" && scene != "profile")
		return;
	struct Kept {
		const char* kind; int level; bool white; const char* opponent; QDate day; const char* moves;
		const char* result; const char* resultText; int limitSec, incSec; int chess960 = -1; // LI-01A: its position
		bool fork = false; // Play from here: the first game's first 4 plies, continued
	};
	const Kept kept[] = {
		{ "computer", 3, true, "Robot", QDate(2026, 11, 2), "e2e4 e7e5 f1c4 b8c6 d1h5 g8f6 h5f7",
		  "1-0", "Tester wins by checkmate", 0, 0 },
		{ "local", 0, true, "Bob", QDate(2026, 11, 4), "f2f3 e7e5 g2g4 d8h4",
		  "0-1", "Bob wins by checkmate", 0, 0 },
		{ "computer", 5, false, "Robot", QDate(2026, 11, 7), "e2e4 e7e5 d1h5 b8c6 f1c4 g8f6 h5f7",
		  "1-0", "Robot wins by checkmate", 300, 3 },
		{ "local", 0, true, "Alice", QDate(2026, 11, 9),
		  "e2e3 a7a5 d1h5 a8a6 h5a5 h7h5 h2h4 a6h6 a5c7 f7f6 c7d7 e8f7 d7b7 d8d3 b7b8 d3h7 b8c8 f7g6 c8e6",
		  "1/2-1/2", "Draw by stalemate", 0, 0 },
		{ "local", 0, false, "Guest", QDate(2026, 11, 12), "d2d4 d7d5 c2c4", "", "", 300, 3 },
		// Play from here (step 4): the first game again from move 3, vs level 2.
		{ "computer", 2, true, "Robot", QDate(2026, 11, 14), "e2e4 e7e5 f1c4 b8c6 g1f3", "", "", 0, 0, -1, true },
		// LI-01A: Chess960 #3 (king f1, rook g1), both sides castled
		{ "local", 0, true, "Bob", QDate(2026, 11, 16), "f1g1 f8g8 e2e4", "", "", 0, 0, 3 },
	};
	QString firstId;
	for (const auto& k : kept) {
		GameRecord r;
		r.kind = QString::fromLatin1(k.kind);
		r.level = k.level;
		r.playerPlaysWhite = k.white;
		r.opponentName = QString::fromLatin1(k.opponent);
		r.startedAt = QDateTime(k.day, QTime(18, 0));
		if (k.chess960 >= 0)
			r.setStartPosition(Chess::StartPosition::Chess960(k.chess960));
		r.setMoves(QString::fromLatin1(k.moves).split(' '));
		r.result = QString::fromLatin1(k.result);
		r.finished = !r.result.isEmpty();
		r.resultText = QString::fromLatin1(k.resultText);
		r.resultRecorded = r.finished;
		if (r.finished)
			r.finishedAt = r.startedAt.addSecs(20 * 60);
		r.clockLimitSec = k.limitSec;
		r.clockIncSec = k.incSec;
		r.whiteMs = r.blackMs = k.limitSec * 1000;
		if (k.fork) {
			r.forkOfId = firstId;
			r.forkPly = 4;
		}
		const QString id = library->put(r);
		if (firstId.isEmpty())
			firstId = id;
	}
}

// Scene "rejoin" (BL-18): an unfinished Lichess game joined with its moves (as Continue does). Ready
// with the first frame drawn after the join, the game page's first (Take-Screenshot.ps1 grabs this
// scene without a delay): it must show the game's position already, not the start position.
static void playRejoinScene(ChessConnector* connector, OnlineClient* lichess, QQuickWindow* window)
{
	lichess->setCurrentGameId(QStringLiteral("rejoin01"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"rejoin01",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6","status":"started"}})");
	if (!window) {
		emit connector->screenshotSceneReady();
		return;
	}
	QObject::connect(window, &QQuickWindow::frameSwapped, connector,
		[=]() { emit connector->screenshotSceneReady(); }, Qt::SingleShotConnection);
	window->update();
}

// Scene "reconnecting" (LI-06): a Lichess game whose connection is lost: the bar over the board. The
// stream parser can't lose a connection it hasn't got, so the scene says it did.
static void playReconnectingScene(ChessConnector* connector, OnlineClient* lichess)
{
	lichess->setCurrentGameId(QStringLiteral("reconnect1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"reconnect1",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 e7e5 g1f3","status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		emit lichess->gameConnectionChanged(false);
		emit connector->screenshotSceneReady();
	}, Qt::SingleShotConnection);
}

// Scenes "draw-offer" and "messages" (BL-13 step 3): a Lichess game whose opponent offers a draw: the
// offer over the command bar (in the InfoBar when it doesn't fit, e.g. 640 wide). "messages" then opens
// the recent messages (ScreenshotScene.qml adds earlier ones).
static void playDrawOfferScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("draw1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"draw1",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 e7e5 g1f3","status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		emit lichess->drawOfferReceived();
		// messages: a second more for the list, which opens after the offer and fades in.
		QTimer::singleShot(scene == "messages" ? 1000 : 0, connector, [=]() { emit connector->screenshotSceneReady(); });
	}, Qt::SingleShotConnection);
}

// Scenes "opponent-left", "opponent-left-claim", "opponent-left-turn" and "opponent-left-error": the Lichess
// opponent left the game. The countdown; the win can be claimed (the opponent's turn); the player's turn
// (Lichess takes the claim only on the opponent's turn: a move first); a refused claim's error, which
// takes the command bar's place for its 4 s (the claim waits for an answer: it comes back then).
static void playOpponentLeftScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("gone1"));
	const QByteArray moves = scene == "opponent-left-turn" ? "e2e4 e7e5" : "e2e4 e7e5 g1f3";
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"gone1",
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":")" + moves + R"(","status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		lichess->handleGameStreamLine(scene == "opponent-left"
			? R"({"type":"opponentGone","gone":true,"claimWinInSeconds":12})"
			: R"({"type":"opponentGone","gone":true,"claimWinInSeconds":0})");
		if (scene == "opponent-left-error")
			emit lichess->networkError(QStringLiteral("Claim victory failed: This is not the time to claim victory"));
		emit connector->screenshotSceneReady();
	}, Qt::SingleShotConnection);
}

// Scenes "chat-badge", "chat-open" and "chat-open-ended" (LI-08): a Lichess game with FM Friend, whose words reach
// the chat as the stream says them. Badge: the chat is closed, two lines unread. Open: it is open, with a line of
// ours and one of Lichess's own. Open-ended: the game is over (Friend resigned), the chat stays open with the end
// phrases and Friend's "Good game".
static void playChatScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("chat1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"chat1","speed":"rapid",
		"clock":{"initial":600000,"increment":5000},
		"white":{"id":"testerchess","name":"TesterChess","rating":1523},
		"black":{"id":"friend","name":"Friend","title":"FM","rating":2105},
		"state":{"moves":"e2e4 e7e5 g1f3 b8c6","wtime":431000,"btime":398000,"winc":5000,"binc":5000,"status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		auto say = [lichess](const char* user, const char* text) {
			lichess->handleGameStreamLine(QByteArray(R"({"type":"chatLine","room":"player","username":")") + user
			                              + R"(","text":")" + text + R"("})");
		};
		say("Friend", "Hello");
		if (scene == "chat-badge") {
			say("Friend", "Good luck, have fun!");
		} else {
			say("TesterChess", "Good luck");
			say("Friend", "Ready for a long think?");
			say("lichess", "Friend offers a draw");
		}
		if (scene == "chat-open-ended") {
			say("Friend", "Good game"); // before the end: the stream is closed after it, the chat goes on by asking
			lichess->handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3 b8c6","wtime":431000,"btime":398000,
				"winc":5000,"binc":5000,"status":"resign","winner":"white"})");
		}
		if (scene != "chat-badge")
			connector->setChatOpen(true);
		QTimer::singleShot(scene == "chat-open-ended" ? 600 : 0, connector, [=]() { emit connector->screenshotSceneReady(); });
	}, Qt::SingleShotConnection);
}

// Scene "lichess-result" (LI-14): a rated Rapid game on Lichess, the opponent (FM Friend, Black) resigned after
// 3. Bc4 Nf6: its result card has Analyse (when an engine is found), as a local game's, and the game is kept;
// LI-20: Lichess's rating change has come, "Rating 1531 +8" under the result.
// "lichess-new-opponent" (LI-16): the same game paired by Quick pairing: New opponent in New game's place.
static void playLichessResultScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("result1"));
	if (scene == "lichess-new-opponent")
		lichess->setSeekGameId(QStringLiteral("result1"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"result1","rated":true,"speed":"rapid",
		"createdAt":1795176000000,"clock":{"initial":600000,"increment":5000},
		"white":{"id":"testerchess","name":"TesterChess","rating":1523},
		"black":{"id":"friend","name":"Friend","title":"FM","rating":2105},
		"state":{"moves":"e2e4 e7e5 g1f3 b8c6 f1c4 g8f6","wtime":431000,"btime":398000,"winc":5000,"binc":5000,"status":"started"}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		lichess->handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3 b8c6 f1c4 g8f6",
			"wtime":431000,"btime":398000,"winc":5000,"binc":5000,"status":"resign","winner":"white"})");
		lichess->handleGameExport(QStringLiteral("result1"), R"({"id":"result1","rated":true,"players":{
			"white":{"user":{"name":"TesterChess"},"rating":1523,"ratingDiff":8},
			"black":{"user":{"name":"Friend","title":"FM"},"rating":2105,"ratingDiff":-8}}})");
		emit connector->screenshotSceneReady();
	}, Qt::SingleShotConnection);
}

// Scenes "first-move" and "first-move-aborted" (LI-26): a Lichess game that waits for White's (the player's) first
// move, as the Board API says it ("expiration"): 17 s left, yellow on the player's card (time stands still). Aborted:
// the time ran out and Lichess aborted the game, the result card says why.
static void playFirstMoveScene(ChessConnector* connector, OnlineClient* lichess, const QString& scene)
{
	lichess->setCurrentGameId(QStringLiteral("first1"));
	lichess->handleGameStreamLine(scene == "first-move"
		? R"({"type":"gameFull","id":"first1","clock":{"initial":300000,"increment":3000},
			"white":{"id":"testerchess","name":"TesterChess","rating":1523},"black":{"id":"friend","name":"Friend","rating":1610},
			"state":{"moves":"","wtime":300000,"btime":300000,"winc":3000,"binc":3000,"status":"started",
			"expiration":{"idleMillis":13000,"millisToMove":30000}}})"
		: R"({"type":"gameFull","id":"first1","clock":{"initial":300000,"increment":3000},
			"white":{"id":"testerchess","name":"TesterChess","rating":1523},"black":{"id":"friend","name":"Friend","rating":1610},
			"state":{"moves":"","wtime":300000,"btime":300000,"winc":3000,"binc":3000,"status":"started",
			"expiration":{"idleMillis":30000,"millisToMove":30000}}})");
	QObject::connect(connector, &ChessConnector::boardIdle, lichess, [=]() {
		if (scene == "first-move-aborted")
			lichess->handleGameStreamLine(R"({"type":"gameState","moves":"","wtime":300000,"btime":300000,
				"winc":3000,"binc":3000,"status":"aborted"})");
		emit connector->screenshotSceneReady();
	}, Qt::SingleShotConnection);
}

// Scenes "challenge", "challenge-unplayable" and "challenge-ingame" (BL-10): challenges to Tester
// (TesterChess on Lichess), fed to the event stream's parser (no network).
static void seedChallenges(OnlineClient* lichess, const QString& scene)
{
	const bool online = scene.startsWith("online-challenges");
	if (scene == "challenge-unplayable" || online) {
		lichess->handleEventStreamLine(R"({"type":"challenge","compat":{"bot":false,"board":false},"challenge":{
			"id":"chal0003","url":"https://lichess.org/chal0003","status":"created","direction":"in",
			"challenger":{"id":"speedy","name":"Speedy","rating":2105,"title":"FM"},"destUser":{"id":"testerchess","name":"TesterChess"},
			"variant":{"key":"standard"},"rated":true,"speed":"bullet",
			"timeControl":{"type":"clock","limit":60,"increment":0,"show":"1+0"},"color":"random"}})");
		if (scene == "challenge-unplayable")
			return;
	}
	lichess->handleEventStreamLine(R"({"type":"challenge","compat":{"bot":false,"board":true},"challenge":{
		"id":"chal0001","url":"https://lichess.org/chal0001","status":"created","direction":"in",
		"challenger":{"id":"friendlyrival","name":"FriendlyRival","rating":1712,"provisional":false},"destUser":{"id":"testerchess","name":"TesterChess"},
		"variant":{"key":"standard"},"rated":false,"speed":"rapid",
		"timeControl":{"type":"clock","limit":600,"increment":5,"show":"10+5"},"color":"white"}})");
	if (scene == "challenge" || scene == "challenge-accepting" || online)
		lichess->handleEventStreamLine(R"({"type":"challenge","compat":{"bot":false,"board":true},"challenge":{
			"id":"chal0002","url":"https://lichess.org/chal0002","status":"created","direction":"in",
			"challenger":{"id":"slowplayer","name":"SlowPlayer","rating":1540,"provisional":true},"destUser":{"id":"testerchess","name":"TesterChess"},
			"variant":{"key":"chess960"},"rated":true,"speed":"correspondence",
			"timeControl":{"type":"correspondence","daysPerTurn":3},"color":"random"}})");
}

// Scene "challenge-ingame": a real-time Lichess game on the board, then a challenge: Decline only.
// The online-recent scene (LI-15): finished games as Lichess exports them, one per line.
static QList<QJsonObject> recentGamesOfScene()
{
	QList<QJsonObject> games;
	for (const QByteArray& line : QByteArray(R"({"id":"q7ZvBEUa","rated":true,"variant":"standard","speed":"rapid","createdAt":1796156195394,"lastMoveAt":1796156580174,"status":"mate","winner":"white","players":{"white":{"user":{"name":"TesterChess","id":"testerchess"},"rating":1688},"black":{"user":{"name":"Friend","id":"friend","title":"FM"},"rating":1702}},"clock":{"initial":600,"increment":5},"moves":"e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7#","lastFen":"r1bqkb1r/pppp1Qpp/2n2n2/4p3/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 0 4"}
{"id":"OHp33WmD","rated":false,"variant":"standard","speed":"correspondence","daysPerTurn":3,"createdAt":1795156195394,"lastMoveAt":1795956580174,"status":"draw","players":{"white":{"user":{"name":"SlowPlayer","id":"slowplayer"},"rating":1540,"provisional":true},"black":{"user":{"name":"TesterChess","id":"testerchess"},"rating":1500}},"moves":"d4 d5 c4 e6 Nc3 Nf6","lastFen":"rnbqkb1r/ppp2ppp/4pn2/3p4/2PP4/2N5/PP2PPPP/R1BQKBNR w KQkq - 2 4"}
{"id":"aEPqtBMc","rated":true,"variant":"chess960","speed":"classical","createdAt":1794156195394,"lastMoveAt":1794156580174,"status":"outoftime","winner":"black","initialFen":"bnrkrqnb/pppppppp/8/8/8/8/PPPPPPPP/BNRKRQNB w KQkq - 0 1","players":{"white":{"user":{"name":"TesterChess","id":"testerchess"},"rating":1534},"black":{"user":{"name":"Speedy","id":"speedy"},"rating":1890}},"clock":{"initial":1800,"increment":0},"moves":"e4 e5 d4","lastFen":"bnrkrqnb/pppp1ppp/8/4p3/3PP3/8/PPP2PPP/BNRKRQNB b KQkq d3 0 2"}
{"id":"TiGeHdSm","rated":true,"variant":"crazyhouse","speed":"blitz","createdAt":1793156195394,"lastMoveAt":1793156580174,"status":"resign","winner":"white","players":{"white":{"user":{"name":"TesterChess","id":"testerchess"},"rating":1500},"black":{"user":{"name":"Housey","id":"housey"},"rating":1610}},"clock":{"initial":180,"increment":2},"moves":"e4 d5 exd5 Qxd5","lastFen":"rnb1kbnr/ppp1pppp/8/3q4/8/8/PPPP1PPP/RNBQKBNR[Pp] w KQkq - 0 3"})").split('\n'))
		games.append(QJsonDocument::fromJson(line).object());
	return games;
}

static void playChallengeInGameScene(ChessConnector* connector, OnlineClient* lichess)
{
	lichess->setCurrentGameId(QStringLiteral("ingame01"));
	lichess->handleGameStreamLine(R"({"type":"gameFull","id":"ingame01","clock":{"initial":600000,"increment":5000},
		"white":{"id":"testerchess","name":"TesterChess"},"black":{"id":"friend","name":"Friend"},
		"state":{"moves":"e2e4 e7e5 g1f3","wtime":590000,"btime":596000,"winc":5000,"binc":5000,"status":"started"}})");
	seedChallenges(lichess, QStringLiteral("challenge-ingame"));
	QObject::connect(connector, &ChessConnector::boardIdle, lichess,
		[=]() { emit connector->screenshotSceneReady(); }, Qt::SingleShotConnection);
}

// Scenes "continue-starting", "continue-list-starting" and "challenge-accepting" (BL-16): what a button
// shows while Lichess hasn't answered yet. Lichess is a local server that takes the request and never
// answers, so the rejoin or the Accept stays under way (no network).
static void useSilentLichess(OnlineClient* lichess)
{
	auto* server = new QTcpServer(lichess);
	QObject::connect(server, &QTcpServer::newConnection, server, [server]() {
		while (QTcpSocket* socket = server->nextPendingConnection())
			socket->setParent(server); // kept open, never answered
	});
	if (server->listen(QHostAddress::LocalHost))
		lichess->setBaseUrl(QStringLiteral("http://127.0.0.1:%1").arg(server->serverPort()));
}

// Scenes "engines-download…" (BL-53): no engine here, and GitHub is this server: Stockfish 19 and Lc0 0.32.1 are out, and
// Stockfish's file stops after 34 of 81 MB. Before the services are made (CHESS_ENGINE_PATH) and asked.
static void useFakeGitHub(QObject* parent)
{
	qputenv("CHESS_ENGINE_PATH", "C:\\Chess++\\engines\\stockfish.exe"); // not there
	auto* server = new QTcpServer(parent);
	if (!server->listen(QHostAddress::LocalHost))
		return;
	const QString url = QStringLiteral("http://127.0.0.1:%1").arg(server->serverPort());
	const QString file = QStringLiteral("/official-stockfish/Stockfish/releases/download/sf_19/stockfish-windows-x86-64-universal.zip");
	QObject::connect(server, &QTcpServer::newConnection, server, [server, url, file]() {
		while (QTcpSocket* socket = server->nextPendingConnection()) {
			QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, url, file]() {
				const QByteArray request = socket->readAll();
				if (request.startsWith("GET " + file.toLatin1())) {
					socket->write("HTTP/1.1 200 OK\r\nContent-Length: 81000000\r\n\r\n" + QByteArray(34000000, '\0'));
					return;
				}
				const bool lc0 = request.contains("LeelaChessZero");
				const QString asset = lc0 ? QStringLiteral("/LeelaChessZero/lc0/releases/download/v0.32.1/lc0-v0.32.1-windows-cpu-dnnl.zip") : file;
				const QByteArray release = QJsonDocument(QJsonObject{ { "tag_name", lc0 ? "v0.32.1" : "sf_19" }, { "assets", QJsonArray{ QJsonObject{
					{ "name", asset.section('/', -1) }, { "browser_download_url", url + asset }, { "size", lc0 ? 24000000 : 81000000 },
					{ "digest", "sha256:" + QString(64, 'a') } } } } }).toJson();
				socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(release.size()) + "\r\n\r\n" + release);
				socket->disconnectFromHost();
			});
		}
	});
	EngineCatalog::setSitesForTest(url, url);
	FileDownload::allowLocalHttpForTest(true);
}

int main(int argc, char* argv[])
{
	// Windows 11 look; follows the system light/dark theme and accent colour (Theme.qml can force one).
	QQuickStyle::setStyle(QStringLiteral("FluentWinUI3"));

	QCoreApplication::setOrganizationName("ChessPlusPlus_Inc");
	QCoreApplication::setOrganizationDomain("chessplusplus.app");
	QCoreApplication::setApplicationName("ChessPlusPlus");

	// -platform offscreen has no fonts of its own: point it at the Windows ones.
	if (!qEnvironmentVariableIsSet("QT_QPA_FONTDIR"))
		qputenv("QT_QPA_FONTDIR", qgetenv("WINDIR") + "\\Fonts");

	// --screenshot (parsed properly below, after QApplication): 1 screenshot pixel = 1 QML pixel,
	// whatever the monitor's scaling. It has to be set before QApplication exists.
	for (int i = 1; i < argc; ++i) {
		if (qstrcmp(argv[i], "--screenshot") == 0 && !qEnvironmentVariableIsSet("QT_ENABLE_HIGHDPI_SCALING"))
			qputenv("QT_ENABLE_HIGHDPI_SCALING", "0");
	}

	QApplication app(argc, argv);
	AppConfig::useOwnQmlCache(); // BL-39: never the compiled QML of another build (before the QML engine)
	app.setWindowIcon(QIcon(":/app/pics/app-icon.png")); // made by scripts/make_icons.py, like chess.ico
	if (QGuiApplication::platformName() == "offscreen")
		QGuiApplication::setFont(QFont("Segoe UI", 9)); // the Windows default; offscreen picks any font

	// Screenshot mode, for checking views without clicking through the app:
	//   ChessGui.exe --screenshot menu.png --scene board --moves "e2e4 e7e5"
	// It runs on a fresh temporary profile unless --data-dir is given. The window is real but
	// transparent and ignores input (ChessGame.qml). Not -platform offscreen: it can't force the
	// light/dark colour scheme, so the Fluent controls would get the wrong palette.
	// "login", "menu" and "board" are the older names of "profiles", "home" and "game".
	static const QStringList screenshotScenes = {
		"welcome", "welcome-servers", "create-user", "profiles", "home", "continue", "continue-online", "continue-list", "continue-list-online",
		"continue-list-robot", "continue-list-starting", "continue-starting", "challenge-accepting", "starting", "game", "leave-online", "drag-off", "settings", "about", "shortcuts", "restore", "engines", "engines-failed", "engines-find", "engines-networks", "engines-download", "engines-download-ask", "engines-downloading", "levels", "broadcast",
		"profile", "profile-local", "profile-expired", "import", "online", "online-game-menu", "online-recent", "online-empty", "online-disconnected",
		"computer", "players", "review", "result", "ended", "moves", "select", "drag", "robot", "login", "menu", "board", "slides",
		"takeback", "clock", "clock-low", "clock-flag", "clock-flag-draw", "clock-promotion", "clock-continue", "stalemate", "players-many", "clock-online", "clock-correspondence", "online-blitz", "online-challenge", "online-960", "online-days",
		"premove", "premove-capture", "premove-played", "premove-dropped", "premove-robot", "reconnecting", "rejoin",
		"challenge", "challenge-unplayable", "challenge-ingame", "online-challenges", "online-challenges-decline", "captures", "check",
		"draw-offer", "messages", "home-message", "opponent-left", "opponent-left-claim", "opponent-left-turn",
		"opponent-left-error", "lichess-result", "lichess-new-opponent", "first-move", "first-move-aborted", "chat-badge", "chat-open", "chat-open-ended", "timing", "more-menu", "play", "games", "games-empty", "games-filter", "games-lichess", "play-from-here", "play-from-here-menu", "replay", "analysis",
		"chess960", "chess960-select", "chess960-castled", "computer-960", "computer-characters", "computer-maia", "character", "capture", "capture-ep",
		"home-robots", "robots-setup", "robots-game", "games-robots",
		"quick-pairing", "quick-pairing-waiting", "quick-pairing-nearby", "quick-pairing-indicator", "seek-dialog", "seek-dialog-blitz", "seek-dialog-days",
		"pieces", "game-chessnut", "game-obsidian"
	};
	QCommandLineParser parser;
	const QCommandLineOption helpOption = parser.addHelpOption();
	const QCommandLineOption dataDirOption("data-dir",
		"Keep users, settings, saves and logs in <dir> instead of the user's profile.", "dir");
	const QCommandLineOption screenshotOption("screenshot",
		"Open --scene, save a screenshot of the window to <file.png> and exit "
		"(exit code 0 = saved). Log: <file.png>.log", "file.png");
	const QCommandLineOption sceneOption("scene",
		"Screenshot scene: " + screenshotScenes.join(", ") + " (default: home).", "name", "home");
	const QCommandLineOption movesOption("moves",
		"game scene: moves to play first, e.g. \"e2e4 e7e5\".", "moves");
	const QCommandLineOption blackOption("black", "game scene: play Black (board turned around).");
	const QCommandLineOption darkOption("dark", "Screenshot in dark mode.");
	const QCommandLineOption lookOption("look", "Screenshot in this look: classic (default), icy or christmas.", "name");
	const QCommandLineOption highContrastOption("high-contrast",
		"Screenshot with the app's high-contrast colours (the Fluent controls only follow Windows' own setting).");
	const QCommandLineOption sizeOption("size", "Screenshot window size (default 768x1054).", "WxH");
	const QCommandLineOption delayOption("delay",
		"Milliseconds to wait before the screenshot (default 1000).", "ms", "1000");
	parser.addOptions({ dataDirOption, screenshotOption, sceneOption, movesOption,
		blackOption, darkOption, lookOption, highContrastOption, sizeOption, delayOption });
	// parse(), not process(): its errors would open a message box and block a scripted run.
	if (!parser.parse(app.arguments())) {
		OutputDebugStringW(reinterpret_cast<const WCHAR*>((parser.errorText() + u'\n').utf16()));
		return 1;
	}
	if (parser.isSet(helpOption))
		parser.showHelp();

	const bool screenshotMode = parser.isSet(screenshotOption);
	const QString screenshotPath = QFileInfo(parser.value(screenshotOption)).absoluteFilePath();
	const QString scene = parser.value(sceneOption);
	if (screenshotMode && !screenshotScenes.contains(scene))
		return 4;

	std::unique_ptr<QTemporaryDir> tempDataDir;
	QString dataDir = parser.value(dataDirOption);
	if (dataDir.isEmpty() && screenshotMode) {
		tempDataDir = std::make_unique<QTemporaryDir>();
		dataDir = tempDataDir->path();
	}
	if (!dataDir.isEmpty()) {
		dataDir = QFileInfo(dataDir).absoluteFilePath();
		AppConfig::setAppDataDir(dataDir);
		// QML Settings (window geometry, dark mode, sound) go to an ini file there instead of the registry.
		QSettings::setDefaultFormat(QSettings::IniFormat);
		QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dataDir);
	}

	const QString logPath = screenshotMode ? screenshotPath + ".log"
		: AppInfo::logFolderPath() + "/ChessPlusPlus_AppDebug.log";
	QDir().mkpath(QFileInfo(logPath).absolutePath());
	AppLog::open(logPath, screenshotMode);
	qInstallMessageHandler(customLogMessageHandler);

	// The QML singletons must outlive the engine: children of the app, not of the engine.
	// Offline in the scenes: their Lichess token is a placeholder. LI-18: the online servers are the plugins
	// in the folder "online" beside the executable.
	const bool downloadScene = screenshotMode && scene.startsWith("engines-download");
	if (downloadScene)
		useFakeGitHub(&app);
	AppServices services(&app, screenshotMode, AppServices::defaultPluginDir());
	if (downloadScene)
		services.engineDownloads()->setOffline(false);
	auto* connector = services.connector();
	auto* userManager = services.userManager();
	auto* lichessClient = services.onlineHub()->client(QStringLiteral("lichess")); // the scenes play on Lichess (a fake one)
	if (screenshotMode && !lichessClient) {
		qCritical() << "Screenshot: no Lichess plugin in" << AppServices::defaultPluginDir() << "(LichessOnline.dll)";
		return 5;
	}

	QQmlApplicationEngine engine;

	if (screenshotMode && (scene == "continue-starting" || scene == "continue-list-starting" || scene == "challenge-accepting"))
		useSilentLichess(lichessClient);

	if (screenshotMode) {
		// The robot's path in the scene's log (ENGINE_TRACE): a scene that waits for its answer in vain
		// says where it stopped (BL-28). QT_LOGGING_RULES still has the last word.
		QLoggingCategory::setFilterRules(QStringLiteral("chess.engine.debug=true"));
		QVariantMap sceneMap{
			{ "scene", scene },
			{ "moves", parser.value(movesOption) },
			{ "black", parser.isSet(blackOption) },
			{ "dark",  parser.isSet(darkOption) },
			{ "look", parser.value(lookOption) },
			{ "highContrast", parser.isSet(highContrastOption) },
		};
		const QStringList size = parser.value(sizeOption).split('x');
		if (size.size() == 2 && size[0].toInt() > 0 && size[1].toInt() > 0) {
			sceneMap["width"]  = size[0].toInt();
			sceneMap["height"] = size[1].toInt();
		}
		seedScreenshotProfiles(userManager, lichessClient, sceneMap);
		seedScreenshotEngines(scene);
		connector->setScreenshotScene(sceneMap);

		const int delay = qMax(0, parser.value(delayOption).toInt());
		QObject::connect(connector, &ChessConnector::screenshotSceneReady, &app, [&engine, screenshotPath, delay]() {
			QTimer::singleShot(delay, &engine, [&engine, screenshotPath]() {
				const auto roots = engine.rootObjects();
				auto* window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.first());
				const bool ok = window && window->grabWindow().save(screenshotPath);
				qInfo() << "Screenshot" << screenshotPath << (ok ? "saved" : "FAILED");
				QCoreApplication::exit(ok ? 0 : 1);
			});
		});
		// The scene never became ready (e.g. a QML error): don't hang a scripted run.
		QTimer::singleShot(delay + 30000, &app, [connector]() {
			qWarning() << "Screenshot: timed out waiting for the scene";
			qWarning().noquote() << "Screenshot:" << connector->robotState();
			emit connector->screenshotSceneTimedOut(); // the scene logs what it waited for
			QCoreApplication::exit(2);
		});
	}

	services.start(); // after the scene's profiles: the active one's Lichess token
	if (screenshotMode)
		seedScreenshotGames(services.gameLibrary(), lichessClient, scene); // Tester's, the active profile's
	// The online scene's games (no network in screenshot mode): after the token, which resets the list.
	if (screenshotMode && connector->screenshotScene().contains("ongoingGames"))
		lichessClient->setOngoingGames(connector->screenshotScene().value("ongoingGames").toList());
	if (screenshotMode && scene == "online-recent") // LI-15: a win, a draw, a lost Chess960 game, one that opens on the site
		lichessClient->setRecentGames(recentGamesOfScene(), true);
	if (screenshotMode && (scene == "challenge" || scene == "challenge-accepting" || scene == "challenge-unplayable" || scene.startsWith("online-challenges"))) // after the token too
		seedChallenges(lichessClient, scene);

	services.registerQmlTypes();
	if (screenshotMode) // the scenes' mouse input (ScreenshotScene.qml)
		qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "SceneInput", new SceneInput(&app));

	engine.load(QUrl(QStringLiteral("qrc:/qml/ChessGame.qml")));
	if (screenshotMode && engine.rootObjects().isEmpty())
		return 3;
	if (screenshotMode && scene == "takeback") // once the scene has logged in (Home is up)
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playTakebackScene(connector, lichessClient); }, Qt::QueuedConnection);
	if (screenshotMode && (scene == "clock-online" || scene == "clock-correspondence"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playClockScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene.startsWith("premove") && scene != "premove-robot")
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playPremoveScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene == "challenge-ingame")
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playChallengeInGameScene(connector, lichessClient); }, Qt::QueuedConnection);
	if (screenshotMode && (scene == "draw-offer" || scene == "messages"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playDrawOfferScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene.startsWith("opponent-left"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playOpponentLeftScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && (scene == "lichess-result" || scene == "lichess-new-opponent"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playLichessResultScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene.startsWith("chat-"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playChatScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene.startsWith("first-move"))
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playFirstMoveScene(connector, lichessClient, scene); }, Qt::QueuedConnection);
	if (screenshotMode && scene == "reconnecting")
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=]() { playReconnectingScene(connector, lichessClient); }, Qt::QueuedConnection);
	if (screenshotMode && scene == "rejoin")
		QObject::connect(connector, &ChessConnector::screenshotSceneSetUp, connector,
			[=, &engine]() {
				const auto roots = engine.rootObjects();
				playRejoinScene(connector, lichessClient, roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.first()));
			}, Qt::QueuedConnection);
	if (!engine.rootObjects().isEmpty())
		FrameTrace::watch(qobject_cast<QQuickWindow*>(engine.rootObjects().first()));

	// A scene that hangs says where (BL-28): well under the scene's 30 s.
	std::optional<GuiWatchdog> watchdog;
	if (screenshotMode)
		watchdog.emplace(std::chrono::seconds(3));

	return app.exec();
}
