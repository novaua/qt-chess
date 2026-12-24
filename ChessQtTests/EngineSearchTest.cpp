#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <CppUnitTest.h>
#include "AppConfig.h"
#include "enginelist.h"
#include "enginesearch.h"
#include "FakeUciSupport.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-06 step 4: Find engines. EngineSearch picks .exe files by the known engines' names (known-engines.txt) in
// a folder two levels down or in the usual places; EngineList gives each its quick look and lists those that
// answered, which add() then takes with the full check.
namespace EngineSearchTests
{
	// Until `done` holds, or the time is up.
	template <typename F>
	static bool waitFor(F done, int ms = 20000)
	{
		QElapsedTimer t;
		t.start();
		while (!done() && t.elapsed() < ms)
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		return done();
	}

	static QStringList fileNames(const QStringList& paths)
	{
		QStringList names;
		for (const QString& p : paths)
			names.append(QFileInfo(p).fileName());
		return names;
	}

	TEST_CLASS(EngineSearchTest)
	{
		std::unique_ptr<QTemporaryDir> _data;
		std::unique_ptr<QTemporaryDir> _tools; // the folder the player picks
		std::unique_ptr<FakeUciRun> _bundled;
		QByteArray _path;

		// An empty file, for a search by name alone: nothing is run.
		static void fileAt(const QString& path)
		{
			QDir().mkpath(QFileInfo(path).absolutePath());
			QFile file(path);
			Assert::IsTrue(file.open(QIODevice::WriteOnly), path.toStdWString().c_str());
		}

		// FakeUci copied to <tools>/<folder>/FakeUci.exe (never renamed; setExtraNames makes it a known engine),
		// its modes for that copy alone (`fakeuci.env` beside it).
		QString engineAt(const QString& relative, const QByteArray& env = {})
		{
			const QString file = _tools->filePath(relative + QStringLiteral("/FakeUci.exe"));
			QDir().mkpath(QFileInfo(file).absolutePath());
			Assert::IsTrue(QFile::copy(FakeUciRun::Source(), file), relative.toStdWString().c_str());
			if (!env.isEmpty()) {
				QFile e(QFileInfo(file).absoluteDir().filePath(QStringLiteral("fakeuci.env")));
				Assert::IsTrue(e.open(QIODevice::WriteOnly | QIODevice::Text));
				e.write(env + '\n');
			}
			return QDir::toNativeSeparators(file);
		}

		std::unique_ptr<EngineList> started()
		{
			auto list = std::make_unique<EngineList>();
			list->start();
			Assert::IsTrue(waitFor([&] { return list->state() != QLatin1String("checking"); }));
			return list;
		}

		static void foundAll(EngineList& list, const QString& folder)
		{
			QSignalSpy finished(&list, &EngineList::findFinished);
			list.find(folder);
			Assert::IsTrue(list.finding());
			Assert::IsTrue(finished.wait(30000));
			Assert::IsFalse(list.finding());
		}

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			_data = std::make_unique<QTemporaryDir>();
			_tools = std::make_unique<QTemporaryDir>(FakeUciRun::DirTemplate());
			AppConfig::setAppDataDir(_data->path());
			_bundled = std::make_unique<FakeUciRun>();
			_bundled->UseAsTheEngine();
			_path = qgetenv("PATH");
			EngineSearch::setExtraNames({ QStringLiteral("fakeuci*") });
		}

		TEST_METHOD_CLEANUP(TearDown)
		{
			qputenv("PATH", _path);
			EngineSearch::setExtraNames({});
			_bundled.reset();
			AppConfig::setAppDataDir({});
			_tools.reset();
			_data.reset();
		}

		TEST_METHOD(KnownNamesAreMatched)
		{
			const QStringList known = EngineSearch::knownNames();
			Assert::IsTrue(known.contains(QStringLiteral("lc0*")), L"the resource is read");
			for (const char* name : { "lc0.exe", "LC0.EXE", "stockfish-windows-x86-64-avx2.exe", "stockfish.exe",
			                          "fairy-stockfish_x86-64.exe", "Berserk-13-avx2.exe", "komodo-dragon-3.3.exe" })
				Assert::IsTrue(EngineSearch::isKnownEngine(QString::fromLatin1(name), known), QString::fromLatin1(name).toStdWString().c_str());
			for (const char* name : { "notes.exe", "lc0.dll", "lc0", "stockfish-setup.exe", "unins000.exe",
			                          "mystockfish.exe", "lc0-updater.exe" })
				Assert::IsFalse(EngineSearch::isKnownEngine(QString::fromLatin1(name), known), QString::fromLatin1(name).toStdWString().c_str());
		}

		TEST_METHOD(AFolderIsSearchedTwoLevelsDown)
		{
			fileAt(_tools->filePath(QStringLiteral("lc0-v0.32.1-windows-cpu-dnnl/lc0.exe")));
			fileAt(_tools->filePath(QStringLiteral("stockfish-windows-x86-64-avx2.exe")));
			fileAt(_tools->filePath(QStringLiteral("notes.exe")));
			fileAt(_tools->filePath(QStringLiteral("a/b/berserk.exe")));
			fileAt(_tools->filePath(QStringLiteral("a/b/c/ethereal.exe"))); // three down: not looked at
			const QStringList found = EngineSearch::search({ EngineSearch::Place(_tools->path(), EngineSearch::FolderDepth) },
			                                               EngineSearch::knownNames());
			Assert::AreEqual(QStringLiteral("stockfish-windows-x86-64-avx2.exe,berserk.exe,lc0.exe"), fileNames(found).join(','));
			Assert::IsTrue(found.at(0).contains(QLatin1Char('\\')), L"native separators");
		}

		TEST_METHOD(TheUsualPlacesArePathAndTheEnginesFolders)
		{
			fileAt(_tools->filePath(QStringLiteral("onpath/stockfish-windows-x86-64-avx2.exe")));
			fileAt(_tools->filePath(QStringLiteral("onpath/sub/lc0.exe"))); // PATH's folders aren't looked into
			fileAt(_data->filePath(QStringLiteral("engines/berserk-13/berserk.exe")));
			const QString onPath = QDir::toNativeSeparators(_tools->filePath(QStringLiteral("onpath")));
			qputenv("PATH", (onPath + QDir::listSeparator() + onPath).toLocal8Bit()); // twice: listed once
			const QStringList found = EngineSearch::search(EngineSearch::usualPlaces(), EngineSearch::knownNames());
			Assert::AreEqual(QStringLiteral("berserk.exe,stockfish-windows-x86-64-avx2.exe"), fileNames(found).join(','));
		}

		TEST_METHOD(FoundEnginesAreLookedAtThenAdded)
		{
			const QString lc0 = engineAt(QStringLiteral("lc0-v0.32.1"), "FAKEUCI_NAME=Lc0 v0.32.1");
			engineAt(QStringLiteral("berserk"), "FAKEUCI_BREAK=nouciok"); // found, but no answer
			const QString weiss = engineAt(QStringLiteral("weiss"), "FAKEUCI_NAME=Weiss 2.0");
			fileAt(_tools->filePath(QStringLiteral("notes.exe")));
			auto list = started();
			QSignalSpy added(list.get(), &EngineList::addFinished);
			Assert::IsTrue(list->add(weiss));
			Assert::IsTrue(added.wait(15000));
			Assert::IsTrue(added.at(0).at(0).toBool());

			foundAll(*list, QUrl::fromLocalFile(_tools->path()).toString());
			const QVariantList found = list->foundEngines();
			Assert::AreEqual(1, (int)found.size(), list->findStatus().toStdWString().c_str());
			const QVariantMap first = found.at(0).toMap();
			Assert::AreEqual(lc0, first.value("path").toString());
			Assert::AreEqual(QStringLiteral("Lc0 v0.32.1"), first.value("name").toString());
			Assert::IsTrue(list->findStatus().startsWith(QStringLiteral("Found 1 engine; 1 is in the list already; 1 didn't answer")),
			               list->findStatus().toStdWString().c_str());
			Assert::AreEqual(2, list->count(), L"finding adds nothing by itself");

			Assert::IsTrue(list->add(lc0));
			Assert::IsTrue(added.wait(15000));
			Assert::IsTrue(added.at(1).at(0).toBool(), added.at(1).at(1).toString().toStdWString().c_str());
			Assert::AreEqual(3, list->count());
			Assert::AreEqual(0, (int)list->foundEngines().size(), L"off the found list once added");
			QFile file(EngineList::filePath());
			Assert::IsTrue(file.open(QIODevice::ReadOnly));
			const QJsonArray engines = QJsonDocument::fromJson(file.readAll()).object().value("engines").toArray();
			Assert::AreEqual(QStringLiteral("added"), engines.at(0).toObject().value("origin").toString());
			Assert::AreEqual(QStringLiteral("found"), engines.at(1).toObject().value("origin").toString());
		}

		TEST_METHOD(NothingFoundSaysWhere)
		{
			fileAt(_tools->filePath(QStringLiteral("notes.exe")));
			auto list = started();
			foundAll(*list, _tools->path());
			Assert::AreEqual(0, (int)list->foundEngines().size());
			Assert::AreEqual(QStringLiteral("No new engine was found in %1.").arg(QDir::toNativeSeparators(_tools->path())),
			                 list->findStatus());
		}

		TEST_METHOD(ANewFindStopsTheOneRunning)
		{
			engineAt(QStringLiteral("lc0"), "FAKEUCI_NAME=Lc0 v0.32.1");
			QTemporaryDir empty;
			auto list = started();
			QSignalSpy finished(list.get(), &EngineList::findFinished);
			list->find(_tools->path());
			list->find(empty.path());
			Assert::IsTrue(finished.wait(30000));
			QCoreApplication::processEvents(QEventLoop::AllEvents, 500);
			Assert::AreEqual(1, (int)finished.count(), L"the first find is stopped: no word from it");
			Assert::AreEqual(0, (int)list->foundEngines().size());
			list->find(_tools->path());
			list->stopFinding();
			Assert::IsFalse(list->finding());
			Assert::IsFalse(finished.wait(1500), L"a stopped find says nothing");
			Assert::AreEqual(0, (int)list->foundEngines().size());
		}
	};
}
