#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QUrlQuery>
#include <CppUnitTest.h>
#include "LichessClient.h"
#include "TestSupport.h"
#include "FakeLichess.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-10 step 2: the account's event stream and the challenges to the player.
namespace LichessTests
{
	// A "challenge" event as Lichess sends it on /api/stream/event.
	static QByteArray challengeEvent(const char* id, const char* direction = "in", const char* extra = "",
	                                 const char* compat = R"("compat":{"bot":false,"board":true},)")
	{
		return QByteArray(R"({"type":"challenge",)") + compat + R"("challenge":{"id":")" + id
			+ R"(","url":"https://lichess.org/)" + id + R"(","status":"created",)"
			+ R"("challenger":{"id":"friend","name":"Friend","rating":1712,"provisional":true},)"
			+ R"("destUser":{"id":"me","name":"Me","rating":1500},)"
			+ R"("variant":{"key":"standard"},"rated":true,"speed":"rapid",)"
			+ R"("timeControl":{"type":"clock","limit":600,"increment":5,"show":"10+5"},)"
			+ R"("color":"white","direction":")" + direction + "\"" + extra + "}}";
	}

	static QByteArray simpleEvent(const char* type, const char* id)
	{
		return QByteArray(R"({"type":")") + type + R"(","challenge":{"id":")" + id + R"("}})";
	}

	static QJsonObject json(const QByteArray& text) { return QJsonDocument::fromJson(text).object(); }

	static QStringList ids(const LichessClient& client)
	{
		QStringList list;
		for (const auto& row : client.incomingChallenges())
			list << row.toMap().value("id").toString();
		return list;
	}

	static void areEqual(const QStringList& expected, const QStringList& actual)
	{
		Assert::AreEqual(expected.join(" | ").toStdWString(), actual.join(" | ").toStdWString());
	}

	TEST_CLASS(LichessChallengeTests)
	{
	public:
		TEST_METHOD(ParseChallenge_RealTime)
		{
			const QVariantMap row = LichessClient().parseChallenge(json(challengeEvent("c1")));
			Assert::AreEqual(QString("c1"), row.value("id").toString());
			Assert::AreEqual(QString("Friend"), row.value("challengerName").toString());
			Assert::AreEqual(1712, row.value("challengerRating").toInt());
			Assert::IsTrue(row.value("challengerProvisional").toBool());
			Assert::AreEqual(QString("10+5"), row.value("timeControlText").toString());
			Assert::AreEqual(QString("rapid"), row.value("speed").toString());
			Assert::IsTrue(row.value("rated").toBool());
			Assert::AreEqual(QString("black"), row.value("ourSide").toString(), L"the challenger plays White");
			Assert::IsTrue(row.value("canPlayHere").toBool());
			Assert::AreEqual(QString("https://lichess.org/c1"), row.value("url").toString());
			Assert::AreEqual(QString("Friend (1712?)"), row.value("challengerText").toString());
			Assert::AreEqual(QString("You play Black"), row.value("sideText").toString());
		}

		TEST_METHOD(ParseChallenge_TimeControlsAndSides)
		{
			auto parse = [](const char* timeControl, const char* color) {
				return LichessClient().parseChallenge(json(QByteArray(R"({"type":"challenge","challenge":{"id":"c2",)")
					+ R"("timeControl":)" + timeControl + R"(,"color":")" + color + R"("}})"));
			};
			Assert::AreEqual(QString("3 days per move"), parse(R"({"type":"correspondence","daysPerTurn":3})", "black").value("timeControlText").toString());
			Assert::AreEqual(QString("1 day per move"), parse(R"({"type":"correspondence","daysPerTurn":1})", "black").value("timeControlText").toString());
			Assert::AreEqual(QString("Unlimited"), parse(R"({"type":"unlimited"})", "black").value("timeControlText").toString());
			Assert::AreEqual(QString("white"), parse(R"({"type":"unlimited"})", "black").value("ourSide").toString());
			Assert::AreEqual(QString("random"), parse(R"({"type":"unlimited"})", "random").value("ourSide").toString());
			Assert::AreEqual(QString("Random side"), parse(R"({"type":"unlimited"})", "random").value("sideText").toString());
			Assert::AreEqual(QString("FM Speedy (2105)"), LichessClient().parseChallenge(json(
				R"({"type":"challenge","challenge":{"id":"c7","challenger":{"name":"Speedy","rating":2105,"title":"FM"}}})"))
				.value("challengerText").toString());
		}

		// Lichess's compat.board decides, for the variants Chess++ plays (standard, Chess960: LI-01A);
		// without compat, the speeds the Board API plays in a direct challenge, which a challenge to us
		// is: Blitz too.
		TEST_METHOD(ParseChallenge_WhatThisAppCanPlay)
		{
			auto canPlay = [](const QByteArray& event) { return LichessClient().parseChallenge(json(event)).value("canPlayHere").toBool(); };
			Assert::IsFalse(canPlay(challengeEvent("c3", "in", "", R"("compat":{"bot":false,"board":false},)")), L"e.g. Bullet");
			Assert::IsTrue(canPlay(R"({"type":"challenge","compat":{"board":true},"challenge":{"id":"c4","variant":{"key":"chess960"},"speed":"rapid"}})"));
			Assert::AreEqual(QString("Chess960"), LichessClient().parseChallenge(json(
				R"({"type":"challenge","challenge":{"id":"c4","variant":{"key":"chess960"}}})")).value("variantName").toString());
			Assert::IsFalse(canPlay(R"({"type":"challenge","compat":{"board":true},"challenge":{"id":"c9","variant":{"key":"crazyhouse"},"speed":"rapid"}})"));
			Assert::IsFalse(canPlay(R"({"type":"challenge","challenge":{"id":"c10","variant":{"key":"atomic"},"speed":"rapid"}})"));
			Assert::IsTrue(canPlay(R"({"type":"challenge","challenge":{"id":"c5","speed":"blitz"}})"));
			Assert::IsTrue(canPlay(R"({"type":"challenge","challenge":{"id":"c6","speed":"classical"}})"));
			Assert::IsFalse(canPlay(R"({"type":"challenge","challenge":{"id":"c8","speed":"bullet"}})"));
		}

		// Resent unchanged after a reconnect: the list isn't rebuilt (an open Decline… menu stays).
		TEST_METHOD(EventLine_ResentUnchanged_NoChange)
		{
			LichessClient client;
			client.setUsername("me");
			int changes = 0;
			QObject::connect(&client, &LichessClient::incomingChallengesChanged, [&]() { ++changes; });
			client.handleEventStreamLine(challengeEvent("c1"));
			client.handleEventStreamLine(challengeEvent("c1"));
			Assert::AreEqual(1, changes);
			client.handleEventStreamLine(challengeEvent("c1", "in", R"(,"rated":false)"));
			Assert::AreEqual(2, changes, L"changed: updated");
		}

		// The finished game's rematch offer has its own bar: no challenge sound, and its id says which
		// row the challenge bar leaves out.
		TEST_METHOD(RematchOffer_WhileWatching_NoSecondNotice)
		{
			LichessClient client;
			client.setOffline(true); // no event stream to open
			client.setUsername("me");
			client.setToken("token");
			client.handleGameStreamLine(R"({"type":"gameFull","id":"game0001","white":{"id":"me","name":"Me"},"black":{"id":"friend","name":"Friend"},
				"state":{"moves":"e2e4","status":"started"}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"resign","winner":"white"})");
			client.watchForRematch();
			QStringList received;
			QObject::connect(&client, &LichessClient::challengeReceived, [&](QString id) { received << id; });

			client.handleEventStreamLine(challengeEvent("rem00001", "in", R"(,"rematchOf":"game0001")"));

			Assert::AreEqual(QString("rem00001"), client.rematchOfferId());
			areEqual({ "rem00001" }, ids(client));
			Assert::IsTrue(received.isEmpty());
			client.stopStream(); // left the finished game: the challenge bar may show it now
			Assert::AreEqual(QString(), client.rematchOfferId());
		}

		TEST_METHOD(EventLine_ChallengeToUs_ListedOnce_ThenCanceled)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList received;
			QObject::connect(&client, &LichessClient::challengeReceived, [&](QString id) { received << id; });

			client.handleEventStreamLine(challengeEvent("c1"));
			client.handleEventStreamLine(challengeEvent("c1")); // resent, e.g. after a reconnect
			areEqual({ "c1" }, ids(client));
			areEqual({ "c1" }, received);

			client.handleEventStreamLine(simpleEvent("challengeCanceled", "c1"));
			Assert::IsTrue(client.incomingChallenges().isEmpty());
		}

		// The stream shows our own challenges too.
		TEST_METHOD(EventLine_OurOwnChallenges_NotListed)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleEventStreamLine(challengeEvent("c1", "out"));
			client.handleEventStreamLine(R"({"type":"challenge","challenge":{"id":"c2","challenger":{"id":"me"},"destUser":{"id":"friend"}}})");
			client.handleEventStreamLine(R"({"type":"challenge","challenge":{"id":"c3","challenger":{"id":"friend"},"destUser":{"id":"someoneelse"}}})");
			Assert::IsTrue(client.incomingChallenges().isEmpty());

			// Without "direction" (older events): to us when we are its destUser.
			client.handleEventStreamLine(R"({"type":"challenge","challenge":{"id":"c4","challenger":{"id":"friend"},"destUser":{"id":"me"}}})");
			areEqual({ "c4" }, ids(client));
		}

		// Accepted (here or in a browser): its game starts with the same id.
		TEST_METHOD(EventLine_GameStartOfAChallenge_RemovesIt)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleEventStreamLine(challengeEvent("c1"));
			client.handleEventStreamLine(challengeEvent("c2"));
			client.handleEventStreamLine(R"({"type":"gameStart","game":{"gameId":"c1","fullId":"c1abcd"}})");
			client.handleEventStreamLine(simpleEvent("challengeDeclined", "c2"));
			Assert::IsTrue(client.incomingChallenges().isEmpty());
		}

		TEST_METHOD(TokenChange_ClearsTheChallenges)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleEventStreamLine(challengeEvent("c1"));
			client.setToken("another-account-token");
			Assert::IsTrue(client.incomingChallenges().isEmpty());
			Assert::IsFalse(client.eventStreamOpen(), L"setToken doesn't open it: main.cpp does");
			client.setToken({});
		}
	};

	// Against FakeLichess: real sockets, no Lichess.
	TEST_CLASS(LichessEventStreamTests)
	{
		static const inline QString Events = QStringLiteral("GET /api/stream/event");

		static void setUp(LichessClient& client, const FakeLichess& lichess)
		{
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setStreamTiming(5000, 100, 5000, 300);
			client.setToken("token");
		}

	public:
		TEST_METHOD(ChallengeArrives_ThenIsCanceled)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, challengeEvent("c1"));
				QTimer::singleShot(200, socket, [socket]() { FakeLichess::line(socket, simpleEvent("challengeCanceled", "c1")); });
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList received;
			QObject::connect(&client, &LichessClient::challengeReceived, [&](QString id) { received << id; });

			client.startEventStream();
			waitUntil([&] { return !received.isEmpty(); });
			areEqual({ "c1" }, ids(client));
			waitUntil([&] { return client.incomingChallenges().isEmpty(); });

			Assert::IsTrue(client.incomingChallenges().isEmpty());
			Assert::AreEqual(1, lichess.count(Events));
		}

		// After a reconnect Lichess sends all current challenges again: one is new to nobody, and one
		// canceled while we were away (its challengeCanceled missed) is gone.
		TEST_METHOD(Reconnect_ResentOnce_GoneOnesDropped)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, challengeEvent("c1"));
				if (lichess.count(Events) == 1) {
					FakeLichess::line(socket, challengeEvent("c2"));
					QTimer::singleShot(100, socket, [socket]() { socket->disconnectFromHost(); });
				}
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList received;
			QObject::connect(&client, &LichessClient::challengeReceived, [&](QString id) { received << id; });

			client.startEventStream();
			waitUntil([&] { return lichess.count(Events) == 2 && ids(client) == QStringList{ "c1" }; });

			areEqual({ "c1" }, ids(client));
			areEqual({ "c1", "c2" }, received);
		}

		// One event stream per token (Lichess closes the older one): waiting for our challenge's game
		// uses the open stream, and leaving a game doesn't close it.
		TEST_METHOD(WaitForGameStart_SharesTheStream)
		{
			FakeLichess lichess;
			QTcpSocket* events = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				FakeLichess::startStream(socket);
				if (path == "/api/stream/event")
					events = socket;
				else
					FakeLichess::line(socket, R"({"type":"gameFull","id":"g9","white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"","status":"started"}})");
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList started;
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString id, bool, QString, QString) { started << id; });

			client.startEventStream();
			waitUntil([&] { return events != nullptr; });
			client.waitForGameStart("g9", false);
			FakeLichess::line(events, R"({"type":"gameStart","game":{"gameId":"g9","fullId":"g9abcd"}})");
			waitUntil([&] { return !started.isEmpty(); });

			areEqual({ "g9" }, started);
			Assert::AreEqual(1, lichess.count(Events));
			client.stopStream();
			Assert::IsTrue(client.eventStreamOpen(), L"the account's stream, not the game's");
		}

		TEST_METHOD(Decline_SendsTheReason)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST") {
					FakeLichess::json(socket, R"({"ok":true})");
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, challengeEvent("c1"));
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList errors;
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { errors << message; });

			client.startEventStream();
			waitUntil([&] { return !client.incomingChallenges().isEmpty(); });
			client.declineChallenge("c1", "tooFast");
			Assert::IsTrue(client.incomingChallenges().isEmpty(), L"gone at once");
			waitUntil([&] { return lichess.requests.contains("POST /api/challenge/c1/decline"); });
			waitUntil([] { return false; }, 200);

			const int post = int(lichess.requests.indexOf("POST /api/challenge/c1/decline"));
			Assert::AreEqual(QString("reason=tooFast"), lichess.bodies.value(post));
			Assert::IsTrue(errors.isEmpty());
		}

		// LI-17: our own challenge withdrawn: challengeCanceled at once, before Lichess answers the POST (or never
		// does), and nothing of it waits on: a seek can start right away.
		TEST_METHOD(CancelChallenge_CanceledAtOnce)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "GET")
					FakeLichess::startStream(socket); // the event stream; the POSTs get no answer
			};
			LichessClient client;
			setUp(client, lichess);
			int canceled = 0;
			QObject::connect(&client, &LichessClient::challengeCanceled, [&] { ++canceled; });

			client.resumeOpenChallenge("c1", "https://lichess.org/c1");
			client.cancelChallenge("c1");
			Assert::AreEqual(1, canceled, L"at once");
			waitUntil([&] { return lichess.requests.contains("POST /api/challenge/c1/cancel"); });
			waitUntil([] { return false; }, 200);

			Assert::AreEqual(1, canceled, L"once");
			client.startSeek(600, 0, 0, true, "standard");
			Assert::IsTrue(client.seeking(), L"not waiting for its game: the seek starts");
			client.cancelSeek();
		}

		// Games started or ended elsewhere: Your games (LI-04) refreshed once for a burst of events.
		TEST_METHOD(GamesElsewhere_RefreshYourGamesOnce)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString& path) {
				if (path.startsWith("/api/account/playing")) {
					FakeLichess::json(socket, R"({"nowPlaying":[]})");
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, R"({"type":"gameStart","game":{"gameId":"g1"}})");
				FakeLichess::line(socket, R"({"type":"gameStart","game":{"gameId":"g2"}})");
				FakeLichess::line(socket, R"({"type":"gameFinish","game":{"gameId":"g3"}})");
			};
			LichessClient client;
			setUp(client, lichess);

			client.startEventStream();
			waitUntil([] { return false; }, 1200);

			Assert::AreEqual(1, lichess.count("GET /api/account/playing?nb=50"));
		}

		// BL-24: the event stream opens with a gameStart for every game going on. One already in Your games
		// isn't news: no refresh. A game not listed is (started elsewhere): one refresh. And the list stays
		// "loaded" while a refresh is in flight, so Home's Continue can decide on it.
		TEST_METHOD(GameStartOfAListedGame_NoRefresh)
		{
			FakeLichess lichess;
			QTcpSocket* events = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (path.startsWith("/api/account/playing")) {
					FakeLichess::json(socket, R"({"nowPlaying":[{"gameId":"g1","fullId":"g1abcdef","color":"white","isMyTurn":true,)"
					                          R"("speed":"rapid","variant":{"key":"standard"},"opponent":{"username":"Friend"}}]})");
					return;
				}
				FakeLichess::startStream(socket);
				events = socket;
				FakeLichess::line(socket, R"({"type":"gameStart","game":{"gameId":"g1","fullId":"g1abcdef"}})");
			};
			LichessClient client;
			setUp(client, lichess);
			Assert::IsFalse(client.ongoingGamesLoaded(), L"not before the first answer");

			client.refreshOngoingGames();
			waitUntil([&] { return !client.ongoingGamesLoading(); });
			Assert::IsTrue(client.ongoingGamesLoaded());
			Assert::IsTrue(client.isOngoingGame("g1"));
			Assert::AreEqual(1, lichess.count("GET /api/account/playing?nb=50"));

			client.startEventStream();
			waitUntil([&] { return events != nullptr; });
			waitUntil([] { return false; }, 800); // longer than the refresh's 500 ms
			Assert::AreEqual(1, lichess.count("GET /api/account/playing?nb=50"), L"g1 is listed: no refresh");

			FakeLichess::line(events, R"({"type":"gameStart","game":{"gameId":"g2","fullId":"g2abcdef"}})");
			waitUntil([&] { return client.ongoingGamesLoading(); });
			Assert::IsTrue(client.ongoingGamesLoaded(), L"still the last list while it refreshes");
			Assert::AreEqual(1, (int)client.ongoingGames().size());
			waitUntil([&] { return !client.ongoingGamesLoading(); });
			Assert::AreEqual(2, lichess.count("GET /api/account/playing?nb=50"), L"g2 started elsewhere: refreshed");
		}

		// Lichess refuses Accept: the failure is the challenge's, not a network error. A 400 (e.g. not
		// allowed): it stays listed, to decline. A 404: it's gone (canceled meanwhile), not a game to
		// stream as for a link.
		TEST_METHOD(AcceptRefused_ByReason)
		{
			for (int status : { 400, 404 }) {
				FakeLichess lichess;
				lichess.onRequest = [status](QTcpSocket* socket, const QString& method, const QString&) {
					if (method == "POST") {
						const QByteArray body = R"({"error":"Not allowed"})";
						socket->write("HTTP/1.1 " + QByteArray::number(status) + " Refused\r\nContent-Type: application/json\r\nContent-Length: "
						              + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
						socket->disconnectFromHost();
						return;
					}
					FakeLichess::startStream(socket);
					FakeLichess::line(socket, challengeEvent("c1"));
				};
				LichessClient client;
				setUp(client, lichess);
				QStringList events;
				QObject::connect(&client, &LichessClient::challengeAcceptFailed, [&](QString id, QString message) { events << "failed " + id + ": " + message; });
				QObject::connect(&client, &LichessClient::networkError, [&](QString message) { events << "error " + message; });

				client.startEventStream();
				waitUntil([&] { return !client.incomingChallenges().isEmpty(); });
				client.acceptChallenge("c1");
				Assert::IsFalse(client.incomingChallenges().isEmpty(), L"listed until Lichess answers");
				waitUntil([&] { return !events.isEmpty(); });
				waitUntil([] { return false; }, 200);

				Assert::AreEqual(1, int(events.size()));
				Assert::IsTrue(events[0].startsWith("failed c1: "), events[0].toStdWString().c_str());
				Assert::AreEqual(status == 404 ? 0 : 1, int(client.incomingChallenges().size()));
				Assert::AreEqual(0, lichess.count("GET /api/board/game/stream/c1"), L"no game to stream");
			}
		}

		// Accepted, and Lichess's gameStart beats the answer to the POST: it's our game, not one
		// started elsewhere (no refresh of Your games), and it leaves the list.
		TEST_METHOD(Accept_GameStartBeforeTheAnswer_NotElsewhere)
		{
			FakeLichess lichess;
			QTcpSocket* events = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString& method, const QString& path) {
				if (method == "POST") {
					FakeLichess::line(events, R"({"type":"gameStart","game":{"gameId":"c1","fullId":"c1abcdef"}})");
					QTimer::singleShot(300, socket, [socket]() { FakeLichess::json(socket, R"({"ok":true})"); });
					return;
				}
				if (path.startsWith("/api/account/playing")) {
					FakeLichess::json(socket, R"({"nowPlaying":[]})");
					return;
				}
				FakeLichess::startStream(socket);
				if (path == "/api/stream/event") {
					events = socket;
					FakeLichess::line(socket, challengeEvent("c1"));
				} else {
					FakeLichess::line(socket, R"({"type":"gameFull","id":"c1","white":{"id":"friend"},"black":{"id":"me"},"state":{"moves":"","status":"started"}})");
				}
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList started;
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString id, bool, QString, QString) { started << id; });

			client.startEventStream();
			waitUntil([&] { return !client.incomingChallenges().isEmpty(); });
			client.acceptChallenge("c1");
			waitUntil([&] { return !started.isEmpty(); });
			waitUntil([] { return false; }, 800); // longer than the refresh's 500 ms

			areEqual({ "c1" }, started);
			Assert::IsTrue(client.incomingChallenges().isEmpty());
			Assert::AreEqual(0, lichess.count("GET /api/account/playing?nb=50"));
		}

		// Lichess refuses the event stream with something else than a 401 (429: too many): asked again
		// later, not given up for the session.
		TEST_METHOD(EventStreamRefused_TriedAgainLater)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				if (lichess.count(Events) == 1) {
					FakeLichess::answer(socket, 429, "Too Many Requests");
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, challengeEvent("c1"));
			};
			LichessClient client;
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setStreamTiming(5000, 100, 5000, 300, 300);
			client.setToken("token");

			client.startEventStream();
			waitUntil([&] { return !client.incomingChallenges().isEmpty(); });

			Assert::AreEqual(2, lichess.count(Events));
			areEqual({ "c1" }, ids(client));
		}

		// Another profile's account: its stream goes; main.cpp opens one for the new token.
		TEST_METHOD(TokenChange_ClosesTheStream)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, challengeEvent("c1"));
			};
			LichessClient client;
			setUp(client, lichess);

			client.startEventStream();
			waitUntil([&] { return !client.incomingChallenges().isEmpty(); });
			client.setToken("another-token");
			Assert::IsFalse(client.eventStreamOpen());
			Assert::IsTrue(client.incomingChallenges().isEmpty());
			client.startEventStream();
			waitUntil([&] { return lichess.count(Events) == 2; });
			Assert::AreEqual(2, lichess.count(Events));
		}
	};
	// LI-01A stage 2: the variant and, for a Chess960 rematch, the start position in the challenges sent.
	TEST_CLASS(LichessChess960ChallengeTests)
	{
		static constexpr const char* Start960 = "bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1";

		// The body of the first request made as `request`, once it has come.
		static QUrlQuery bodyOf(const FakeLichess& lichess, const QString& request)
		{
			waitUntil([&] { return lichess.requests.contains(request); });
			return QUrlQuery(lichess.bodies.value(int(lichess.requests.indexOf(request))));
		}

		static void setUp(LichessClient& client, FakeLichess& lichess)
		{
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) { FakeLichess::startStream(socket); };
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setToken("token");
		}

		// A finished game, as its stream's gameFull tells it: the rematch's settings.
		static void playedGame(LichessClient& client, const QByteArray& variantAndFen, const char* opponent)
		{
			client.handleGameStreamLine(QByteArray(R"({"type":"gameFull","id":"g1",)") + variantAndFen
				+ R"(,"clock":{"initial":600000,"increment":5000},"white":{"id":"me","name":"Me"},"black":)" + opponent
				+ R"(,"state":{"moves":"","status":"resign","winner":"white"}})");
		}

		// LI-37: a server that takes a challenge to a player without a clock: answered at once, its game there once
		// accepted. log: what the client said.
		struct NoClockChallenge
		{
			FakeLichess lichess;
			LichessClient client;
			QPointer<QTcpSocket> events;
			bool accepted = false;
			QStringList log;

			NoClockChallenge()
			{
				lichess.onRequest = [this](QTcpSocket* socket, const QString& method, const QString& path) {
					if (path == "/api/stream/event") {
						FakeLichess::startStream(socket);
						events = socket;
					} else if (method == "POST" && path == "/api/challenge/friend") {
						FakeLichess::json(socket, R"({"id":"sent0001","status":"created"})");
					} else if (path == "/api/board/game/stream/sent0001" && accepted) {
						FakeLichess::startStream(socket);
						FakeLichess::line(socket, R"({"type":"gameFull","id":"sent0001","white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"","status":"started"}})");
					} else if (path.startsWith("/api/account/playing")) {
						FakeLichess::json(socket, R"({"nowPlaying":[]})");
					} else {
						FakeLichess::answer(socket, 404, "Not Found");
					}
				};
				client.setUsername("me");
				client.setBaseUrl(lichess.url());
				client.setToken("token");
				QObject::connect(&client, &LichessClient::directChallengeSent, [this](QString id) { log << "sent " + id; });
				QObject::connect(&client, &LichessClient::directChallengeLeft, [this](QString name) { log << "left " + name; });
				QObject::connect(&client, &LichessClient::challengeDeclined, [this](QString name) { log << "declined " + name; });
				QObject::connect(&client, &LichessClient::challengeCanceled, [this] { log << "canceled"; });
				QObject::connect(&client, &LichessClient::networkError, [this](QString message) { log << "error " + message; });
				QObject::connect(&client, &LichessClient::gameStarted, [this](QString id) { log << "started " + id; });
			}
		};

	public:
		TEST_METHOD(ChallengePlayer_Chess960_VariantNoFen)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.challengePlayer("friend", 600, 5, 0, "white", "chess960");

			const QUrlQuery body = bodyOf(lichess, "POST /api/challenge/friend");
			Assert::AreEqual(QString("chess960"), body.queryItemValue("variant"));
			Assert::IsFalse(body.hasQueryItem("fen"), L"a new challenge: Lichess picks the position");
			Assert::AreEqual(QString("false"), body.queryItemValue("rated"));
		}

		// LI-37: a challenge without a clock (Unlimited, days per move) is waited for as one with a clock: its game
		// opens on its gameStart.
		TEST_METHOD(ChallengePlayer_NoClock_GameStartsWhenAccepted)
		{
			for (const int days : { 0, 3 }) {
				NoClockChallenge t;
				t.client.challengePlayer("friend", 0, 0, days, "white");
				waitUntil([&] { return !t.log.isEmpty() && t.events; });
				areEqual({ "sent sent0001" }, t.log);
				Assert::IsTrue(t.client.directChallengeStays());
				Assert::IsFalse(bodyOf(t.lichess, "POST /api/challenge/friend").hasQueryItem("keepAliveStream"));

				t.accepted = true;
				FakeLichess::line(t.events, R"({"type":"gameStart","game":{"gameId":"sent0001"}})");
				waitUntil([&] { return t.log.size() > 1; });
				areEqual({ "sent sent0001", "started sent0001" }, t.log);
			}
		}

		TEST_METHOD(Rematch_NoClock_GameStartsWhenAccepted)
		{
			NoClockChallenge t;
			t.client.handleGameStreamLine(R"({"type":"gameFull","id":"g1","white":{"id":"me","name":"Me"},"black":{"id":"friend","name":"Friend"},
				"state":{"moves":"","status":"resign","winner":"white"}})");
			t.log.clear();
			t.client.createRematch();
			waitUntil([&] { return !t.log.isEmpty() && t.events; });
			t.accepted = true;
			FakeLichess::line(t.events, R"({"type":"gameStart","game":{"gameId":"sent0001"}})");
			waitUntil([&] { return t.log.size() > 1; });
			areEqual({ "sent sent0001", "started sent0001" }, t.log);
		}

		// Only the event stream says it was declined; another challenge's event is not ours.
		TEST_METHOD(ChallengePlayer_NoClock_DeclinedOrCanceled)
		{
			for (const QString type : { "challengeDeclined", "challengeCanceled" }) {
				NoClockChallenge t;
				t.client.challengePlayer("friend", 0, 0, 0, "white");
				waitUntil([&] { return !t.log.isEmpty() && t.events; });
				t.client.handleEventStreamLine(simpleEvent(type.toLatin1(), "other001"));
				Assert::AreEqual(1, (int)t.log.size());
				t.client.handleEventStreamLine(simpleEvent(type.toLatin1(), "sent0001"));
				t.client.handleEventStreamLine(simpleEvent(type.toLatin1(), "sent0001"));
				areEqual({ "sent sent0001", type == "challengeDeclined" ? "declined friend" : "canceled" }, t.log);
			}
		}

		// "Don't wait": not withdrawn; accepted later, its game is only listed.
		TEST_METHOD(LeaveDirectChallenge_NotWithdrawn_GameOnlyListed)
		{
			NoClockChallenge t;
			t.client.challengePlayer("friend", 0, 0, 0, "white");
			waitUntil([&] { return !t.log.isEmpty() && t.events; });
			t.client.leaveDirectChallenge();
			t.client.leaveDirectChallenge();
			areEqual({ "sent sent0001", "left friend" }, t.log);

			const int before = t.lichess.count("GET /api/account/playing?nb=50");
			t.accepted = true;
			FakeLichess::line(t.events, R"({"type":"gameStart","game":{"gameId":"sent0001"}})");
			waitUntil([&] { return t.lichess.count("GET /api/account/playing?nb=50") > before; });
			Assert::AreEqual(before + 1, t.lichess.count("GET /api/account/playing?nb=50"), L"Your games");
			areEqual({ "sent sent0001", "left friend" }, t.log);
			Assert::AreEqual(0, t.lichess.count("POST /api/challenge/sent0001/cancel"));
		}

		// LI-36: the app closes while a challenge with a clock waits: cancelled on Lichess, from aboutToQuit as in
		// the app (its event loop has ended by then). answered: the server answers the cancel, or never does.
		TEST_METHOD(Quit_WithdrawsTheWaitingChallenge)
		{
			for (const bool answered : { true, false }) {
				FakeLichess lichess;
				LichessClient client;
				setUp(client, lichess);
				lichess.onRequest = [answered](QTcpSocket* socket, const QString&, const QString& path) {
					if (path == "/api/challenge/friend") {
						FakeLichess::startStream(socket);
						FakeLichess::line(socket, R"({"id":"sent0001","status":"created"})");
					} else if (path == "/api/stream/event") {
						FakeLichess::startStream(socket);
					} else if (!path.endsWith("/cancel")) {
						FakeLichess::answer(socket, 404, "Not Found");
					} else if (answered) {
						FakeLichess::json(socket, R"({"ok":true})");
					}
				};
				bool sent = false;
				QObject::connect(&client, &LichessClient::directChallengeSent, [&] { sent = true; });
				client.challengePlayer("friend", 600, 5, 0, "white");
				waitUntil([&] { return sent; });
				Assert::IsTrue(sent);

				qint64 tookMs = -1;
				QObject::connect(qApp, &QCoreApplication::aboutToQuit, &client, [&] {
					QElapsedTimer timer;
					timer.start();
					client.withdrawChallengeOnQuit(answered ? 5000 : 300);
					tookMs = timer.elapsed();
				});
				QTimer::singleShot(0, qApp, &QCoreApplication::quit);
				QCoreApplication::exec();

				Assert::AreEqual(1, lichess.count("POST /api/challenge/sent0001/cancel"));
				Assert::IsTrue(0 <= tookMs && tookMs < 4000, L"until the answer, or the time given");
				client.withdrawChallengeOnQuit();
				Assert::AreEqual(1, lichess.count("POST /api/challenge/sent0001/cancel"), L"nothing waits any more");
			}
		}

		// One without a clock stays on Lichess (LI-37), and so does an open link (resumed at the next start).
		TEST_METHOD(Quit_LeavesTheOthersOnLichess)
		{
			NoClockChallenge t;
			t.client.challengePlayer("friend", 0, 0, 3, "white");
			waitUntil([&] { return !t.log.isEmpty(); });
			t.client.withdrawChallengeOnQuit();
			t.client.stopStream();
			t.client.resumeOpenChallenge("open0001", "https://lichess.org/open0001");
			t.client.withdrawChallengeOnQuit();
			waitUntil([] { return false; }, 200);
			for (const QString& request : t.lichess.requests)
				Assert::IsFalse(request.endsWith("/cancel"));
		}

		TEST_METHOD(ChallengePlayer_DefaultIsStandard)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.challengePlayer("friend", 600, 5, 0, "white");

			Assert::AreEqual(QString("standard"), bodyOf(lichess, "POST /api/challenge/friend").queryItemValue("variant"));
		}

		// The owner's choice: a Chess960 rematch is the same position, colours swapped.
		TEST_METHOD(Rematch_Chess960_NamedOpponent_SamePosition)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedGame(client, QByteArray(R"("variant":{"key":"chess960"},"initialFen":")") + Start960 + "\"",
			           R"({"id":"friend","name":"Friend"})");
			Assert::IsTrue(client.canRematch());

			client.createRematch();

			const QUrlQuery body = bodyOf(lichess, "POST /api/challenge/friend");
			Assert::AreEqual(QString("chess960"), body.queryItemValue("variant"));
			Assert::AreEqual(QString(Start960), body.queryItemValue("fen", QUrl::FullyDecoded));
			Assert::AreEqual(QString("black"), body.queryItemValue("color"));
		}

		TEST_METHOD(Rematch_Chess960_Anonymous_OpenChallengeSamePosition)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedGame(client, QByteArray(R"("variant":{"key":"chess960"},"initialFen":")") + Start960 + "\"", "{}");

			client.createRematch();

			const QUrlQuery body = bodyOf(lichess, "POST /api/challenge/open");
			Assert::AreEqual(QString("chess960"), body.queryItemValue("variant"));
			Assert::AreEqual(QString(Start960), body.queryItemValue("fen", QUrl::FullyDecoded));
		}

		TEST_METHOD(Rematch_Standard_NoFen)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedGame(client, R"("variant":{"key":"standard"},"initialFen":"startpos")", R"({"id":"friend","name":"Friend"})");

			client.createRematch();

			const QUrlQuery body = bodyOf(lichess, "POST /api/challenge/friend");
			Assert::AreEqual(QString("standard"), body.queryItemValue("variant"));
			Assert::IsFalse(body.hasQueryItem("fen"));
			Assert::AreEqual(QString("false"), body.queryItemValue("rated"), L"a casual game's rematch");
		}
	};

	// LI-27: Casual or Rated in the challenges sent: rated only with a clock or days, never with a position.
	TEST_CLASS(LichessRatedChallengeTests)
	{
		static constexpr const char* Start960 = "bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1";

		static QString ratedOf(const FakeLichess& lichess, const QString& request)
		{
			waitUntil([&] { return lichess.requests.contains(request); });
			return QUrlQuery(lichess.bodies.value(int(lichess.requests.indexOf(request)))).queryItemValue("rated");
		}

		static void setUp(LichessClient& client, FakeLichess& lichess)
		{
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) { FakeLichess::startStream(socket); };
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setToken("token");
		}

		// A finished rated game against `opponent` ("{}": anonymous, a link's).
		static void playedRatedGame(LichessClient& client, const QByteArray& variantAndFen, const char* opponent)
		{
			client.handleGameStreamLine(QByteArray(R"({"type":"gameFull","id":"g1","rated":true,)") + variantAndFen
				+ R"(,"clock":{"initial":600000,"increment":5000},"white":{"id":"me","name":"Me"},"black":)" + opponent
				+ R"(,"state":{"moves":"","status":"resign","winner":"white"}})");
		}

	public:
		TEST_METHOD(OpenChallenge_CasualByDefault)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.createOpenChallenge(10, 5, "random", "standard");

			Assert::AreEqual(QString("false"), ratedOf(lichess, "POST /api/challenge/open"));
		}

		TEST_METHOD(OpenChallenge_RatedWithAClock)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.createOpenChallenge(10, 5, "random", "standard", 0, true);

			Assert::AreEqual(QString("true"), ratedOf(lichess, "POST /api/challenge/open"));
		}

		TEST_METHOD(OpenChallenge_RatedCorrespondence)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.createOpenChallenge(0, 0, "white", "chess960", 3, true);

			Assert::AreEqual(QString("true"), ratedOf(lichess, "POST /api/challenge/open"));
		}

		TEST_METHOD(OpenChallenge_Unlimited_Casual)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.createOpenChallenge(0, 0, "random", "standard", 0, true);

			Assert::AreEqual(QString("false"), ratedOf(lichess, "POST /api/challenge/open"), L"no clock: casual");
		}

		TEST_METHOD(ChallengePlayer_Rated)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);

			client.challengePlayer("friend", 300, 3, 0, "black", "standard", true);

			Assert::AreEqual(QString("true"), ratedOf(lichess, "POST /api/challenge/friend"));
		}

		TEST_METHOD(Rematch_RatedGame_Rated)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedRatedGame(client, R"("variant":{"key":"standard"},"initialFen":"startpos")", R"({"id":"friend","name":"Friend"})");

			client.createRematch();

			Assert::AreEqual(QString("true"), ratedOf(lichess, "POST /api/challenge/friend"));
		}

		TEST_METHOD(Rematch_RatedLinkGame_Rated)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedRatedGame(client, R"("variant":{"key":"standard"},"initialFen":"startpos")", "{}");

			client.createRematch();

			Assert::AreEqual(QString("true"), ratedOf(lichess, "POST /api/challenge/open"));
		}

		TEST_METHOD(Rematch_RatedChess960_CasualWithItsPosition)
		{
			FakeLichess lichess;
			LichessClient client;
			setUp(client, lichess);
			playedRatedGame(client, QByteArray(R"("variant":{"key":"chess960"},"initialFen":")") + Start960 + "\"",
			                R"({"id":"friend","name":"Friend"})");

			client.createRematch();

			Assert::AreEqual(QString("false"), ratedOf(lichess, "POST /api/challenge/friend"), L"a fen is casual only");
		}
	};
}
