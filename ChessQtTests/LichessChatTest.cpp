#include <CppUnitTest.h>
#include "LichessClient.h"
#include "TestSupport.h"
#include "FakeLichess.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// LI-08: the game's chat through the Board API (OnlineClient): the stream's chatLine, POST and GET
// /api/board/game/<id>/chat, against FakeLichess (which answers the chat paths itself).
namespace LichessTests
{
	TEST_CLASS(LichessChatTests)
	{
		static const inline QString Chat = QStringLiteral("GET /api/board/game/g1/chat");

		static void setUp(LichessClient& client, const FakeLichess& lichess)
		{
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setStreamTiming(5000, 100, 5000);
			client.setChatAllowed(true); // LI-29: known not to be in kid mode
		}

		// What a test sees of the client's chat.
		struct Watch
		{
			QStringList received; // "g1 friend: hi"
			QStringList sent;     // "g1 hi"
			QStringList loaded;   // "g1 friend: hi | me: yo"
			QStringList failed;   // "g1 Chat failed: …"

			explicit Watch(LichessClient& client)
			{
				QObject::connect(&client, &LichessClient::chatReceived, [this](QString game, OnlineChatLine line) {
					received << game + " " + line.user() + ": " + line.text();
				});
				QObject::connect(&client, &LichessClient::chatSent, [this](QString game, QString text) { sent << game + " " + text; });
				QObject::connect(&client, &LichessClient::chatLoaded, [this](QString game, QList<OnlineChatLine> lines) {
					QStringList parts;
					for (const OnlineChatLine& line : lines)
						parts << line.user() + ": " + line.text();
					loaded << game + " " + parts.join(" | ");
				});
				QObject::connect(&client, &LichessClient::chatFailed, [this](QString game, QString text, QString message) {
					failed << game + " " + message + " [" + text + "]";
				});
			}
		};

		static QStringList lines(std::initializer_list<const char*> l)
		{
			QStringList out;
			for (const char* s : l) out << QString::fromUtf8(s);
			return out;
		}

		static void areEqual(const QStringList& expected, const QStringList& actual)
		{
			Assert::AreEqual(expected.join(" || ").toStdWString(), actual.join(" || ").toStdWString());
		}
		// Lines sent at once go on connections of their own: they reach the server, and their answers come
		// back, in any order (BL-50).
		static void areEqualInAnyOrder(QStringList expected, QStringList actual)
		{
			expected.sort();
			actual.sort();
			areEqual(expected, actual);
		}

	public:
		// Only the players' room: a spectator's line, a line without text and one of another type are left out.
		TEST_METHOD(ChatLine_PlayerRoomOnly)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(""));
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"friend","text":"Hello"})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"spectator","username":"watcher","text":"nice"})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"friend","text":""})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"lichess","text":"Friend offers a draw"})");
			};
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.streamGame("g1");
			waitUntil([&] { return watch.received.size() >= 2; });
			waitUntil([] { return false; }, 150); // nothing more is coming

			areEqual(lines({ "g1 friend: Hello", "g1 lichess: Friend offers a draw" }), watch.received);
		}

		// The text goes as a form: a space and a plus are encoded; 140 characters at most; nothing for a blank one.
		TEST_METHOD(SendChat_PostsTheRoomAndTheText)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.sendChat("g1", " Good luck + have fun! ");
			client.sendChat("g1", QString(200, QLatin1Char('a')));
			client.sendChat("g1", "   ");
			client.sendChat("", "no game");
			waitUntil([&] { return watch.sent.size() >= 2; });

			areEqualInAnyOrder({ QStringLiteral("room=player&text=Good%20luck%20%2B%20have%20fun%21"),
			                     QStringLiteral("room=player&text=") + QString(140, QLatin1Char('a')) }, lichess.chatPosts);
			areEqualInAnyOrder({ QStringLiteral("g1 Good luck + have fun!"), "g1 " + QString(140, QLatin1Char('a')) }, watch.sent);
			Assert::IsTrue(watch.failed.isEmpty());
		}

		// Lichess drops control characters and "other symbols" (emoji, a chess piece, a heart) and trims, and says
		// nothing for a line left empty: we send the same text, so the stream's echo matches our row. A run of spaces
		// goes as one (Viger Chess's rule, on every server: LI-30).
		TEST_METHOD(SendChat_DropsWhatLichessDrops)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.sendChat("g1", QString::fromUtf8("Hi\t\xF0\x9F\x98\x80 th\xC3\xA9re\n \xE2\x99\x9F \xE2\x9D\xA4 !"));
			client.sendChat("g1", QString::fromUtf8("\xF0\x9F\x98\x80\xF0\x9F\x98\x80"));
			client.sendChat("g1", QString::fromUtf8("ok \xF0\x9F\x98\x80"));
			waitUntil([&] { return watch.sent.size() >= 2; });

			areEqualInAnyOrder({ QStringLiteral("room=player&text=Hi%20th%C3%A9re%20%21"),
			                     QStringLiteral("room=player&text=ok") }, lichess.chatPosts);
			Assert::AreEqual(QStringLiteral("ok"), OnlineClient::chatText(QString::fromUtf8(" ok \xF0\x9F\x98\x80 ")));
			Assert::AreEqual(140, int(OnlineClient::chatText(QString(150, QLatin1Char('a'))).size()));
		}

		// A refused form's answer has the reason inside "error": {"text": ["..."]}.
		TEST_METHOD(SendChat_RefusedForm_SaysTheField)
		{
			FakeLichess lichess;
			lichess.chatPostStatus = 400;
			lichess.chatPostError = R"({"text":["Maximum length is 140"],"error":{"text":["Maximum length is 140"]}})";
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.sendChat("g1", "hi");
			waitUntil([&] { return !watch.failed.isEmpty(); });

			areEqual(lines({ "g1 Chat failed: Maximum length is 140 [hi]" }), watch.failed);
		}

		TEST_METHOD(SendChat_Refused_SaysWhy)
		{
			FakeLichess lichess;
			lichess.chatPostStatus = 400;
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.sendChat("g1", "hi");
			waitUntil([&] { return !watch.failed.isEmpty(); });

			areEqual(lines({ "g1 Chat failed: Chat is disabled [hi]" }), watch.failed);
			Assert::IsTrue(watch.sent.isEmpty());
		}

		TEST_METHOD(SendChat_TooFast_SaysSo)
		{
			FakeLichess lichess;
			lichess.chatPostStatus = 429;
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.sendChat("g1", "hi");
			waitUntil([&] { return !watch.failed.isEmpty(); });

			areEqual(lines({ "g1 Chat failed: you are sending too fast [hi]" }), watch.failed);
		}

		// LI-30: the text as Viger Chess keeps it, on every server: zero-width and direction marks dropped, composed
		// letters (NFC), each run of white space one space, then trimmed and cut to 140.
		TEST_METHOD(ChatText_AsVigerChessKeepsIt)
		{
			Assert::AreEqual(QStringLiteral("good game"), OnlineClient::chatText(QStringLiteral("good  game")));
			Assert::AreEqual(QStringLiteral("good game"), OnlineClient::chatText(QString::fromUtf8("good\xC2\xA0\xC2\xA0game")),
			                 L"no-break spaces are white space too");
			Assert::AreEqual(QStringLiteral("ab"), OnlineClient::chatText(QString::fromUtf8("a\xE2\x80\x8B" "b")), L"U+200B");
			Assert::AreEqual(QStringLiteral("hi"), OnlineClient::chatText(QString::fromUtf8("\xE2\x80\xAEhi\xE2\x80\xAC")),
			                 L"U+202E, U+202C");
			Assert::AreEqual(QStringLiteral("ok"), OnlineClient::chatText(QString::fromUtf8("\xEF\xBB\xBFok\xE2\x81\xA0")),
			                 L"U+FEFF, U+2060");
			Assert::AreEqual(QString::fromUtf8("caf\xC3\xA9"), OnlineClient::chatText(QString::fromUtf8("cafe\xCC\x81")),
			                 L"e and a combining acute: one letter");
			Assert::AreEqual(140, int(OnlineClient::chatText(QString(100, QLatin1Char('a')) + "    " + QString(100, QLatin1Char('b'))).size()),
			                 L"cut after the spaces are made one");
			Assert::AreEqual(QString(), OnlineClient::chatText(QString::fromUtf8(" \xE2\x80\x8B ")), L"nothing left");
		}

		// LI-30: a line's side, where the server says (Viger Chess's "color"): the stream's and the GET's; Lichess's
		// lines have none, and neither has anything but white or black.
		TEST_METHOD(ChatLine_ItsSide)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(""));
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"Player","text":"a","color":"white"})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"Player","text":"b","color":"black"})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"friend","text":"c"})");
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"x","text":"d","color":"red"})");
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList sides;
			QObject::connect(&client, &LichessClient::chatReceived, [&](QString, OnlineChatLine line) {
				sides << line.text() + "=" + line.color();
			});
			client.streamGame("g1");
			waitUntil([&] { return sides.size() >= 4; });
			areEqual(lines({ "a=white", "b=black", "c=", "d=" }), sides);

			const QList<OnlineChatLine> got = OnlineChatLine::fromJson(
				R"([{"user":"Player","text":"Good luck","color":"white"},{"user":"Player","text":"Have fun!","color":"black"},{"user":"friend","text":"hi"}])");
			Assert::AreEqual(3, int(got.size()));
			Assert::AreEqual(QStringLiteral("white"), got[0].color());
			Assert::AreEqual(QStringLiteral("black"), got[1].color());
			Assert::AreEqual(QString(), got[2].color());
			Assert::IsFalse(got[0] == OnlineChatLine("Player", "Good luck", "black"), L"the side is part of the line");
			Assert::IsTrue(got[0] == OnlineChatLine("Player", "Good luck", "white"));
		}

		// GET: [{ text, user }], a line without text left out; a failed GET says nothing.
		TEST_METHOD(FetchChat_ReadsTheLines)
		{
			FakeLichess lichess;
			lichess.chatHistory = R"([{"text":"hi","user":"friend"},{"text":"","user":"x"},{"text":"yo","user":"me"}])";
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.fetchChat("g1");
			waitUntil([&] { return !watch.loaded.isEmpty(); });

			areEqual(lines({ "g1 friend: hi | me: yo" }), watch.loaded);
		}

		TEST_METHOD(FetchChat_Unreadable_Silent)
		{
			FakeLichess lichess;
			lichess.chatHistory = "not json";
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.fetchChat("g1");
			waitUntil([&] { return !watch.loaded.isEmpty(); });

			areEqual(lines({ "g1 " }), watch.loaded); // no lines, and no failure
			Assert::IsTrue(watch.failed.isEmpty());
		}

		// A started game asks for its chat once (a rejoin: what was said), as the game's players are not the AI.
		TEST_METHOD(GameStarted_AsksForTheChat_UnlessTheAIPlays)
		{
			FakeLichess lichess;
			lichess.chatHistory = R"([{"text":"hi","user":"friend"}])";
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == QLatin1String("/api/users"))
					return FakeLichess::json(socket, "[]");
				FakeLichess::startStream(socket);
				static const QByteArray aiGame = R"({"type":"gameFull","id":"ai1","white":{"id":"me","name":"Me"},"black":{"aiLevel":3},"state":{"moves":"","status":"started"}})";
				FakeLichess::line(socket, path.endsWith("/ai1") ? aiGame : FakeLichess::gameFull(""));
			};
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.streamGame("g1");
			waitUntil([&] { return !watch.loaded.isEmpty(); });
			Assert::AreEqual(1, lichess.count(Chat));
			areEqual(lines({ "g1 friend: hi" }), watch.loaded);

			client.streamGame("ai1");
			waitUntil([] { return false; }, 300);
			Assert::AreEqual(0, lichess.count("GET /api/board/game/ai1/chat"), L"Lichess has no chat against its AI");
		}

		// The stream is closed once the game is over (stopStream); the chat still works: it takes the game's id.
		TEST_METHOD(Chat_WorksAfterTheStreamStopped)
		{
			FakeLichess lichess;
			lichess.chatHistory = R"([{"text":"gg","user":"friend"}])";
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == QLatin1String("/api/users"))
					return FakeLichess::json(socket, "[]");
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(""));
			};
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);

			client.streamGame("g1");
			waitUntil([&] { return !watch.loaded.isEmpty(); });
			watch.loaded.clear();
			client.stopStream();

			client.sendChat("g1", "Thank you");
			client.fetchChat("g1");
			waitUntil([&] { return !watch.sent.isEmpty() && !watch.loaded.isEmpty(); });

			areEqual(lines({ "g1 Thank you" }), watch.sent);
			areEqual(lines({ "g1 friend: gg" }), watch.loaded);
		}

		// Lichess has chat, and says which name its own lines come under (rookrelay has none: RookrelayTest).
		TEST_METHOD(LichessServer_HasChat)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			Assert::IsTrue(client.server().traits().chat());
			Assert::AreEqual(QStringLiteral("lichess"), client.server().chatSystemUser());
		}

		// LI-29: an account in kid mode, or not known yet (a new client): Lichess would take and give the chat, so
		// nothing is asked for or sent, during the game and after it, and a line on the stream isn't given on.
		TEST_METHOD(ChatNotAllowed_NothingAskedSentOrShown)
		{
			Assert::IsFalse(LichessClient().chatAllowed(), L"not known yet is no");

			FakeLichess lichess;
			lichess.chatHistory = R"([{"text":"hi","user":"friend"}])";
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == QLatin1String("/api/users"))
					return FakeLichess::json(socket, "[]");
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(""));
				FakeLichess::line(socket, R"({"type":"chatLine","room":"player","username":"friend","text":"Hello"})");
			};
			LichessClient client;
			setUp(client, lichess);
			client.setChatAllowed(false);
			Watch watch(client);
			bool started = false;
			QObject::connect(&client, &LichessClient::gameStarted, [&] { started = true; });

			client.streamGame("g1");
			waitUntil([&] { return started; });
			client.sendChat("g1", "hi");
			waitUntil([] { return false; }, 200);
			client.stopStream();
			client.sendChat("g1", "gg");
			client.fetchChat("g1");
			waitUntil([] { return false; }, 200);

			Assert::IsTrue(started);
			Assert::AreEqual(0, lichess.count(Chat));
			Assert::IsTrue(lichess.chatPosts.isEmpty());
			Assert::IsTrue(watch.received.isEmpty() && watch.loaded.isEmpty() && watch.sent.isEmpty() && watch.failed.isEmpty());
		}

		// Turned on while the chat's answer is on its way: the lines are dropped.
		TEST_METHOD(ChatNotAllowed_DropsAnAnswerOnItsWay)
		{
			FakeLichess lichess;
			lichess.chatHistory = R"([{"text":"hi","user":"friend"}])";
			LichessClient client;
			setUp(client, lichess);
			Watch watch(client);
			client.fetchChat("g1");
			client.setChatAllowed(false);
			waitUntil([&] { return lichess.count(Chat) > 0; });
			waitUntil([] { return false; }, 200);
			Assert::AreEqual(1, lichess.count(Chat));
			Assert::IsTrue(watch.loaded.isEmpty());
		}

		// /api/account's "kid", left out when it is off.
		TEST_METHOD(Account_TellsKidMode)
		{
			FakeLichess lichess;
			QByteArray account = R"({"id":"me","username":"Me","kid":true})";
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) { FakeLichess::json(socket, account); };
			LichessClient client;
			setUp(client, lichess);
			client.setToken("token");
			QStringList told;
			QObject::connect(&client, &LichessClient::accountFetched, [&](QString name, QVariantMap, bool kid) {
				told << name + (kid ? " kid" : "");
			});
			client.refreshAccount();
			waitUntil([&] { return told.size() >= 1; });
			account = R"({"id":"me","username":"Me"})";
			client.refreshAccount();
			waitUntil([&] { return told.size() >= 2; });
			areEqual(lines({ "Me kid", "Me" }), told);
		}
	};
}
