#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTimer>
#include <CppUnitTest.h>
#include <thread>
#include "enginecheck.h"
#include "FakeUciSupport.h"
#include "TestSupport.h"
#include "UciConnector.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-06: the check an engine passes before the robot or the analysis uses it (EngineCheck::run, on FakeUci
// in its modes), and the quick look at start (EngineCheck::handshake).
namespace EngineCheckTests
{
	static const wchar_t* text(const EngineCheckResult& r)
	{
		static std::wstring s;
		s = (r.failedStep() + QStringLiteral(": ") + r.error()).toStdWString();
		return s.c_str();
	}

	// The handshake's answer, waited for here.
	static EngineCheckResult handshake(const QString& path)
	{
		QObject context;
		EngineCheckResult result;
		bool done = false;
		QEventLoop loop;
		EngineCheck::handshake(&context, path, [&](const EngineCheckResult& r) { result = r; done = true; loop.quit(); });
		QTimer::singleShot(10000, &loop, &QEventLoop::quit);
		if (!done)
			loop.exec();
		Assert::IsTrue(done, L"the handshake answered");
		return result;
	}

	TEST_CLASS(EngineCheckTest)
	{
	public:
		TEST_METHOD(FakeUciPasses)
		{
			FakeUciRun fake;
			Assert::IsTrue(fake.IsReady());
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::AreEqual(QStringLiteral("FakeUci (Chess++ tests)"), r.name());
			Assert::AreEqual(QStringLiteral("Chess++"), r.author());
			Assert::IsTrue(r.chess960());
			Assert::IsTrue(r.multiPv());
			Assert::IsTrue(r.strengthLimit());
			Assert::AreEqual(1320, r.eloMin());
			Assert::AreEqual(3190, r.eloMax());
			Assert::IsTrue(r.firstMoveMs() > 0);
			Assert::IsTrue(r.sameFile(QFileInfo(QString::fromStdString(fake.Exe()))));
			Assert::IsTrue(fake.Log().rfind("cwd ", 0) == 0 && fake.Log().find(fake.FolderName().toStdString()) != std::string::npos,
				L"in its own folder");
			Assert::IsTrue(fake.Received("uci"));
			Assert::IsTrue(fake.Received("isready"));
			Assert::IsTrue(fake.Received("ucinewgame"));
			Assert::IsTrue(fake.Received("go movetime 200"));
			Assert::IsTrue(fake.Received("setoption name MultiPV value 3"));
			Assert::IsTrue(fake.Received("setoption name UCI_Chess960 value true"));
			Assert::IsTrue(fake.ReceivedAnyStartingWith("position fen "), L"a move from a Chess960 start");
			Assert::IsTrue(fake.Received("quit"));
		}

		// The bundled engine (./engines/ or PATH, as the other engine tests): Stockfish passes with all it can do.
		TEST_METHOD(StockfishPasses)
		{
			qunsetenv("CHESS_ENGINE_PATH");
			const auto candidates = UciConnector::EngineCandidates();
			Assert::IsFalse(candidates.empty(), L"Stockfish in ./engines/ or on PATH");
			const auto r = EngineCheck::run(QString::fromStdString(candidates.front()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::IsTrue(r.name().startsWith(QStringLiteral("Stockfish")), ToString(r.name()).c_str());
			Assert::IsTrue(r.chess960());
			Assert::IsTrue(r.multiPv());
			Assert::IsTrue(r.strengthLimit());
			Assert::IsTrue(r.eloMin() > 0 && r.eloMax() > r.eloMin());
		}

		// Lc0's kind: no strength limit, and here neither MultiPV nor Chess960: it passes, and says so.
		TEST_METHOD(AnEngineWithoutOptionsPasses)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength MultiPV UCI_Chess960");
			fake.Set("FAKEUCI_BANNER", "1");
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::IsFalse(r.chess960());
			Assert::IsFalse(r.multiPv());
			Assert::IsFalse(r.strengthLimit());
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name MultiPV"));
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name UCI_Chess960"));
			Assert::IsTrue(r.abilities().contains("no strength limit"), r.abilities().toStdWString().c_str());
		}

		// Lc0 with MultiPV and Chess960, as v0.32.1 is: its info lines in Lc0's order ("score … multipv N pv …").
		// Read in Stockfish's order only, it failed at "multipv": "Asked for its 3 best moves (MultiPV 3), it gave 1."
		TEST_METHOD(AnEngineWithLc0sInfoLinesPasses)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_INFO", "lc0");
			fake.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength");
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::IsTrue(r.multiPv());
			Assert::IsTrue(r.chess960());
			Assert::IsFalse(r.strengthLimit());
		}

		// Real engines other than Stockfish (Lc0, Berserk, …): CHESS_TEST_ENGINES, their exe paths separated by ';',
		// set only in the command that runs it (no machine's path in the tests); skipped when it isn't set. Each
		// passes the full check, and gives its 3 best lines with their scores, as the robot's weak levels and the
		// analysis read them.
		TEST_METHOD(RealEnginesPass)
		{
			const QStringList engines = qEnvironmentVariable("CHESS_TEST_ENGINES").split(QLatin1Char(';'), Qt::SkipEmptyParts);
			if (engines.isEmpty()) {
				Logger::WriteMessage("CHESS_TEST_ENGINES not set: no real engine to check");
				return;
			}
			for (const QString& path : engines) {
				const std::wstring what = path.toStdWString();
				Logger::WriteMessage((L"Checking " + what).c_str());
				const auto r = EngineCheck::run(path.trimmed());
				Assert::IsTrue(r.ok(), (what + L": " + text(r)).c_str());
				if (!r.multiPv())
					continue;
				UciConnector conn(path.trimmed().toStdString());
				conn.Init();
				const auto lines = conn.GetCandidateMoves(StartPosMoveRequest(), 3, 10, std::chrono::milliseconds(1000));
				Assert::AreEqual(size_t(3), lines.size(), what.c_str());
				Assert::IsTrue(lines[0].Move != lines[1].Move && lines[1].Move != lines[2].Move && lines[0].Move != lines[2].Move, what.c_str());
			}
		}

		TEST_METHOD(AnEngineWithAnotherEloRange)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_ELO_RANGE", "1500 2800");
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::AreEqual(1500, r.eloMin());
			Assert::AreEqual(2800, r.eloMax());
			Assert::IsTrue(r.abilities().contains(QStringLiteral("1500–2800")), r.abilities().toStdWString().c_str());
		}

		TEST_METHOD(AnIllegalMoveFails)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_BREAK", "illegal");
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsFalse(r.ok());
			Assert::AreEqual(QStringLiteral("moves"), r.failedStep());
			Assert::IsTrue(r.error().contains("e2e5"), text(r));
		}

		TEST_METHOD(NoUciOkFailsAfterTenSeconds)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_BREAK", "nouciok");
			QElapsedTimer t;
			t.start();
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			Assert::IsFalse(r.ok());
			Assert::AreEqual(QStringLiteral("start"), r.failedStep());
			Assert::IsTrue(r.error().contains("10 s"), text(r));
			Assert::IsTrue(t.elapsed() < 20000);
		}

		// BL-54: a network file, checked by playing a move with it.
		TEST_METHOD(ANetworkIsChecked)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			const QString engine = QString::fromStdString(lc0.Exe());
			const auto good = EngineCheck::runNetwork(engine, QString::fromStdString(lc0.WriteNetwork("good.pb.gz")));
			Assert::IsTrue(good.ok(), text(good));
			Assert::IsTrue(good.sameFile(QFileInfo(lc0.Folder() + "/good.pb.gz")), L"the network's file, not the engine's");

			const auto broken = EngineCheck::runNetwork(engine, QString::fromStdString(lc0.WriteNetwork("bad.pb.gz", "broken")));
			Assert::IsFalse(broken.ok());
			Assert::AreEqual(std::string("network"), broken.failedStep().toStdString());
			Assert::AreEqual(std::string("The file is truncated."), broken.error().toStdString());
			Assert::AreEqual(std::string("The file isn't there."),
				EngineCheck::runNetwork(engine, lc0.Folder() + "/none.pb.gz").error().toStdString());

			FakeUciRun plain;
			Assert::AreEqual(std::string("The engine doesn't play with a network file."),
				EngineCheck::runNetwork(QString::fromStdString(plain.Exe()), lc0.Folder() + "/good.pb.gz").error().toStdString());

			Assert::IsTrue(handshake(engine).takesNetworks());
			Assert::IsFalse(handshake(QString::fromStdString(plain.Exe())).takesNetworks());
			const auto full = EngineCheck::run(engine);
			Assert::IsTrue(EngineCheckResult::fromJson(full.toJson()).takesNetworks(), L"kept");
		}

		TEST_METHOD(AMissingFileFails)
		{
			const auto r = EngineCheck::run(QStringLiteral("C:/no/such/engine.exe"));
			Assert::IsFalse(r.ok());
			Assert::AreEqual(QStringLiteral("start"), r.failedStep());
			Assert::IsTrue(r.error().contains("isn't there"), text(r));
		}

		// A stop from another thread ends the check at once: the engine is killed.
		TEST_METHOD(AStopEndsIt)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_DELAY_MS", "20000");
			EngineCheck::Stopper stopper;
			EngineCheckResult r;
			QElapsedTimer t;
			t.start();
			std::thread check([&] { r = EngineCheck::run(QString::fromStdString(fake.Exe()), &stopper); });
			std::this_thread::sleep_for(std::chrono::milliseconds(500));
			stopper.stop();
			check.join();
			Assert::IsFalse(r.ok());
			Assert::IsTrue(r.error().contains("stopped"), text(r));
			Assert::IsTrue(t.elapsed() < 8000, L"not the engine's 20 s");
		}

		// On a thread of its own: finished() comes here.
		TEST_METHOD(StartReportsWhenDone)
		{
			FakeUciRun fake;
			EngineCheck check;
			QSignalSpy finished(&check, &EngineCheck::finished);
			check.start(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(check.running());
			Assert::IsTrue(finished.wait(15000));
			Assert::IsFalse(check.running());
			Assert::AreEqual(QString::fromStdString(fake.Exe()), finished.at(0).at(0).toString());
			Assert::IsTrue(finished.at(0).at(1).value<EngineCheckResult>().ok());
		}

		TEST_METHOD(TheResultIsKept)
		{
			FakeUciRun fake;
			const auto r = EngineCheck::run(QString::fromStdString(fake.Exe()));
			const auto back = EngineCheckResult::fromJson(r.toJson());
			Assert::IsTrue(back.ok());
			Assert::AreEqual(r.eloMax(), back.eloMax());
			Assert::AreEqual(r.firstMoveMs(), back.firstMoveMs());
			Assert::IsTrue(back.sameFile(QFileInfo(QString::fromStdString(fake.Exe()))), L"size and time read back");

			const auto failed = EngineCheckResult::fromJson(EngineCheckResult::failed("moves", "Its move e2e5 isn't legal there.").toJson());
			Assert::IsFalse(failed.ok());
			Assert::AreEqual(QStringLiteral("moves"), failed.failedStep());
		}

		TEST_METHOD(TheHandshakeReadsWhatItCanDo)
		{
			FakeUciRun fake;
			auto r = handshake(QString::fromStdString(fake.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::AreEqual(QStringLiteral("FakeUci (Chess++ tests)"), r.name());
			Assert::IsTrue(r.chess960());
			Assert::IsTrue(r.strengthLimit());
			Assert::AreEqual(3190, r.eloMax());
			Assert::IsFalse(fake.ReceivedAnyStartingWith("go"), L"no move: only uci");

			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength UCI_Chess960");
			r = handshake(QString::fromStdString(lc0.Exe()));
			Assert::IsTrue(r.ok(), text(r));
			Assert::IsFalse(r.chess960());
			Assert::IsFalse(r.strengthLimit());
			Assert::IsTrue(r.multiPv());
		}

		TEST_METHOD(TheHandshakeFails)
		{
			Assert::IsFalse(handshake(QStringLiteral("C:/no/such/engine.exe")).ok());
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_BREAK", "nouciok");
			Assert::IsFalse(handshake(QString::fromStdString(fake.Exe())).ok(), L"no uciok within 5 s");
		}

		// BL-59: the context deleted while the engine's answer waits unread in the pipe (the app closed during
		// the start's probe): ~QProcess reads it and emits readyRead, but `done` is never called then.
		TEST_METHOD(TheHandshakeIsSilentOnceItsContextGoes)
		{
			FakeUciRun fake;
			auto* context = new QObject;
			bool called = false;
			EngineCheck::handshake(context, QString::fromStdString(fake.Exe()), [&](const EngineCheckResult&) { called = true; });
			std::this_thread::sleep_for(std::chrono::milliseconds(800)); // no event loop: uciok waits in the pipe
			delete context;
			Assert::IsFalse(called, L"done not called while its context is destroyed");
			QEventLoop loop;
			QTimer::singleShot(300, &loop, &QEventLoop::quit);
			loop.exec();
			Assert::IsFalse(called, L"nor later");
		}
	};
}
