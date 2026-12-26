#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <CppUnitTest.h>
#include "AppConfig.h"
#include "FakeLichess.h"
#include "LichessClient.h"
#include "OnlineClient.h"
#include "RookrelayAuth.h"
#include "RookrelayServer.h"
#include "UserManager.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using LichessTests::FakeLichess;
using LichessTests::waitUntil;

// LI-18 step 5b: rookrelay as a server (RookrelayServer: its address, links, traits, clocks) and its sign-in
// (RookrelayAuth: /x/health first, then a guest or a token), against FakeLichess on 127.0.0.1; a profile
// linked as a guest at the server's address (UserManager); a move while it restarts (LI-38).
namespace ChessQtTests
{
	// FakeLichess as a rookrelay server: up, a guest's token, an account; health false when `down`.
	static void serveRookrelay(FakeLichess& fake, bool down = false)
	{
		fake.onRequest = [down](QTcpSocket* socket, const QString& method, const QString& path) {
			if (path == "/x/health")
				FakeLichess::json(socket, down ? R"({"ok":false})" : R"({"ok":true,"version":"t","database":"ok"})");
			else if (method == "POST" && path == "/x/guest")
				FakeLichess::json(socket, R"({"token":"guest-token","user":{"id":"g1","username":"Player","kind":"guest"}})");
			else if (path == "/api/account")
				FakeLichess::json(socket, R"({"id":"carol","username":"Carol"})");
			else
				FakeLichess::answer(socket, 404, "Not Found");
		};
	}

	TEST_CLASS(RookrelayTest)
	{
		std::unique_ptr<QTemporaryDir> _dir;

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			_dir = std::make_unique<QTemporaryDir>();
			AppConfig::setAppDataDir(_dir->path());
		}
		TEST_METHOD_CLEANUP(TearDown)
		{
			AppConfig::setAppDataDir({});
			_dir.reset();
		}

		// What the player types becomes an address, or nothing.
		TEST_METHOD(NormalAddress)
		{
			Assert::AreEqual(QString("http://192.168.1.20:3000"), OnlineServer::normalAddress(" 192.168.1.20:3000 "));
			Assert::AreEqual(QString("https://chess.example"), OnlineServer::normalAddress("HTTPS://chess.example/"));
			Assert::AreEqual(QString("http://localhost:4321"), OnlineServer::normalAddress("http://localhost:4321"));
			for (const char* bad : { "", "ftp://host", "http://host/path", "http://host?x=1", "http://user@host", "http://" })
				Assert::IsTrue(OnlineServer::normalAddress(bad).isEmpty(), QString(bad).toStdWString().c_str());
		}

		// Its address is the one it was made for (else its default); links of any host, as its own pages give them.
		TEST_METHOD(Server_AddressAndLinks)
		{
			const RookrelayServer local;
			Assert::AreEqual(QString("http://127.0.0.1:3000"), local.apiUrl());
			const RookrelayServer server("10.0.0.5:3000");
			Assert::AreEqual(QString("http://10.0.0.5:3000"), server.apiUrl());
			Assert::AreEqual(QString("10.0.0.5:3000"), server.webHost());
			Assert::AreEqual(QString("http://10.0.0.5:3000/Ab3dE6gH"), server.gameUrl("Ab3dE6gH"));
			Assert::AreEqual(QString("http://10.0.0.5:3000/Ab3dE6gH/black"), server.gameUrl("Ab3dE6gH", "black"));

			// LI-32: an account's page, its name escaped (here Cyrillic Zhe, and a space).
			Assert::AreEqual(QString("http://10.0.0.5:3000/@/AnnPlays"), server.profileUrl("AnnPlays"));
			Assert::AreEqual(QString("http://10.0.0.5:3000/@/%D0%96%20x"), server.profileUrl(QStringLiteral(u"\u0416 x")));

			Assert::AreEqual(QString("Ab3dE6gH"), server.gameIdFromUrl("http://localhost:4321/Ab3dE6gH/black"));
			Assert::AreEqual(QString("black"), server.colorFromUrl("http://localhost:4321/Ab3dE6gH/black"));
			Assert::AreEqual(QString("Ab3dE6gH"), server.gameIdFromUrl(" http://10.0.0.5:3000/Ab3dE6gH "));
			Assert::IsTrue(server.colorFromUrl("http://10.0.0.5:3000/Ab3dE6gH").isEmpty());
			Assert::AreEqual(QString("Ab3dE6gH"), server.gameIdFromUrl("Ab3dE6gH"));
			Assert::IsTrue(server.gameIdFromUrl("http://host/game/Ab3dE6gH").isEmpty(), L"not its shape");
			Assert::IsTrue(server.gameIdFromUrl("Ab3dE6").isEmpty());
		}

		// LI-34: a name in any alphabet; nothing that would leave its place in a path, nor another call's word.
		TEST_METHOD(Username_AnyAlphabet)
		{
			const OnlineClient client(std::make_shared<RookrelayServer>());
			for (const QString& name : { QStringLiteral(u"\u041E\u043B\u044C\u0433\u0430"),      // Olga in Cyrillic
			                             QStringLiteral(u"\u0418\u0306\u043E\u0434"),            // a combining breve
			                             QStringLiteral(u"\u039D\u03AF\u03BA\u03BF\u03C2_7"),    // Nikos in Greek
			                             QString("Ada-bot"), QString(30, QChar(0x0436)) })
				Assert::IsTrue(client.isUsername(name), name.toStdWString().c_str());
			for (const QString& name : { QString(), QString(QChar(0x0436)), QString(31, QChar(0x0436)), QString("open"),
			                             QString("ai"), QStringLiteral(u"\u0436 \u0436"), QStringLiteral(u"\u0436/\u0436"),
			                             QStringLiteral(u"\u0436?\u0436"), QStringLiteral(u"\u0436#\u0436"),
			                             QStringLiteral(u"\u0436%\u0436"), QString(".."), QStringLiteral(u"\u0436\u0436\n") })
				Assert::IsFalse(client.isUsername(name), name.toStdWString().c_str());
		}

		// LI-34: the name goes into the challenge's path escaped.
		TEST_METHOD(Challenge_NameEscaped)
		{
			FakeLichess fake;
			serveRookrelay(fake);
			OnlineClient client(std::make_shared<RookrelayServer>(fake.url()));
			client.challengePlayer(QStringLiteral(u"\u041E\u043B\u044C\u0433\u0430"), 600, 0, 0, "white");
			waitUntil([&]() { return !fake.requests.isEmpty(); });
			Assert::AreEqual(QString("POST /api/challenge/%D0%9E%D0%BB%D1%8C%D0%B3%D0%B0"), fake.requests.join(','));
		}

		// What it allows: guests and tokens at the player's address, every clock of its list (Bullet too),
		// standard chess only, no correspondence, game pages without analysis, no rematch offers.
		TEST_METHOD(Server_Traits)
		{
			const RookrelayServer server("http://10.0.0.5:3000");
			const OnlineTraits t = server.traits();
			Assert::IsFalse(t.browserSignIn());
			Assert::IsTrue(t.guestSignIn());
			Assert::IsTrue(t.tokenSignIn());
			Assert::AreEqual(QString("http://10.0.0.5:3000/me"), t.tokenPageUrl());
			Assert::IsTrue(t.serverAddress());
			Assert::IsTrue(t.fastSpeeds());
			Assert::AreEqual(12, (int)t.clocks().size());
			Assert::IsTrue(t.clocks().contains("1+0") && t.clocks().contains("10+5") && t.clocks().contains("30+20"));
			Assert::IsFalse(t.chess960());
			Assert::IsFalse(t.correspondence());
			Assert::IsFalse(t.guestsRated());
			Assert::IsTrue(t.gamePage());
			Assert::IsFalse(t.analysisPage());
			Assert::IsFalse(t.rematchOffers());
			Assert::IsTrue(t.retryAfter()); // LI-38
			Assert::IsTrue(t.bots()); // LI-39
			Assert::IsTrue(t.seekWishes()); // LI-40
			Assert::IsTrue(t.tv() && t.siteTheme()); // LI-41
			Assert::IsTrue(t.chat()); // LI-30: the players' chat
			Assert::AreEqual(QString(), server.chatSystemUser(), L"no lines of its own");

			Assert::IsTrue(server.canPlay("bullet", "lobby", "standard"));
			Assert::IsTrue(server.canPlay("blitz", "pool", "standard"));
			// LI-23: a game without a clock is "correspondence" there (no days per move): played as any other.
			Assert::IsTrue(server.canPlay("correspondence", "friend", "standard"));
			Assert::IsFalse(server.canPlay("rapid", "friend", "chess960"));
		}

		// LI-39: the bots: free ones as the server orders them, kept when a later load fails; a rated game only once the
		// server has said so. Lichess has no such list: nothing is asked.
		TEST_METHOD(Bots_LoadedAndRated)
		{
			FakeLichess fake;
			bool down = false;
			fake.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (down)
					FakeLichess::json(socket, R"({"error":"The server is stopping."})", 503);
				else if (path == "/x/bots")
					FakeLichess::json(socket, R"({"bots":[{"name":"Dmitri-bot","title":"BOT","botLevel":1,"botEngine":"stockfish","playing":false},
						{"name":"Ada-bot","title":"BOT","botLevel":2,"botEngine":"stockfish","playing":true}]})");
				else
					FakeLichess::json(socket, path.endsWith("/Ada-bot") ? R"({"username":"Ada-bot","botRated":true})"
					                                                   : R"({"username":"Dmitri-bot","botRated":false})");
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			client.setBaseUrl(fake.url());
			const auto row = [&client](int i, const char* key) { return client.bots().value(i).toMap().value(key); };

			client.loadBots();
			Assert::IsTrue(client.botsLoading());
			waitUntil([&] { return !client.botsLoading(); });
			Assert::AreEqual(2, (int)client.bots().size());
			Assert::AreEqual(QString("Dmitri-bot"), row(0, "name").toString());
			Assert::AreEqual(2, row(1, "level").toInt());
			Assert::IsTrue(row(1, "playing").toBool());
			Assert::IsFalse(row(1, "rated").toBool(), L"not asked yet");

			client.askBotRated("Dmitri-bot");
			client.askBotRated("Ada-bot");
			waitUntil([&] { return row(1, "rated").toBool(); });
			Assert::IsTrue(row(1, "rated").toBool());
			Assert::IsFalse(row(0, "rated").toBool());

			client.loadBots();
			waitUntil([&] { return !client.botsLoading(); });
			Assert::IsTrue(row(1, "rated").toBool(), L"kept by a refresh");
			down = true;
			client.loadBots();
			waitUntil([&] { return !client.botsLoading(); });
			Assert::AreEqual(QString("The server is stopping."), client.botsError());
			Assert::AreEqual(2, (int)client.bots().size(), L"the last list stays");

			fake.requests.clear();
			LichessClient lichess;
			lichess.setBaseUrl(fake.url());
			lichess.loadBots();
			lichess.askBotRated("Ada-bot");
			waitUntil([] { return false; }, 200);
			Assert::AreEqual(0, (int)fake.requests.size());
		}

		// LI-41: who is online, the game to watch, the site's look (only with a token, gone with it); a failed load leaves
		// no old numbers, but the look stays. Lichess has none of them: nothing is asked.
		TEST_METHOD(OnlineNow_Tv_SiteTheme)
		{
			FakeLichess fake;
			bool down = false;
			QByteArray featured = R"({"id":"fF2uMwF4"})";
			fake.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (down)
					FakeLichess::json(socket, R"({"error":"The server is stopping."})", 503);
				else if (path == "/x/online")
					FakeLichess::json(socket, R"({"online":{"people":12,"bots":7},"games":3})");
				else if (path == "/x/tv")
					FakeLichess::json(socket, R"({"games":3,"featured":)" + featured + "}");
				else
					FakeLichess::json(socket, R"({"theme":"icy"})");
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			client.setBaseUrl(fake.url());
			QStringList found, failed;
			QObject::connect(&client, &OnlineClient::tvGameFound, [&](const QString& url) { found.append(url); });
			QObject::connect(&client, &OnlineClient::tvFailed, [&](const QString& message) { failed.append(message); });

			client.loadOnlineNow();
			waitUntil([&] { return !client.onlineNow().isEmpty(); });
			Assert::AreEqual(12, client.onlineNow().value("people").toInt());
			Assert::AreEqual(7, client.onlineNow().value("bots").toInt());
			Assert::AreEqual(3, client.onlineNow().value("games").toInt());

			client.askTvGame();
			Assert::IsTrue(client.tvLoading());
			waitUntil([&] { return !client.tvLoading(); });
			Assert::AreEqual(1, (int)found.size());
			Assert::AreEqual(client.server().gameUrl("fF2uMwF4") + "?tv", found.first());
			for (const char* none : { "null", R"({"id":"../evil"})" }) {
				featured = none;
				failed.clear();
				client.askTvGame();
				waitUntil([&] { return !client.tvLoading(); });
				Assert::AreEqual(1, (int)failed.size());
			}
			Assert::AreEqual(1, (int)found.size());

			client.loadSiteTheme();
			waitUntil([] { return false; }, 200);
			Assert::AreEqual(QString(), client.siteTheme(), L"not without a token");
			client.setToken("token");
			client.loadSiteTheme();
			waitUntil([&] { return !client.siteTheme().isEmpty(); });
			Assert::AreEqual(QString("icy"), client.siteTheme());
			client.setToken({});
			Assert::AreEqual(QString(), client.siteTheme(), L"signed out");
			client.setToken("token");
			client.loadSiteTheme();
			waitUntil([&] { return !client.siteTheme().isEmpty(); });

			down = true;
			client.loadOnlineNow();
			client.loadSiteTheme();
			waitUntil([&] { return client.onlineNow().isEmpty(); });
			waitUntil([] { return false; }, 200);
			Assert::IsTrue(client.onlineNow().isEmpty(), L"no old numbers");
			Assert::AreEqual(QString("icy"), client.siteTheme(), L"no answer: the look stays");
			failed.clear();
			client.askTvGame();
			waitUntil([&] { return !client.tvLoading(); });
			Assert::AreEqual(QString("The server is stopping."), failed.value(0));

			fake.requests.clear();
			LichessClient lichess;
			lichess.setBaseUrl(fake.url());
			lichess.setToken("token");
			lichess.loadOnlineNow();
			lichess.askTvGame();
			lichess.loadSiteTheme();
			waitUntil([] { return false; }, 200);
			Assert::AreEqual(0, (int)fake.requests.size());
		}

		// LI-30: gameFull's players as Viger Chess sends them: "profile": true for an account (a bot too), none for a
		// guest; kept through toJson (a kept game's players). Lichess's players have none.
		TEST_METHOD(Player_Profile)
		{
			const auto read = [](const char* json) {
				return OnlinePlayer::fromJson(QJsonDocument::fromJson(json).object());
			};
			const OnlinePlayer guest = read(R"({"id":"v9kaf8f3","name":"Player","title":null,"rating":1500,"provisional":true})");
			const OnlinePlayer account = read(R"({"id":"u5jfrzkl","name":"AnnPlays","title":null,"rating":1500,"provisional":true,"profile":true})");
			const OnlinePlayer bot = read(R"({"id":"7vj58wgh","name":"Ada-bot","title":"BOT","botLevel":3,"rating":1500,"profile":true})");
			Assert::IsFalse(guest.hasProfile());
			Assert::IsTrue(account.hasProfile());
			Assert::IsTrue(bot.hasProfile());
			Assert::IsTrue(account.toJson().value("profile").toBool(), L"written back");
			Assert::IsFalse(guest.toJson().contains("profile"));
			Assert::IsTrue(OnlinePlayer::fromJson(account.toJson()).hasProfile());
		}

		// A guest: the server is asked if it is rookrelay, then for a guest; its token, name and kind come back.
		TEST_METHOD(Auth_Guest)
		{
			FakeLichess fake;
			serveRookrelay(fake);
			RookrelayAuth auth(fake.url());
			QSignalSpy ok(&auth, &OnlineAuth::loginSucceeded), failed(&auth, &OnlineAuth::loginFailed);
			auth.startGuest();
			waitUntil([&]() { return ok.count() + failed.count() > 0; });
			Assert::AreEqual(1, (int)ok.count());
			Assert::AreEqual(QString("guest-token"), ok.first().at(0).toString());
			Assert::AreEqual(QString("Player"), ok.first().at(1).toString());
			Assert::AreEqual(QString("guest"), ok.first().at(2).toString());
			Assert::AreEqual(QString("GET /x/health,POST /x/guest"), fake.requests.join(','));
		}

		// A token: /api/account with it; an account without a kind is a user.
		TEST_METHOD(Auth_Token)
		{
			FakeLichess fake;
			serveRookrelay(fake);
			RookrelayAuth auth(fake.url());
			QSignalSpy ok(&auth, &OnlineAuth::loginSucceeded);
			auth.useToken("personal");
			waitUntil([&]() { return ok.count() > 0; });
			Assert::AreEqual(1, (int)ok.count());
			Assert::AreEqual(QString("Carol"), ok.first().at(1).toString());
			Assert::AreEqual(QString("user"), ok.first().at(2).toString());
		}

		// Not rookrelay there (another answer, or nothing at all): said with the address; no guest asked for.
		// No browser sign-in.
		TEST_METHOD(Auth_NoServer_Said)
		{
			FakeLichess fake;
			serveRookrelay(fake, true);
			RookrelayAuth auth(fake.url());
			QSignalSpy failed(&auth, &OnlineAuth::loginFailed);
			auth.startGuest();
			waitUntil([&]() { return failed.count() > 0; });
			Assert::AreEqual(1, (int)failed.count());
			Assert::IsTrue(failed.first().at(0).toString().startsWith("No Viger Chess server at " + fake.url()),
			               failed.first().at(0).toString().toStdWString().c_str());
			Assert::AreEqual(QString("GET /x/health"), fake.requests.join(','));

			RookrelayAuth closed("http://127.0.0.1:1"); // nothing listens there
			QSignalSpy refused(&closed, &OnlineAuth::loginFailed);
			closed.startGuest();
			waitUntil([&]() { return refused.count() > 0; });
			Assert::AreEqual(1, (int)refused.count());

			auth.startLogin();
			Assert::AreEqual(2, (int)failed.count(), L"no browser sign-in");
		}

		// A profile linked as a guest at the server's address: the account is bound there, kind guest. A first
		// run's guest makes a new profile even when another is linked to a guest of the same name.
		TEST_METHOD(UserManager_GuestAtItsAddress)
		{
			FakeLichess fake;
			serveRookrelay(fake);
			UserManager um;
			QStringList asked;
			um.setServerSource([&asked](const QString& serverId, const QString& address) {
				asked << serverId + "@" + address;
				return serverId == "rookrelay" ? std::make_shared<RookrelayServer>(address) : std::shared_ptr<OnlineServer>();
			});
			um.createUser("A", "cat");
			QSignalSpy failed(&um, &UserManager::linkFailed);
			um.linkAccount("rookrelay", "guest", {}, "not an address/x");
			Assert::AreEqual(1, (int)failed.count(), L"refused before anything is asked");
			Assert::IsTrue(asked.isEmpty());

			um.linkAccount("rookrelay", "guest", {}, fake.url());
			waitUntil([&]() { return um.accountConnected("rookrelay"); });
			Assert::AreEqual(fake.url(), um.accountAddress("rookrelay"));
			Assert::AreEqual(QString("Player"), um.accountUsername("rookrelay"));
			Assert::AreEqual(QString("guest-token"), um.accountToken("rookrelay", fake.url()));
			Assert::IsTrue(um.accountToken("rookrelay", "http://127.0.0.1:3000").isEmpty(), L"only at its address");
			const QVariantList accounts = um.accounts();
			Assert::AreEqual(QString("guest"), accounts.first().toMap().value("kind").toString());

			um.createUserWithAccount("rookrelay", "guest", fake.url());
			waitUntil([&]() { return um.userCount() == 2 && um.accountConnected("rookrelay"); });
			Assert::AreEqual(2, um.userCount(), L"a new profile for the new guest");
			Assert::AreEqual(QString("Player"), um.activeUserName());
		}
	};

	// LI-38: a move while Viger Chess restarts its database (503 with Retry-After): it stays on the board and is sent
	// once more; the request id of a failed call in the log.
	TEST_CLASS(RookrelayMoveRetryTest)
	{
		static inline const QString Stream = QStringLiteral("GET /api/board/game/stream/g1");
		static inline const QString Move = QStringLiteral("POST /api/board/game/g1/move/g1f3");
		static inline QStringList _log;
		static inline QtMessageHandler _logBefore = nullptr;

		FakeLichess _fake;
		QTcpSocket* _stream = nullptr;
		QByteArray  _moves = "e2e4 e7e5";                  // what the server has: a gameFull's
		std::function<void(QTcpSocket*, int)> _onMove;     // a move's POST, and which one (1, 2)
		QStringList _events;

		static void restarting(QTcpSocket* socket, const QByteArray& retryAfter = "Retry-After: 1\r\n")
		{
			FakeLichess::json(socket, R"({"error":"The server is restarting its database. Try again in a few seconds."})",
				503, retryAfter + "X-Request-Id: req-42\r\n");
		}
		void echo(const QByteArray& moves)
		{
			_moves = moves;
			FakeLichess::line(_stream, R"({"type":"gameState","moves":")" + moves + R"(","status":"started"})");
		}
		void play(OnlineClient& client, bool endsGame = false)
		{
			_fake.onRequest = [this](QTcpSocket* socket, const QString& method, const QString& path) {
				if (method == "POST" && path.contains("/move/"))
					return _onMove(socket, _fake.count(Move));
				if (!path.startsWith("/api/board/game/stream/"))
					return FakeLichess::json(socket, "[]");
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(_moves.constData()));
				_stream = socket;
			};
			QObject::connect(&client, &OnlineClient::gameStarted, [this] { _events << "start"; });
			QObject::connect(&client, &OnlineClient::opponentMoveReceived, [this](QString move) { _events << "move " + move; });
			QObject::connect(&client, &OnlineClient::moveListReplaced, [this](QString moves, bool refused) {
				_events << (refused ? "lost " : "replaced ") + moves;
			});
			QObject::connect(&client, &OnlineClient::networkError, [this](QString message) { _events << "error " + message; });
			QObject::connect(&client, &OnlineClient::gameEnded, [this](QString status, QString) { _events << "end " + status; });
			client.setUsername("me");
			client.setBaseUrl(_fake.url());
			client.setStreamTiming(5000, 100, 5000);
			client.streamGame("g1");
			waitUntil([this] { return _events.contains("start"); });
			_events.clear();
			client.postMove("g1", "g1f3", endsGame);
		}
		static void wait(int ms) { waitUntil([] { return false; }, ms); }
		static void areEqual(const QStringList& expected, const QStringList& actual)
		{
			Assert::AreEqual(expected.join(" / "), actual.join(" / "));
		}

	public:
		TEST_METHOD(Once_ThenPlayed_NeverLeavesTheBoard)
		{
			_onMove = [this](QTcpSocket* socket, int n) {
				if (n == 1)
					return restarting(socket);
				FakeLichess::json(socket, R"({"ok":true})");
				echo("e2e4 e7e5 g1f3");
				echo("e2e4 e7e5 g1f3 b8c6");
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(700);
			Assert::AreEqual(1, _fake.count(Move), L"not before Retry-After");
			waitUntil([this] { return !_events.isEmpty(); });
			wait(1300);

			areEqual({ "move b8c6" }, _events);
			Assert::AreEqual(2, _fake.count(Move));
			Assert::AreEqual(1, _fake.count(Stream), L"no resync needed");
		}

		// Twice: the stream anew tells. The server hasn't got the move: taken back then, and said.
		TEST_METHOD(Twice_NotPlayed_TheStreamTells)
		{
			_onMove = [](QTcpSocket* socket, int) { restarting(socket); };
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			waitUntil([this] { return _events.size() >= 2; });
			wait(1300);

			areEqual({ "lost e2e4 e7e5", "error Your move didn't reach Viger Chess. Play it again." }, _events);
			Assert::AreEqual(2, _fake.count(Move), L"no third try");
			Assert::AreEqual(2, _fake.count(Stream));
		}

		// The first try was played after all, so the second is refused: the move stays.
		TEST_METHOD(ThenRefused_WasPlayed_Stays)
		{
			_onMove = [this](QTcpSocket* socket, int n) {
				if (n == 1)
					return restarting(socket);
				_moves = "e2e4 e7e5 g1f3 b8c6";
				FakeLichess::json(socket, R"({"error":"Not your turn"})", 400);
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			waitUntil([this] { return !_events.isEmpty(); });

			areEqual({ "move b8c6" }, _events);
			Assert::AreEqual(2, _fake.count(Stream));
		}

		// The echo comes while we wait: nothing is sent again.
		TEST_METHOD(EchoWhileWaiting_NotSentAgain)
		{
			_onMove = [this](QTcpSocket* socket, int) {
				restarting(socket);
				QTimer::singleShot(300, socket, [this] { echo("e2e4 e7e5 g1f3"); });
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(1700);

			areEqual({}, _events);
			Assert::AreEqual(1, _fake.count(Move));
		}

		// The stream is opened again while we wait, without the move: it isn't taken back, its second try comes.
		TEST_METHOD(ResyncWhileWaiting_WaitsForTheSecondTry)
		{
			_onMove = [this](QTcpSocket* socket, int n) {
				if (n == 1)
					return restarting(socket);
				FakeLichess::json(socket, R"({"ok":true})");
				echo("e2e4 e7e5 g1f3");
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(300);
			client.resyncGame();
			wait(1500);

			areEqual({}, _events);
			Assert::AreEqual(2, _fake.count(Stream));
			Assert::AreEqual(2, _fake.count(Move));
		}

		TEST_METHOD(GameLeftOrChangedWhileWaiting_NotSentAgain)
		{
			for (const bool another : { false, true }) {
				_fake.requests.clear();
				_onMove = [](QTcpSocket* socket, int) { restarting(socket); };
				OnlineClient client(std::make_shared<RookrelayServer>());
				play(client);
				wait(300);
				if (another)
					client.streamGame("g2");
				else
					client.stopStream();
				wait(1400);

				areEqual(another ? QStringList{ "start" } : QStringList{}, _events);
				Assert::AreEqual(1, _fake.count(Move));
				_events.clear();
			}
		}

		// The game ends without the move while we wait: it isn't in the game that is kept.
		TEST_METHOD(GameEndsWhileWaiting_MoveTakenBackFirst)
		{
			_onMove = [this](QTcpSocket* socket, int) {
				restarting(socket);
				QTimer::singleShot(300, socket, [this] {
					FakeLichess::line(_stream, R"({"type":"gameState","moves":"e2e4 e7e5","status":"resign","winner":"white"})");
				});
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(1700);

			areEqual({ "lost e2e4 e7e5", "end resign" }, _events);
			Assert::AreEqual(1, _fake.count(Move));
		}

		// Our mate, and the player leaves the result: before the first answer, or while it waits. It is sent all the same.
		TEST_METHOD(MateThenLeft_StillSentOnce)
		{
			for (const bool answeredFirst : { false, true }) {
				_fake.requests.clear();
				_onMove = [](QTcpSocket* socket, int n) {
					if (n > 1)
						return FakeLichess::json(socket, R"({"ok":true})");
					QTimer::singleShot(200, socket, [socket] { restarting(socket); });
				};
				OnlineClient client(std::make_shared<RookrelayServer>());
				play(client, true);
				wait(answeredFirst ? 500 : 50);
				client.stopStream();
				wait(2000);

				areEqual({}, _events);
				Assert::AreEqual(2, _fake.count(Move));
			}
		}

		// The list changes while we wait (a takeback), and the player makes the same move again: sent once for that,
		// not once more for the old one.
		TEST_METHOD(MoveListReplacedWhileWaiting_OldTryDropped)
		{
			_onMove = [this](QTcpSocket* socket, int n) {
				if (n == 1)
					return restarting(socket);
				FakeLichess::json(socket, R"({"ok":true})");
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(300);
			echo("e2e4");
			echo("e2e4 c7c5");
			waitUntil([this] { return _events.size() >= 2; });
			client.postMove("g1", "g1f3");
			wait(1400);

			areEqual({ "replaced e2e4", "move c7c5" }, _events);
			Assert::AreEqual(2, _fake.count(Move));
		}

		// Without Retry-After it is a refusal: its text is shown, the move taken back, no second try.
		TEST_METHOD(WithoutRetryAfter_ShownAndTakenBack)
		{
			_onMove = [](QTcpSocket* socket, int) {
				FakeLichess::json(socket, R"({"error":"The server is stopping."})", 503);
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			play(client);
			wait(1400);

			areEqual({ "error Move failed: The server is stopping.", "lost e2e4 e7e5" }, _events);
			Assert::AreEqual(1, _fake.count(Move));
		}

		// Lichess, as before: any 503 takes the move back at once.
		TEST_METHOD(Lichess_TakenBackAtOnce)
		{
			_onMove = [](QTcpSocket* socket, int) { restarting(socket); };
			LichessClient client;
			play(client);
			wait(1400);

			Assert::AreEqual(2, (int)_events.size());
			Assert::IsTrue(_events[0].startsWith("error Move failed: ") && _events[0].contains("server replied"));
			Assert::AreEqual(QString("lost e2e4 e7e5"), _events[1]);
			Assert::AreEqual(1, _fake.count(Move));
		}

		TEST_METHOD(RequestId_InTheLog)
		{
			_log.clear();
			_logBefore = qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) { _log << message; });
			_onMove = [](QTcpSocket* socket, int) { restarting(socket, {}); };
			{
				OnlineClient client(std::make_shared<RookrelayServer>());
				play(client);
				waitUntil([this] { return !_events.isEmpty(); });
				wait(100);
			}
			qInstallMessageHandler(_logBefore);

			Assert::AreEqual(1, (int)_log.filter("/api/board/game/g1/move/g1f3 failed | HTTP 503 | X-Request-Id: req-42").size());
		}
	};

	// LI-40: quick pairing's wishes (POST /x/seek) and a search that names its game in its own answer.
	TEST_CLASS(RookrelaySeekTest)
	{
		LichessTests::FakeSeekLichess _fake;
		QStringList _started, _failed;

		void setUp(OnlineClient& client)
		{
			QObject::connect(&client, &OnlineClient::gameStarted, [this](QString id) { _started << id; });
			QObject::connect(&client, &OnlineClient::seekFailed, [this](QString message) { _failed << message; });
			client.setUsername("me");
			client.setBaseUrl(_fake.url());
			client.setStreamTiming(5000, 100, 5000, 300);
			client.setSeekTiming(1000, 100);
			client.setToken("token");
		}
		void waitOpen()
		{
			waitUntil([this] { return _fake.seekSocket != nullptr && _fake.events != nullptr; });
			Assert::IsNotNull(_fake.seekSocket, L"the seek's request is open");
		}
		// The seek's socket is chunked by hand in FakeSeekLichess.
		void answer(const QByteArray& json, bool lineEnd = true)
		{
			const QByteArray text = lineEnd ? json + '\n' : json;
			_fake.seekSocket->write(QByteArray::number(text.size(), 16) + "\r\n" + text + "\r\n");
		}
		QString lastBody(const QString& request) const { return _fake.bodies.value(int(_fake.requests.lastIndexOf(request))); }

	public:
		// The game is the one the answer names, though its speed isn't the search's and no gameStart came.
		TEST_METHOD(AnyClock_TheAnswersGame)
		{
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.startSpeedSeek("blitz", true);
			waitOpen();
			Assert::AreEqual(QString("speed=blitz&rated=true"), lastBody("POST /x/seek"));
			Assert::IsTrue(client.seekState().value("anyClock").toBool());

			answer({});
			answer(R"({"gameId":"anyg0001"})");
			waitUntil([this] { return !_started.isEmpty(); });

			Assert::AreEqual(QString("anyg0001"), _started.join(","));
			Assert::IsFalse(client.seeking());
			Assert::IsTrue(client.canSeekAgain());
			client.seekAgain(); // the wish, not the game it met (FakeSeekLichess's isn't rated)
			waitUntil([this] { return _fake.count("POST /x/seek") == 2; });
			Assert::AreEqual(QString("speed=blitz&rated=true"), lastBody("POST /x/seek"));
			Assert::IsTrue(_failed.isEmpty());
		}

		TEST_METHOD(AnyClock_GameStartOfAnotherSpeed_Taken)
		{
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.startSpeedSeek("any", true);
			waitOpen();
			LichessTests::FakeLichess::line(_fake.events, _fake.gameStart("anyg0002", "lobby", "bullet"));
			waitUntil([this] { return !_started.isEmpty(); });
			Assert::AreEqual(QString("anyg0002"), _started.join(","));
		}

		// A last line without its line end; the same on the Board API's path. A bot is asked for casual only.
		TEST_METHOD(AllowBots_CasualOnItsOwnPath)
		{
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.startSeek(300, 3, 0, true, "standard", true);
			waitOpen();
			Assert::AreEqual(QString("time=5&increment=3&rated=false&allowBots=true"), lastBody("POST /x/seek"));
			Assert::IsFalse(client.seekState().value("rated").toBool());
			answer(R"({"gameId":"botg0001"})", false);
			_fake.endSeek();
			waitUntil([this] { return !_started.isEmpty(); });
			Assert::AreEqual(QString("botg0001"), _started.join(","));

			client.startSeek(300, 3, 0, false, "standard");
			waitUntil([this] { return _fake.count("POST /api/board/seek") == 1; });
			Assert::AreEqual(1, _fake.count("POST /api/board/seek"), L"no wish: the Board API's path");
		}

		// Nobody came: the server's words, at once.
		TEST_METHOD(NobodyCame_Said)
		{
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.startSpeedSeek("rapid", false, true);
			waitOpen();
			answer(R"({"error":"No opponent found. Try again."})");
			waitUntil([this] { return !_failed.isEmpty(); });
			Assert::AreEqual(QString("No opponent found. Try again."), _failed.join("|"));
			Assert::IsFalse(client.seeking());
		}

		// The empty lines keep the request alive past its timeout.
		TEST_METHOD(EmptyLines_KeepItAlive)
		{
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.setRequestTimeout(600);
			client.startSpeedSeek("rapid", false);
			waitOpen();
			for (int i = 0; i < 8; ++i) {
				waitUntil([] { return false; }, 200);
				Assert::IsNotNull(_fake.seekSocket, L"still open");
				answer({});
			}
			Assert::IsTrue(client.seeking());
			Assert::IsTrue(_failed.isEmpty());
		}

		// Who else is waiting (GET /x/seek/near), and what our own seek is called there.
		void answerNear(const QByteArray& join, int joinStatus = 200, bool gameStartFirst = false)
		{
			_fake.onRequest = [this, before = _fake.onRequest, join, joinStatus, gameStartFirst](QTcpSocket* socket, const QString& method, const QString& path) {
				if (path == "/x/seek/near")
					LichessTests::FakeLichess::json(socket, _near);
				else if (path.startsWith("/x/seek/") && gameStartFirst) // the join's own answer never comes
					LichessTests::FakeLichess::line(_fake.events, _fake.gameStart("near0001", "lobby", "rapid", true));
				else if (path.startsWith("/x/seek/"))
					LichessTests::FakeLichess::json(socket, join, joinStatus);
				else
					before(socket, method, path);
			};
		}
		QByteArray _near = R"({"search":"own-1","nearMisses":[{"id":"a_b-1","name":"Player","rating":null,"provisional":false,)"
		                   R"("clock":"10+0","speed":"rapid","rated":true}]})";

		// A casual 3+0 search joins a rated 10+0 one: the game is the join's, another speed and rating.
		TEST_METHOD(NearSeek_Joined)
		{
			answerNear(R"({"gameId":"near0001"})");
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.setSeekNearTiming(300, 100);
			client.startSeek(180, 0, 0, false, "standard");
			waitOpen();
			Assert::AreEqual(0, _fake.count("GET /x/seek/near"), L"not at once");
			waitUntil([&] { return !client.seekNearby().isEmpty(); });
			Assert::AreEqual(1, (int)client.seekNearby().size());
			Assert::AreEqual(QString("10+0"), client.seekNearby().first().toMap().value("clock").toString());
			Assert::IsTrue(client.seekCanWiden());

			client.joinNearSeek("a_b-1");
			Assert::AreEqual(QString("a_b-1"), client.seekNearAction());
			waitUntil([this] { return !_started.isEmpty(); });
			Assert::AreEqual(1, _fake.count("POST /x/seek/a_b-1/join"));
			Assert::AreEqual(QString("near0001"), _started.join(","));
			Assert::IsFalse(client.seeking());
			Assert::IsTrue(client.seekNearby().isEmpty() && client.seekNearAction().isEmpty() && !client.seekCanWiden());
			const int asked = _fake.count("GET /x/seek/near");
			waitUntil([] { return false; }, 400);
			Assert::AreEqual(asked, _fake.count("GET /x/seek/near"), L"no more questions");

			client.seekAgain(); // what was asked for
			waitUntil([this] { return _fake.count("POST /api/board/seek") == 2; });
			Assert::AreEqual(QString("time=3&increment=0&rated=false&variant=standard"), lastBody("POST /api/board/seek"));
		}

		// The game's gameStart comes before the join's answer: taken, though its speed and rating are the other's.
		TEST_METHOD(NearSeek_GameStartFirst)
		{
			answerNear({}, 200, true);
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.setSeekNearTiming(100, 100);
			client.startSeek(180, 0, 0, false, "standard");
			waitOpen();
			waitUntil([&] { return !client.seekNearby().isEmpty(); });
			client.joinNearSeek("a_b-1");
			waitUntil([this] { return !_started.isEmpty(); });
			Assert::AreEqual(QString("near0001"), _started.join(","));
		}

		// Gone meanwhile: said, the search waits on, and takes only games of its own kind again.
		TEST_METHOD(NearSeek_Gone_WaitsOn)
		{
			answerNear(R"({"error":"That search is gone."})", 409);
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			QStringList refused;
			QObject::connect(&client, &OnlineClient::seekNearFailed, [&](QString message) { refused << message; });
			client.setSeekNearTiming(100, 300);
			client.startSeek(180, 0, 0, false, "standard");
			waitOpen();
			waitUntil([&] { return !client.seekNearby().isEmpty(); });
			_near = R"({"search":"own-1","nearMisses":[]})";
			client.joinNearSeek("a_b-1");
			waitUntil([&] { return !refused.isEmpty(); });
			Assert::AreEqual(QString("That search is gone."), refused.join("|"));
			Assert::IsTrue(client.seeking() && client.seekNearby().isEmpty() && client.seekNearAction().isEmpty());
			LichessTests::FakeLichess::line(_fake.events, _fake.gameStart("other001", "lobby", "rapid", false));
			waitUntil([] { return false; }, 300);
			Assert::IsTrue(_started.isEmpty() && _failed.isEmpty());
			const int asked = _fake.count("GET /x/seek/near");
			waitUntil([&] { return _fake.count("GET /x/seek/near") > asked; });
			Assert::IsTrue(_fake.count("GET /x/seek/near") > asked, L"it asks on");
		}

		// "Any blitz": the seek goes on with every clock of its speed, and New opponent repeats that.
		TEST_METHOD(NearSeek_Widened)
		{
			answerNear(R"({"ok":true})");
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.setSeekNearTiming(100, 100);
			client.startSeek(180, 0, 0, false, "standard");
			waitOpen();
			waitUntil([&] { return client.seekCanWiden(); });
			client.widenSeek();
			waitUntil([&] { return client.seekState().value("anyClock").toBool(); });
			Assert::AreEqual(1, _fake.count("POST /x/seek/own-1/widen"));
			Assert::IsTrue(client.seeking() && client.seekState().value("anyClock").toBool() && !client.seekCanWiden());
			Assert::AreEqual(QString("blitz"), client.seekState().value("speed").toString());
			answer(R"({"gameId":"wide0001"})");
			waitUntil([this] { return !_started.isEmpty(); });
			client.seekAgain();
			waitUntil([this] { return _fake.count("POST /x/seek") == 1; });
			Assert::AreEqual(QString("speed=blitz&rated=false"), lastBody("POST /x/seek"));
		}

		// Too many requests: asked again, the list and "Any blitz" stay.
		TEST_METHOD(NearSeek_429_AskedAgain)
		{
			int status = 200;
			_fake.onRequest = [this, &status, before = _fake.onRequest](QTcpSocket* socket, const QString& method, const QString& path) {
				if (path == "/x/seek/near")
					LichessTests::FakeLichess::json(socket, _near, status);
				else
					before(socket, method, path);
			};
			OnlineClient client(std::make_shared<RookrelayServer>());
			setUp(client);
			client.setSeekNearTiming(100, 100);
			client.startSeek(180, 0, 0, false, "standard");
			waitUntil([&] { return client.seekCanWiden(); });
			status = 429;
			const int asked = _fake.count("GET /x/seek/near");
			waitUntil([&] { return _fake.count("GET /x/seek/near") >= asked + 3; });
			Assert::IsTrue(_fake.count("GET /x/seek/near") >= asked + 3);
			Assert::IsTrue(client.seekCanWiden() && client.seekNearby().size() == 1);
			client.cancelSeek();
		}

		// The server has no seek of ours any more, or doesn't know the question (404): asked once.
		TEST_METHOD(NearSeek_NothingWaiting_AskedOnce)
		{
			_near = R"({"search":null,"nearMisses":[]})";
			answerNear({});
			for (const bool known : { true, false }) {
				if (!known)
					_fake.onRequest = [this, before = _fake.onRequest](QTcpSocket* socket, const QString& method, const QString& path) {
						if (path == "/x/seek/near")
							LichessTests::FakeLichess::answer(socket, 404, "Not Found");
						else
							before(socket, method, path);
					};
				OnlineClient client(std::make_shared<RookrelayServer>());
				setUp(client);
				client.setSeekNearTiming(100, 100);
				const int asked = _fake.count("GET /x/seek/near");
				client.startSeek(180, 0, 0, false, "standard");
				waitUntil([] { return false; }, 700);
				Assert::AreEqual(asked + 1, _fake.count("GET /x/seek/near"));
				Assert::IsTrue(client.seeking() && client.seekNearby().isEmpty());
			}
		}

		// Lichess has neither: bots are left out, any clock is refused without a request.
		TEST_METHOD(Lichess_NoWishes)
		{
			LichessClient client;
			setUp(client);
			client.startSpeedSeek("blitz", true);
			Assert::AreEqual(1, (int)_failed.size());
			Assert::IsFalse(client.seeking());
			client.setSeekNearTiming(50, 50);
			client.startSeek(600, 0, 0, true, "standard", true);
			waitOpen();
			Assert::AreEqual(0, _fake.count("POST /x/seek"));
			Assert::AreEqual(QString("time=10&increment=0&rated=true&variant=standard"), lastBody("POST /api/board/seek"));
			answer(R"({"gameId":"lichess1"})"); // not Lichess's: a line there is dropped, as before
			waitUntil([] { return false; }, 300);
			Assert::IsTrue(client.seeking());
			Assert::IsTrue(_started.isEmpty());
			Assert::AreEqual(0, _fake.count("GET /x/seek/near"), L"nor who else is waiting");
		}
	};
}
