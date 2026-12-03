#include <QJsonObject>
#include <QTemporaryDir>
#include <CppUnitTest.h>
#include "OnlineHub.h"
#include "OnlineProviderPlugin.h"
#include "OnlineServer.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// LI-18: OnlineHub takes the online servers' plugins: one client each, the first by "order" the current one;
// a plugin of another coreVersion, without an id, or with an id already there is skipped.
namespace ChessQtTests
{
	// A server that is only its id: nothing here goes to the network.
	class FakeServer : public OnlineServer
	{
	public:
		explicit FakeServer(const QString& id) : _id(id) {}
		QString id() const override { return _id; }
		QString name() const override { return _id.toUpper(); }
		QString apiUrl() const override { return QStringLiteral("http://127.0.0.1:1"); }
		QString assetUrl() const override { return apiUrl(); }
		QString webUrl() const override { return apiUrl(); }
		QString gameUrl(const QString& gameId, const QString&) const override { return webUrl() + '/' + gameId; }
		QString gameIdFromUrl(const QString&) const override { return {}; }
		QString colorFromUrl(const QString&) const override { return {}; }
		OnlineTraits traits() const override { return OnlineTraits(); }
		bool canPlay(const QString&, const QString&, const QString&) const override { return true; }
		QString seekRateLimitMessage() const override { return {}; }
		OnlineAuth* createAuth(QObject*) const override { return nullptr; }

	private:
		QString _id;
	};

	class FakePlugin : public OnlineProviderPlugin
	{
	public:
		explicit FakePlugin(const QString& id) : _id(id) {}
		OnlineServer* createServer(const QString&) const override { return new FakeServer(_id); }

	private:
		QString _id;
	};

	// LI-18 step 5b: a server whose address is the player's (as rookrelay's): made for an address.
	class AddressServer : public FakeServer
	{
	public:
		explicit AddressServer(const QString& address)
			: FakeServer(QStringLiteral("addr")), _address(address.isEmpty() ? QStringLiteral("http://127.0.0.1:3000") : address) {}
		QString apiUrl() const override { return _address; }
		OnlineTraits traits() const override { return OnlineTraits().setServerAddress(true); }

	private:
		QString _address;
	};

	class AddressPlugin : public OnlineProviderPlugin
	{
	public:
		OnlineServer* createServer(const QString& address) const override { return new AddressServer(address); }
	};

	static QJsonObject metadata(const QString& id, int order = 10, int coreVersion = OnlineHub::CoreVersion)
	{
		return QJsonObject{ { "id", id }, { "name", id.toUpper() }, { "order", order }, { "coreVersion", coreVersion } };
	}

	TEST_CLASS(OnlineHubTests)
	{
	public:
		TEST_METHOD(NoPlugin_NothingAvailable)
		{
			OnlineHub hub;
			Assert::IsFalse(hub.available());
			Assert::IsNull(hub.current());
			Assert::IsNull(hub.client("lichess"));
			Assert::AreEqual(0, (int)hub.providers().size());
		}

		TEST_METHOD(Plugin_ItsClientIsCurrent)
		{
			OnlineHub hub;
			FakePlugin plugin("alpha");
			int changes = 0;
			QObject::connect(&hub, &OnlineHub::currentChanged, [&]() { ++changes; });
			Assert::IsTrue(hub.addPlugin(&plugin, metadata("alpha")));
			Assert::IsTrue(hub.available());
			Assert::IsNotNull(hub.current());
			Assert::IsTrue(hub.current() == hub.client("alpha"));
			Assert::AreEqual(QString("alpha"), hub.current()->server().id());
			Assert::AreEqual(1, changes);
			const QVariantMap provider = hub.providers().first().toMap();
			Assert::AreEqual(QString("alpha"), provider.value("id").toString());
			Assert::AreEqual(QString("ALPHA"), provider.value("name").toString());
		}

		TEST_METHOD(OtherCoreVersion_Skipped)
		{
			OnlineHub hub;
			FakePlugin plugin("alpha");
			Assert::IsFalse(hub.addPlugin(&plugin, metadata("alpha", 10, OnlineHub::CoreVersion + 1)));
			Assert::IsFalse(hub.available());
		}

		TEST_METHOD(SameIdTwice_SecondSkipped)
		{
			OnlineHub hub;
			FakePlugin first("alpha"), second("alpha");
			Assert::IsTrue(hub.addPlugin(&first, metadata("alpha")));
			OnlineClient* const client = hub.current();
			Assert::IsFalse(hub.addPlugin(&second, metadata("alpha", 1)));
			Assert::AreEqual(1, (int)hub.clients().size());
			Assert::IsTrue(client == hub.current(), L"the first stays");
		}

		TEST_METHOD(NoId_Skipped)
		{
			OnlineHub hub;
			FakePlugin plugin("alpha");
			Assert::IsFalse(hub.addPlugin(&plugin, metadata("")));
			Assert::IsFalse(hub.available());
		}

		// The hub finds a client by the JSON's id, the app by its server's id(): a plugin where they differ is skipped.
		TEST_METHOD(ServerIdNotTheJsonId_Skipped)
		{
			OnlineHub hub;
			FakePlugin plugin("alpha");
			Assert::IsFalse(hub.addPlugin(&plugin, metadata("beta")));
			Assert::IsFalse(hub.available());
		}

		// The id keys accounts, statistics and kept games' ids: lowercase letters and digits, never a local kind.
		TEST_METHOD(IdNotAWordOrReserved_Skipped)
		{
			OnlineHub hub;
			for (const QString id : { "guest", "user", "computer", "online", "earlier", "Alpha", "al-pha", "a:b" }) {
				FakePlugin plugin(id);
				Assert::IsFalse(hub.addPlugin(&plugin, metadata(id)), reinterpret_cast<const wchar_t*>(id.utf16()));
			}
			Assert::IsFalse(hub.available());
			FakePlugin plugin("rookrelay2");
			Assert::IsTrue(hub.addPlugin(&plugin, metadata("rookrelay2")));
		}

		// The current server is the first by its plugin's order, whichever was loaded first.
		TEST_METHOD(Order_LowestIsCurrent)
		{
			OnlineHub hub;
			FakePlugin later("beta"), first("alpha");
			Assert::IsTrue(hub.addPlugin(&later, metadata("beta", 20)));
			Assert::IsTrue(hub.addPlugin(&first, metadata("alpha", 10)));
			Assert::AreEqual(QString("alpha"), hub.current()->server().id());
			Assert::AreEqual(2, (int)hub.clients().size());
			Assert::AreEqual(QString("beta"), hub.providers().at(1).toMap().value("id").toString());
		}

		// LI-18 step 5b: the Online page's switch: another loaded server becomes current; an id not loaded changes
		// nothing; "" is the first again.
		TEST_METHOD(SetCurrent_ChoosesTheServer)
		{
			OnlineHub hub;
			FakePlugin alpha("alpha"), beta("beta");
			hub.addPlugin(&alpha, metadata("alpha", 10));
			hub.addPlugin(&beta, metadata("beta", 20));
			int changes = 0;
			QObject::connect(&hub, &OnlineHub::currentChanged, [&]() { ++changes; });
			hub.setCurrent("beta");
			Assert::AreEqual(QString("beta"), hub.current()->server().id());
			Assert::AreEqual(1, changes);
			hub.setCurrent("gamma");
			Assert::AreEqual(QString("alpha"), hub.current()->server().id(), L"not loaded: the first");
			Assert::AreEqual(2, changes);
			hub.setCurrent("");
			Assert::AreEqual(QString("alpha"), hub.current()->server().id());
			Assert::AreEqual(2, changes);
		}

		// LI-18 step 5b: a server at the account's address: the same client, another server object (its own
		// address); not one that isn't an address; a server whose address is fixed doesn't move.
		TEST_METHOD(SetAddress_TheClientPlaysThere)
		{
			OnlineHub hub;
			AddressPlugin plugin;
			FakePlugin fixed("alpha");
			hub.addPlugin(&plugin, metadata("addr", 20));
			hub.addPlugin(&fixed, metadata("alpha", 10));
			OnlineClient* const client = hub.client("addr");
			Assert::AreEqual(QString("http://127.0.0.1:3000"), client->server().apiUrl(), L"the plugin's default");
			int changes = 0;
			QObject::connect(client, &OnlineClient::serverChanged, [&]() { ++changes; });

			hub.setAddress("addr", "192.168.1.20:3000");
			Assert::IsTrue(client == hub.client("addr"), L"the same client");
			Assert::AreEqual(QString("http://192.168.1.20:3000"), client->server().apiUrl());
			Assert::AreEqual(1, changes);
			hub.setAddress("addr", "http://192.168.1.20:3000/");
			Assert::AreEqual(1, changes, L"the same address: nothing changes");
			hub.setAddress("addr", "");
			Assert::AreEqual(QString("http://127.0.0.1:3000"), client->server().apiUrl(), L"no account: the default");
			Assert::AreEqual(2, changes);

			Assert::IsNull(hub.createServer("addr", "ftp://x").get());
			Assert::IsNull(hub.createServer("missing", "").get());
			Assert::AreEqual(QString("http://10.0.0.1:3000"), hub.createServer("addr", "10.0.0.1:3000")->apiUrl());

			const OnlineServer* before = hub.client("alpha")->serverObject();
			hub.setAddress("alpha", "http://10.0.0.1");
			Assert::IsTrue(before == hub.client("alpha")->serverObject(), L"a fixed address stays");
		}

		// LI-21: every client's challenges and unfinished games together, by the servers' order, each row with its
		// server's id and name; a new challenge is told with its server; Refresh goes to every client.
		TEST_METHOD(EveryServersChallengesAndGames)
		{
			OnlineHub hub;
			FakePlugin alpha("alpha"), beta("beta");
			hub.addPlugin(&beta, metadata("beta", 20));
			hub.addPlugin(&alpha, metadata("alpha", 10));
			int gamesChanges = 0, challengesChanges = 0;
			QStringList received;
			QObject::connect(&hub, &OnlineHub::ongoingGamesChanged, [&]() { ++gamesChanges; });
			QObject::connect(&hub, &OnlineHub::incomingChallengesChanged, [&]() { ++challengesChanges; });
			QObject::connect(&hub, &OnlineHub::challengeReceived, [&](const QString& server, const QString& id) {
				received.append(server + '/' + id);
			});
			Assert::AreEqual(0, (int)hub.ongoingGames().size());
			Assert::AreEqual(0, (int)hub.incomingChallenges().size());

			hub.client("beta")->setOngoingGames({ QVariantMap{ { "gameId", "b1" } }, QVariantMap{ { "gameId", "b2" } } });
			hub.client("alpha")->setOngoingGames({ QVariantMap{ { "gameId", "a1" } } });
			Assert::AreEqual(2, gamesChanges);
			const QVariantList games = hub.ongoingGames();
			Assert::AreEqual(3, (int)games.size());
			QStringList rows;
			for (const QVariant& game : games)
				rows.append(game.toMap().value("server").toString() + '/' + game.toMap().value("gameId").toString()
				            + '/' + game.toMap().value("serverName").toString());
			Assert::AreEqual(QString("alpha/a1/ALPHA,beta/b1/BETA,beta/b2/BETA"), rows.join(','), L"by the servers' order");

			const QByteArray challenge = R"({"type":"challenge","challenge":{"id":"c1","direction":"in","status":"created",
				"challenger":{"id":"friend","name":"Friend"},"timeControl":{"type":"unlimited"},"variant":{"key":"standard"},
				"color":"random","speed":"correspondence"}})";
			hub.client("beta")->handleEventStreamLine(QByteArray(challenge).replace('\n', ' '));
			Assert::AreEqual(1, challengesChanges);
			Assert::AreEqual(QString("beta/c1"), received.join(','), L"told with its server");
			const QVariantMap row = hub.incomingChallenges().first().toMap();
			Assert::AreEqual(QString("c1"), row.value("id").toString());
			Assert::AreEqual(QString("beta"), row.value("server").toString());
			Assert::AreEqual(QString("Friend"), row.value("challengerName").toString(), L"the client's row as it is");
			Assert::AreEqual(0, (int)hub.client("alpha")->incomingChallenges().size(), L"the other client has none");
			Assert::AreEqual(QString("alpha"), hub.current()->server().id(), L"the current server stays");

			hub.client("alpha")->setOngoingGames({});
			Assert::AreEqual(2, (int)hub.ongoingGames().size());
			Assert::IsFalse(hub.ongoingGamesLoading());
			Assert::AreEqual(0, (int)hub.ongoingGamesErrors().size());
			hub.refreshOngoingGames(); // no token anywhere: nothing asked
			Assert::IsFalse(hub.ongoingGamesLoading());
		}

		// A folder without plugins (the app shipped without them): no server, no failure.
		TEST_METHOD(LoadPlugins_EmptyFolder_None)
		{
			QTemporaryDir dir;
			OnlineHub hub;
			Assert::AreEqual(0, hub.loadPlugins(dir.path()));
			Assert::AreEqual(0, hub.loadPlugins(dir.path() + "/missing"));
			Assert::IsFalse(hub.available());
		}
	};
}
