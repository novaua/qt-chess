#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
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
	};
}
