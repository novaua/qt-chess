#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <chrono>
#include <thread>
#include <CppUnitTest.h>
#include "AppConfig.h"
#include "enginelist.h"
#include "FakeUciSupport.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-06: the engines the robot can use (EngineList): the bundled one (here FakeUci, as CHESS_ENGINE_PATH), an
// engine added by its path once its check passed, the default kept in engines.json, and at start a default
// that is gone (the bundled one plays, the choice stays) or was changed (checked again).
namespace EngineListTests
{
	static QJsonObject readJson(const QString& path)
	{
		QFile f(path);
		return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
	}

	static QString roleOf(const EngineList& list, int row, int role)
	{
		return list.data(list.index(row), role).toString();
	}

	// Until `done` holds, or the time is up.
	template <typename F>
	static bool waitFor(F done, int ms = 15000)
	{
		QElapsedTimer t;
		t.start();
		while (!done() && t.elapsed() < ms)
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		return done();
	}

	TEST_CLASS(EngineListTest)
	{
		std::unique_ptr<QTemporaryDir> _dir;
		std::unique_ptr<FakeUciRun> _bundled;

		// A list started as the app starts it, its bundled engine found.
		std::unique_ptr<EngineList> started()
		{
			auto list = std::make_unique<EngineList>();
			list->start();
			Assert::IsTrue(waitFor([&] { return roleOf(*list, 0, EngineList::StateRole) != QLatin1String("checking"); }));
			return list;
		}

		QString added(EngineList& list, const FakeUciRun& engine)
		{
			QSignalSpy finished(&list, &EngineList::addFinished);
			Assert::IsTrue(list.add(QString::fromStdString(engine.Exe())));
			Assert::IsTrue(list.adding());
			Assert::IsTrue(finished.wait(15000));
			Assert::IsTrue(finished.at(0).at(0).toBool(), finished.at(0).at(1).toString().toStdWString().c_str());
			Assert::IsFalse(list.adding());
			return roleOf(list, list.count() - 1, EngineList::IdRole);
		}

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			_dir = std::make_unique<QTemporaryDir>();
			AppConfig::setAppDataDir(_dir->path());
			_bundled = std::make_unique<FakeUciRun>();
			_bundled->UseAsTheEngine();
		}

		TEST_METHOD_CLEANUP(TearDown)
		{
			_bundled.reset();
			AppConfig::setAppDataDir({});
			_dir.reset();
		}

		TEST_METHOD(TheBundledEngineIsFoundAtStart)
		{
			auto list = started();
			Assert::AreEqual(1, list->count());
			Assert::AreEqual(QStringLiteral("ok"), list->state());
			Assert::IsTrue(list->bundled());
			Assert::AreEqual(QStringLiteral("FakeUci (Chess++ tests)"), list->name());
			Assert::AreEqual(QString(), list->enginePathForGame(), L"the bundled one: UciConnector's candidates");
			Assert::IsTrue(list->playsChess960());
			Assert::IsTrue(list->hasStrengthLimit());
			Assert::AreEqual(QString(), list->fallbackMessage());
			Assert::IsFalse(QFile::exists(EngineList::filePath()), L"nothing to keep");
		}

		// BL-59: the app closed during the start's probe of the bundled engine. Its answer waits unread in the
		// pipe; deleting the list must not run the probe's answer on the list half destroyed (it crashed).
		TEST_METHOD(DeletedDuringTheStartProbe)
		{
			auto list = std::make_unique<EngineList>();
			list->start();
			Assert::AreEqual(QStringLiteral("checking"), roleOf(*list, 0, EngineList::StateRole));
			std::this_thread::sleep_for(std::chrono::milliseconds(800)); // no event loop: uciok waits in the pipe
			list.reset();
			QCoreApplication::processEvents(QEventLoop::AllEvents, 300);
		}

		TEST_METHOD(AnEngineIsAddedChosenAndKept)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength UCI_Chess960");
			QString id;
			{
				auto list = started();
				id = added(*list, lc0);
				Assert::AreEqual(2, list->count());
				Assert::AreEqual(QStringLiteral("lc0-1"), id);
				Assert::AreEqual(QStringLiteral("ok"), roleOf(*list, 1, EngineList::StateRole));
				Assert::IsTrue(list->bundled(), L"added is not chosen");
				Assert::IsTrue(list->choose(id));
				Assert::IsFalse(list->bundled());
				Assert::AreEqual(id, list->defaultId());
				Assert::AreEqual(QString::fromStdString(lc0.Exe()), list->enginePathForGame());
				Assert::IsFalse(list->playsChess960());
				Assert::IsFalse(list->hasStrengthLimit());
				const QJsonObject json = readJson(EngineList::filePath());
				Assert::AreEqual(id, json.value("chosen").toString());
				const QJsonObject entry = json.value("engines").toArray().at(0).toObject();
				Assert::AreEqual(QStringLiteral("added"), entry.value("origin").toString());
				Assert::IsTrue(entry.value("check").toObject().value("ok").toBool());
				Assert::IsFalse(entry.value("check").toObject().value("chess960").toBool());
			}
			const std::string sentBefore = lc0.Log();
			auto list = std::make_unique<EngineList>();
			list->start();
			Assert::AreEqual(QStringLiteral("checking"), roleOf(*list, 1, EngineList::StateRole), L"looked at once the event loop runs");
			Assert::IsTrue(list->bundled(), L"not used before it answered");
			Assert::IsTrue(waitFor([&] { return roleOf(*list, 1, EngineList::StateRole) == QLatin1String("ok"); }));
			Assert::AreEqual(id, list->defaultId());
			Assert::IsFalse(list->bundled());
			Assert::AreEqual(QStringLiteral("FakeUci (Chess++ tests)"), list->name());
			Assert::IsTrue(lc0.Log().size() > sentBefore.size(), L"the quick look ran it");
			Assert::IsTrue(lc0.Log().find("go", sentBefore.size()) == std::string::npos, L"only uci, no move: its file is the one checked");
		}

		TEST_METHOD(AFailingOrRepeatedEngineIsntAdded)
		{
			auto list = started();
			FakeUciRun broken(QStringLiteral("broken.exe"));
			broken.SetForThisCopy("FAKEUCI_BREAK", "illegal");
			QSignalSpy finished(list.get(), &EngineList::addFinished);
			Assert::IsTrue(list->add(QString::fromStdString(broken.Exe())));
			Assert::IsTrue(finished.wait(15000));
			Assert::IsFalse(finished.at(0).at(0).toBool());
			Assert::IsTrue(finished.at(0).at(1).toString().contains("wasn't added"), finished.at(0).at(1).toString().toStdWString().c_str());
			Assert::IsTrue(finished.at(0).at(1).toString().contains("e2e5"));
			Assert::AreEqual(1, list->count());

			finished.clear();
			Assert::IsFalse(list->add(QString::fromStdString(_bundled->Exe())), L"the bundled one is in the list");
			Assert::AreEqual(1, (int)finished.count());
			Assert::IsTrue(finished.at(0).at(1).toString().contains("already"));
			Assert::IsFalse(list->add(QStringLiteral("C:/no/such/engine.exe")));
			Assert::IsFalse(list->choose(QStringLiteral("nothing")));
		}

		// Q2: the default gone at start (a drive unplugged): the bundled engine plays, the window is told, and
		// the choice stays.
		TEST_METHOD(ADefaultGoneAtStartFallsBack)
		{
			QString id, path;
			{
				FakeUciRun lc0(QStringLiteral("lc0.exe"));
				auto list = started();
				id = added(*list, lc0);
				Assert::IsTrue(list->choose(id));
				path = QString::fromStdString(lc0.Exe());
			} // its folder goes
			Assert::IsFalse(QFile::exists(path));
			auto list = started();
			Assert::AreEqual(QStringLiteral("missing"), roleOf(*list, 1, EngineList::StateRole));
			Assert::IsTrue(list->bundled());
			Assert::AreEqual(QStringLiteral("ok"), list->state());
			Assert::AreEqual(id, list->defaultId(), L"the choice stays");
			Assert::IsTrue(list->fallbackMessage().contains("wasn't found at"), list->fallbackMessage().toStdWString().c_str());
			Assert::IsTrue(list->fallbackMessage().contains(QDir::toNativeSeparators(path)));
			Assert::AreEqual(QString(), list->enginePathForGame());
			Assert::IsFalse(list->choose(id), L"only one that passed its check");
		}

		// An engine updated in place is checked again before it is used.
		TEST_METHOD(AChangedDefaultIsCheckedAgain)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			QString id;
			{
				auto list = started();
				id = added(*list, lc0);
				Assert::IsTrue(list->choose(id));
			}
			{
				QFile exe(QString::fromStdString(lc0.Exe()));
				Assert::IsTrue(exe.open(QIODevice::ReadWrite));
				Assert::IsTrue(exe.setFileTime(QDateTime::currentDateTime().addSecs(-3600), QFileDevice::FileModificationTime));
			}
			const std::string sentBefore = lc0.Log();
			auto list = started();
			Assert::IsTrue(waitFor([&] { return roleOf(*list, 1, EngineList::StateRole) == QLatin1String("ok"); }));
			Assert::IsTrue(lc0.Log().find("go movetime 200", sentBefore.size()) != std::string::npos, L"the full check, with its moves");
			Assert::IsFalse(list->bundled());
		}

		// BL-54: network files added to an engine that takes them, kept with it; a gone or changed one can't be used.
		TEST_METHOD(ANetworkIsAddedAndKept)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe")), plain(QStringLiteral("other.exe"));
			lc0.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			const QString net = QString::fromStdString(lc0.WriteNetwork("maia-1100.pb.gz"));
			auto list = started();
			const QString id = added(*list, lc0), other = added(*list, plain);
			Assert::IsTrue(list->engineInfo(id).value("takesNetworks").toBool());
			Assert::IsFalse(list->addNetwork(other, net), L"it takes none");
			Assert::IsFalse(list->addNetwork(QString::fromLatin1(EngineList::BundledId), net));

			QSignalSpy finished(list.get(), &EngineList::addFinished);
			QSignalSpy changed(list.get(), &EngineList::gameEnginesChanged);
			Assert::IsTrue(list->addNetwork(id, net));
			Assert::IsTrue(list->adding());
			Assert::IsFalse(list->addNetwork(id, net), L"one at a time");
			Assert::IsTrue(finished.wait(15000));
			Assert::AreEqual(QStringLiteral("maia-1100.pb.gz was added."), finished.at(0).at(1).toString());
			Assert::IsTrue(changed.count() > 0);
			Assert::AreEqual(net, list->networkPath(id, "Maia-1100.pb.gz"), L"by its file's name, any case");
			Assert::AreEqual(QString(), list->networkPath(id, "maia-1500.pb.gz"));
			Assert::IsFalse(list->addNetwork(id, net), L"there already");

			Assert::IsTrue(list->addNetwork(id, QString::fromStdString(lc0.WriteNetwork("bad.pb.gz", "broken"))));
			Assert::IsTrue(waitFor([&] { return finished.count() == 3; }));
			Assert::AreEqual(QStringLiteral("bad.pb.gz wasn't added: The file is truncated."), finished.at(2).at(1).toString());

			list = started(); // the next start: from engines.json
			Assert::AreEqual(net, list->networkPath(id, "maia-1100.pb.gz"));
			lc0.WriteNetwork("maia-1100.pb.gz", "broken now");
			list = started();
			Assert::AreEqual(QString(), list->networkPath(id, "maia-1100.pb.gz"), L"changed since its check");
			auto network = [&] { return list->data(list->index(1), EngineList::NetworksRole).toList().value(0).toMap(); };
			Assert::AreEqual(QStringLiteral("failed"), network().value("state").toString());
			list->checkNetwork(id, "maia-1100.pb.gz");
			Assert::AreEqual(QStringLiteral("checking"), network().value("state").toString());
			Assert::IsTrue(waitFor([&] { return network().value("state").toString() != QLatin1String("checking"); }));
			Assert::AreEqual(QStringLiteral("The file is truncated."), network().value("error").toString());
			lc0.WriteNetwork("maia-1100.pb.gz");
			list->checkNetwork(id, "maia-1100.pb.gz");
			Assert::IsTrue(waitFor([&] { return !list->networkPath(id, "maia-1100.pb.gz").isEmpty(); }), L"fine again");

			Assert::IsTrue(QFile::remove(net));
			list = started();
			Assert::AreEqual(QStringLiteral("missing"), network().value("state").toString());
			lc0.WriteNetwork("maia-1100.pb.gz");
			list->removeNetwork(id, "maia-1100.pb.gz");
			Assert::IsTrue(network().isEmpty());
			Assert::IsTrue(QFile::exists(net), L"from the list only");
			list = started();
			Assert::IsTrue(network().isEmpty());
		}

		// Removed with its network's check running: nothing comes of it.
		TEST_METHOD(AnEngineRemovedWhileItsNetworkIsChecked)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			auto list = started();
			const QString id = added(*list, lc0);
			QSignalSpy finished(list.get(), &EngineList::addFinished);
			Assert::IsTrue(list->addNetwork(id, QString::fromStdString(lc0.WriteNetwork("maia-1100.pb.gz"))));
			list->remove(id);
			Assert::IsTrue(finished.wait(15000));
			Assert::IsFalse(finished.at(0).at(0).toBool());
			Assert::IsFalse(list->adding());
			Assert::AreEqual(1, list->count());
		}

		TEST_METHOD(RemovingTheDefaultKeepsTheFile)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			auto list = started();
			const QString id = added(*list, lc0);
			Assert::IsTrue(list->choose(id));
			list->remove(id);
			Assert::AreEqual(1, list->count());
			Assert::IsTrue(list->bundled());
			Assert::AreEqual(QString::fromLatin1(EngineList::BundledId), list->defaultId());
			Assert::IsTrue(QFile::exists(QString::fromStdString(lc0.Exe())), L"no file is ever deleted");
			Assert::IsFalse(readJson(EngineList::filePath()).contains("chosen"));
			list->remove(QString::fromLatin1(EngineList::BundledId));
			Assert::AreEqual(1, list->count(), L"the bundled one stays");
		}

		// BL-06 step 3: the engines a robot game can be set up with (those whose check passed, the one used now
		// first), a game's engine by its id (one that can't be used: the one used now), and a kept game's engine
		// found again by its name.
		TEST_METHOD(TheEnginesForAGame)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_NAME", "Lc0 v0.32.1");
			lc0.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength UCI_Chess960");
			auto list = started();
			Assert::AreEqual(1, (int)list->gameEngines().size(), L"only the bundled one");
			QSignalSpy changed(list.get(), &EngineList::gameEnginesChanged);
			const QString id = added(*list, lc0);
			Assert::IsTrue(changed.count() > 0);
			const QString bundled = QString::fromLatin1(EngineList::BundledId);

			QVariantList engines = list->gameEngines();
			Assert::AreEqual(2, (int)engines.size());
			Assert::AreEqual(bundled, engines[0].toMap().value("engineId").toString(), L"the one used now first");
			Assert::IsTrue(engines[0].toMap().value("isDefault").toBool());
			const QVariantMap lc0Info = engines[1].toMap();
			Assert::AreEqual(id, lc0Info.value("engineId").toString());
			Assert::AreEqual(QStringLiteral("Lc0 v0.32.1"), lc0Info.value("name").toString());
			Assert::IsFalse(lc0Info.value("bundled").toBool());
			Assert::IsFalse(lc0Info.value("playsChess960").toBool());
			Assert::IsFalse(lc0Info.value("hasStrengthLimit").toBool());

			Assert::IsTrue(list->choose(id));
			engines = list->gameEngines();
			Assert::AreEqual(id, engines[0].toMap().value("engineId").toString(), L"the default, used now, first");

			const EngineList::GameEngine game = list->gameEngine(bundled);
			Assert::IsTrue(game.bundled());
			Assert::AreEqual(QString(), game.path(), L"the bundled one: UciConnector's candidates");
			Assert::AreEqual(QString::fromStdString(lc0.Exe()), list->gameEngine(id).path());
			Assert::AreEqual(id, list->gameEngine(QString()).id(), L"\"\": the one used now");
			Assert::AreEqual(id, list->gameEngine(QStringLiteral("gone-1")).id(), L"not listed: the one used now");

			Assert::AreEqual(id, list->idOf(QStringLiteral("Lc0 v0.32.1"), QString(), false));
			Assert::AreEqual(bundled, list->idOf(QStringLiteral("Stockfish 12"), QString(), true), L"bundled: whatever its version");
			Assert::AreEqual(QString(), list->idOf(QStringLiteral("Lc0 v0.31.0"), QString(), false), L"another version isn't it");
			list->remove(id);
			Assert::AreEqual(QString(), list->idOf(QStringLiteral("Lc0 v0.32.1"), QString(), false), L"removed");
			Assert::IsFalse(list->usable(id));
			Assert::AreEqual(1, (int)list->gameEngines().size());
		}
	};
}
