#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <CppUnitTest.h>
#include <memory>
#include "broadcastserver.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-22: the broadcast's web server, asked with plain sockets: its addresses, what it refuses, the live updates.
namespace ChessQtTests
{
	TEST_CLASS(BroadcastServerTests)
	{
		QJsonObject _game{ { "onBoard", true }, { "white", "Alice" }, { "black", "Bob" }, { "fen", "fen-1" }, { "pgn", "pgn-1" },
		                   { "clock", QJsonObject{ { "whiteMs", 5000 }, { "running", "white" } } } };

		static bool waitUntil(const std::function<bool()>& done, int ms = 3000)
		{
			QEventLoop loop;
			QTimer poll, end;
			QObject::connect(&poll, &QTimer::timeout, [&] { if (done()) loop.quit(); });
			end.setSingleShot(true);
			QObject::connect(&end, &QTimer::timeout, &loop, &QEventLoop::quit);
			poll.start(5);
			end.start(ms);
			loop.exec();
			return done();
		}

		std::unique_ptr<BroadcastServer> started(bool network = false)
		{
			auto server = std::make_unique<BroadcastServer>([this] { return _game; });
			server->setPort(0);
			server->setLoopbackOnly();
			server->setNetwork(network);
			server->setEnabled(true);
			waitUntil([&] { return !server->url().isEmpty() || !server->error().isEmpty(); });
			return server;
		}
		static quint16 portOf(const BroadcastServer& server) { return quint16(QUrl(server.url()).port()); }

		static std::unique_ptr<QTcpSocket> sent(const BroadcastServer& server, const QByteArray& request)
		{
			auto socket = std::make_unique<QTcpSocket>();
			socket->connectToHost(QHostAddress::LocalHost, portOf(server));
			socket->write(request);
			return socket;
		}
		// The whole answer, until the server closes.
		static QString answer(const BroadcastServer& server, const QByteArray& request)
		{
			const auto socket = sent(server, request);
			waitUntil([&] { return socket->state() == QAbstractSocket::UnconnectedState; });
			return QString::fromUtf8(socket->readAll());
		}
		static QByteArray get(const QByteArray& path, const QByteArray& host = "127.0.0.1")
		{
			return "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\n\r\n";
		}
		static bool refused(quint16 port)
		{
			QTcpSocket socket;
			socket.connectToHost(QHostAddress::LocalHost, port);
			waitUntil([&] { return socket.state() == QAbstractSocket::ConnectedState || socket.error() != QAbstractSocket::UnknownSocketError; }, 5000);
			return socket.state() != QAbstractSocket::ConnectedState;
		}

	public:
		TEST_METHOD(OffAtFirst_AndOffAgain)
		{
			BroadcastServer off([this] { return _game; });
			waitUntil([] { return false; }, 50);
			Assert::AreEqual(QString(), off.url());

			const auto server = started();
			const quint16 port = portOf(*server);
			Assert::IsFalse(refused(port));
			server->setEnabled(false);
			Assert::AreEqual(QString(), server->url());
			Assert::IsTrue(refused(port));
		}

		TEST_METHOD(Addresses)
		{
			const auto server = started();
			Assert::IsTrue(server->url().startsWith("http://127.0.0.1:"));
			Assert::IsTrue(answer(*server, get("/")).contains("<script src=\"viewer.js\""));
			Assert::IsTrue(answer(*server, get("/viewer.js")).contains("EventSource"));
			Assert::IsTrue(answer(*server, get("/viewer.css")).contains("text/css"));
			Assert::IsTrue(answer(*server, get("/fen")).endsWith("\r\n\r\nfen-1\n"));
			Assert::IsTrue(answer(*server, get("/pgn?x=1")).endsWith("\r\n\r\npgn-1\n"));
			const QString game = answer(*server, get("/api/game"));
			Assert::AreEqual(QStringLiteral("Alice"),
				QJsonDocument::fromJson(game.section("\r\n\r\n", 1).toUtf8()).object().value("white").toString());
		}

		TEST_METHOD(Refused)
		{
			const auto server = started();
			for (const char* path : { "/nothing", "/../secret", "/piece/wX.svg", "/piece/xK.svg", "/piece/../n.svg", "/broadcast/viewer.html", "//" })
				Assert::IsTrue(answer(*server, get(path)).startsWith("HTTP/1.1 404 "), QString(path).toStdWString().c_str());
			Assert::IsTrue(answer(*server, "POST /fen HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 405 "));
			Assert::IsTrue(answer(*server, "nonsense\r\n\r\n").startsWith("HTTP/1.1 400 "));
			// DNS rebinding: a page elsewhere whose own name leads here.
			Assert::IsTrue(answer(*server, get("/fen", "evil.example:8064")).startsWith("HTTP/1.1 403 "));
			Assert::IsTrue(answer(*server, "GET /fen HTTP/1.1\r\n\r\n").startsWith("HTTP/1.1 403 "));
			Assert::IsTrue(answer(*server, get("/fen", "localhost:8064")).startsWith("HTTP/1.1 200 "));
			Assert::AreEqual(QString(), answer(*server, QByteArray(20000, 'a')), L"a request without an end");
		}

		TEST_METHOD(SilentConnection_Closed)
		{
			auto server = started();
			server->setRequestTimeout(100);
			const auto socket = sent(*server, "GET / HT");
			Assert::IsTrue(waitUntil([&] { return socket->state() == QAbstractSocket::ConnectedState; }));
			Assert::IsTrue(waitUntil([&] { return socket->state() == QAbstractSocket::UnconnectedState; }));
		}

		TEST_METHOD(Events_TheStateAtOnceAndAfterAChange)
		{
			const auto server = started();
			const auto viewer = sent(*server, get("/events"));
			QByteArray got;
			const auto events = [&] { got += viewer->readAll(); return int(got.count("data: ")); };
			Assert::IsTrue(waitUntil([&] { return events() == 1; }));
			Assert::IsTrue(got.contains("fen-1"));
			Assert::IsFalse(got.contains("pgn-1"));
			Assert::AreEqual(1, server->viewers());

			_game["clock"] = QJsonObject{ { "whiteMs", 4000 }, { "running", "white" } };
			server->update(); // the time alone is no news
			waitUntil([] { return false; }, 200);
			Assert::AreEqual(1, events());

			_game["fen"] = "fen-2";
			server->update();
			server->update();
			Assert::IsTrue(waitUntil([&] { return events() == 2; }));
			Assert::IsTrue(got.contains("fen-2"));

			viewer->disconnectFromHost();
			Assert::IsTrue(waitUntil([&] { return server->viewers() == 0; }));
		}

		// A viewer who comes while a change is settling mustn't take it from the others.
		TEST_METHOD(Events_AnotherViewerMeanwhile_BothGetTheChange)
		{
			const auto server = started();
			const auto first = sent(*server, get("/events"));
			QByteArray got;
			Assert::IsTrue(waitUntil([&] { got += first->readAll(); return got.contains("fen-1"); }));
			const auto second = sent(*server, get("/events"));
			_game["fen"] = "fen-2"; // changed, not told yet: the second one's coming finds it
			Assert::IsTrue(waitUntil([&] { return server->viewers() == 2; }));
			Assert::IsTrue(waitUntil([&] { got += first->readAll(); return got.contains("fen-2"); }));
			Assert::IsTrue(waitUntil([&] { return second->peek(4096).contains("fen-2"); }));
		}

		TEST_METHOD(GameLeft_ItsLastPositionStays)
		{
			const auto server = started();
			_game = { { "onBoard", false } };
			server->update();
			waitUntil([] { return false; }, 150);
			Assert::IsTrue(answer(*server, get("/fen")).endsWith("fen-1\n"));
			Assert::IsTrue(answer(*server, get("/api/game")).contains("\"onBoard\":false"));
		}

		// Fair play: nothing of it, not even of the game before it.
		TEST_METHOD(HiddenGame_NothingShown)
		{
			const auto server = started();
			_game = { { "onBoard", true }, { "hidden", true } };
			Assert::IsTrue(answer(*server, get("/fen")).startsWith("HTTP/1.1 404 "));
			Assert::IsTrue(answer(*server, get("/pgn")).startsWith("HTTP/1.1 404 "));
			server->update();
			waitUntil([] { return false; }, 150);
			_game = { { "onBoard", false } }; // left while it goes on
			server->update();
			waitUntil([] { return false; }, 150);
			Assert::IsTrue(answer(*server, get("/fen")).startsWith("HTTP/1.1 404 "));
		}

		// Resign and leave: the online game is over and gone in the same moment, and still shown.
		TEST_METHOD(ResultThenLeftAtOnce_Shown)
		{
			const QJsonObject over = _game;
			_game = { { "onBoard", true }, { "hidden", true } };
			const auto server = started();
			const auto viewer = sent(*server, get("/events"));
			QByteArray got;
			Assert::IsTrue(waitUntil([&] { got += viewer->readAll(); return got.contains("hidden"); }));
			_game = over;
			server->updateAtOnce();
			_game = { { "onBoard", false } };
			server->update();
			Assert::IsTrue(waitUntil([&] { got += viewer->readAll(); return got.contains("fen-1") && got.contains("\"onBoard\":false"); }));
			Assert::IsTrue(answer(*server, get("/fen")).endsWith("fen-1\n"));
		}

		TEST_METHOD(PortTaken_Told)
		{
			QTcpServer other;
			Assert::IsTrue(other.listen(QHostAddress::LocalHost));
			BroadcastServer server([this] { return _game; });
			server.setPort(other.serverPort());
			server.setEnabled(true);
			Assert::IsTrue(waitUntil([&] { return !server.error().isEmpty(); }));
			Assert::IsTrue(server.error().contains(QString::number(other.serverPort())));
			Assert::AreEqual(QString(), server.url());
			server.setPort(0); // another one: it runs
			Assert::IsTrue(waitUntil([&] { return !server.url().isEmpty(); }));
			Assert::AreEqual(QString(), server.error());
		}

		TEST_METHOD(Network_OnlyWithItsCode)
		{
			const auto server = started(true);
			const QByteArray path = QUrl(server->url()).path().toLatin1(); // "/k7m2…/"
			Assert::AreEqual(12, int(path.size()));
			for (const char* without : { "/", "/fen", "/events", "/api/game" })
				Assert::IsTrue(answer(*server, get(without)).startsWith("HTTP/1.1 404 "));
			Assert::IsTrue(answer(*server, get(path + "fen")).endsWith("fen-1\n"));
			Assert::IsTrue(answer(*server, get(path.chopped(1))).contains("Location: " + QString(path)));
			const QString before = server->url();
			server->setEnabled(false);
			server->setEnabled(true);
			waitUntil([&] { return !server->url().isEmpty(); });
			Assert::AreNotEqual(before, server->url(), L"a new code");
		}
	};
}
