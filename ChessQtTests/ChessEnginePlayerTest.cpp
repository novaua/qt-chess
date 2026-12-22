#include "stdafx.h"
#include <CppUnitTest.h>
#include <CppUnitTestAssert.h>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include "Game.h"
#include "ChessEnginePlayer.h"
#include "engineworker.h"
#include "FakeUciSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

using namespace Chess;
using namespace std;

// The engine player works on a copy of the moves and returns its move; it never plays it
// (BL-09: the GUI thread owns the Game). These tests run the real engine, like UciConnectorTest.
namespace EnginePlayerTests
{
	static MovesHistory Play(const vector<string>& moves)
	{
		Game game;
		game.Restart();
		for (const auto& m : moves)
			game.DoMove(Move::Parse(m));
		return game.GetGameRecord();
	}

	// White to move, Qh5 mates.
	static const vector<string> MateInOne = { "e2e4", "f7f6", "d2d4", "g7g5" };
	// The same position after 12 plies, so FenWindow sends a FEN at ply 8 plus 4 moves.
	static const vector<string> LongMateInOne = { "g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1", "f6g8",
	                                              "e2e4", "f7f6", "d2d4", "g7g5" };

	TEST_CLASS(ChessEnginePlayerTests)
	{
		static string FindMove(PositionMode mode, const vector<string>& moves)
		{
			ChessEnginePlayer player(EngineLevel{ 5 }, mode);
			auto move = player.FindMove(Play(moves));
			player.KillEngine();
			return move;
		}

	public:
		TEST_METHOD(FindMove_StartPos_FindsMate_Test)
		{
			Assert::AreEqual(string("d1h5"), FindMove(PositionMode::StartPos, MateInOne));
		}

		TEST_METHOD(FindMove_PureFen_FindsMate_Test)
		{
			Assert::AreEqual(string("d1h5"), FindMove(PositionMode::PureFen, LongMateInOne));
		}

		TEST_METHOD(FindMove_FenWindow_FindsMate_Test)
		{
			Assert::AreEqual(string("d1h5"), FindMove(PositionMode::FenWindow, LongMateInOne));
		}

		// The robot's clock (LI-02): level 5 thinks 2.5 s, its clock may allow much less.
		TEST_METHOD(FindMove_StaysWithinTheClock_Test)
		{
			ChessEnginePlayer player(EngineLevel{ 5 }, PositionMode::StartPos);
			player.FindMove(Play(MateInOne), chrono::milliseconds(100)); // the engine's start isn't the search
			QElapsedTimer timer;
			timer.start();
			const auto move = player.FindMove(Play(MateInOne), chrono::milliseconds(100));
			const auto elapsed = timer.elapsed();
			player.KillEngine();
			Assert::AreEqual(string("d1h5"), move);
			Assert::IsTrue(elapsed < 1500, L"thought for the level's time");
		}

		// LI-01A: a Chess960 game is its start FEN and every move, whatever the mode (12 plies: FenWindow
		// would send a FEN of the position at ply 8 in a standard game).
		TEST_METHOD(MakeRequest_Chess960_StartFenAndEveryMove_Test)
		{
			const auto start = StartPosition::Chess960(3);
			const vector<string> moves = { "f1g1", "f8g8", "e2e4", "e7e5", "c1d3", "c8d6", "d1e3", "d8e6",
			                               "b2b3", "b7b6", "g2g3", "g7g6" };
			Game game;
			game.Restart(true, start);
			for (const auto& m : moves)
				game.DoMove(Move::Parse(m));
			for (auto mode : { PositionMode::StartPos, PositionMode::PureFen, PositionMode::FenWindow }) {
				const auto req = ChessEnginePlayer::MakeRequest(game.GetGameRecord(), moves.size(), mode, start);
				Assert::AreEqual(start.Fen(), req.Fen);
				Assert::IsTrue(moves == req.Moves);
			}
			const auto standard = ChessEnginePlayer::MakeRequest(Play(LongMateInOne), 12, PositionMode::FenWindow);
			Assert::AreNotEqual(string(), standard.Fen, L"a standard game keeps its FEN window");
		}

		// The robot in a Chess960 game, a strong level and a weak one (the candidates' picker): its move is
		// one of ours.
		TEST_METHOD(FindMove_Chess960_LegalHere_Test)
		{
			const auto start = StartPosition::Chess960(3);
			Game game;
			game.Restart(true, start);
			for (const auto& m : { "e2e4", "e7e5" })
				game.DoMove(Move::Parse(m));
			for (int level : { 1, 5 }) {
				ChessEnginePlayer player(EngineLevel{ level }, PositionMode::FenWindow, true, start);
				const auto move = Move::Parse(player.FindMove(game.GetGameRecord(), chrono::milliseconds(300)));
				player.KillEngine();
				const auto legal = game.GetAllowedMoves(move.From);
				Assert::IsTrue(any_of(legal.begin(), legal.end(), [&](const Move& m) { return m.To == move.To; }),
					(L"level " + to_wstring(level)).c_str());
			}
		}

		TEST_METHOD(DebugDump_ShowsThePositionOfTheMoves_Test)
		{
			ChessEnginePlayer player(EngineLevel{ 5 }, PositionMode::FenWindow);
			auto dump = player.DebugDump(Play(MateInOne));
			player.KillEngine();
			Assert::IsTrue(dump.find("side to move: white, plies played: 4") != string::npos, L"side and plies");
			Assert::IsTrue(dump.find("moves: e2e4 f7f6 d2d4 g7g5") != string::npos, L"moves");
		}
	};

	TEST_CLASS(EngineWorkerTests)
	{
	public:
		TEST_METHOD(FindMove_AnswersWithTheRequestNumber_Test)
		{
			EngineWorker worker(EngineLevel{ 5 });
			int request = -1;
			QString move;
			QObject::connect(&worker, &EngineWorker::moveFound, [&](int r, QString m) { request = r; move = m; });
			worker.findMove(7, Play(MateInOne));
			worker.killEngine();
			Assert::AreEqual(7, request);
			Assert::AreEqual(string("d1h5"), move.toStdString());
		}

		TEST_METHOD(FindMove_UnresolvedPromotion_IsAnError_Test)
		{
			// b7xa8 waits for the piece: the engine must not get "b7a8".
			auto history = Play({ "a2a4", "b7b5", "a4b5", "a7a6", "b5a6", "c8b7", "a6b7", "b8c6", "b7a8" });
			EngineWorker worker(EngineLevel{ 5 });
			int found = 0, request = -1;
			QString details;
			QObject::connect(&worker, &EngineWorker::moveFound, [&](int, QString) { ++found; });
			QObject::connect(&worker, &EngineWorker::moveError, [&](int r, QString, QString d) { request = r; details = d; });
			worker.findMove(3, history);
			worker.killEngine();
			Assert::AreEqual(0, found);
			Assert::AreEqual(3, request);
			Assert::IsTrue(details.contains("b7a8"), L"the dump lists the moves");
		}

		// The worker on its own thread, as ChessConnector runs it: killEngine() from another thread
		// (the GUI thread's stop) must end a blocking search and let the thread exit (BL-15).
		TEST_METHOD(Kill_StopsAThinkingWorker_FromAnotherThread_Test)
		{
			auto* worker = new EngineWorker(EngineLevel{ 5 }); // movetime 2500 ms
			auto* thread = new QThread();
			worker->moveToThread(thread);
			QObject::connect(thread, &QThread::finished, worker, &QObject::deleteLater);
			thread->start();

			std::atomic<bool> started{ false };
			const auto history = Play(MateInOne);
			QMetaObject::invokeMethod(worker, [worker, &started, history] {
				started = true;
				worker->findMove(1, history);
			}, Qt::QueuedConnection);

			// Let the engine start and the search begin, then stop it like the GUI thread does.
			for (int i = 0; i < 300 && !started.load(); ++i)
				QThread::msleep(10);
			QThread::msleep(300);
			QElapsedTimer timer;
			timer.start();
			worker->killEngine();
			thread->quit();

			Assert::IsTrue(thread->wait(3000), L"the engine thread stopped");
			Assert::IsTrue(timer.elapsed() < 2500, L"killEngine unblocked the search");
			delete thread;
		}

		// BL-16 review: a stop while the engine is still starting (process launch and UCI handshake,
		// several hundred ms) ends the start too: the thread doesn't run on to the end of the
		// handshake, and the stopped request gives no answer.
		TEST_METHOD(Kill_DuringTheEngineStart_EndsIt_Test)
		{
			auto* worker = new EngineWorker(EngineLevel{ 5 });
			auto* thread = new QThread();
			worker->moveToThread(thread);
			QObject::connect(thread, &QThread::finished, worker, &QObject::deleteLater);
			std::atomic<int> answers{ 0 };
			QObject::connect(worker, &EngineWorker::moveFound, [&](int, QString) { ++answers; });            // on the engine thread
			QObject::connect(worker, &EngineWorker::moveError, [&](int, QString, QString) { ++answers; });
			thread->start();

			std::atomic<bool> started{ false };
			const auto history = Play(MateInOne);
			QMetaObject::invokeMethod(worker, [worker, &started, history] {
				started = true;
				worker->findMove(1, history);
			}, Qt::QueuedConnection);
			for (int i = 0; i < 300 && !started.load(); ++i)
				QThread::msleep(5);
			QThread::msleep(30); // inside the engine's start
			QElapsedTimer timer;
			timer.start();
			worker->killEngine();
			thread->quit();

			Assert::IsTrue(thread->wait(3000), L"the engine thread stopped");
			const qint64 ms = timer.elapsed();
			delete thread;
			Assert::AreEqual(0, answers.load(), L"a stopped request gives no answer");
			Assert::IsTrue(ms < 300, (L"stopped during its start, not after it: " + std::to_wstring(ms) + L" ms").c_str());
		}
	};
	// BL-06: the levels with an engine that isn't Stockfish. FakeUci, through CHESS_ENGINE_PATH, without some
	// of its options; its log says what it was asked.
	TEST_CLASS(OtherEngineLevelTests)
	{
		static string FindMove(FakeUciRun& fake, int level, chrono::milliseconds clock = {})
		{
			Assert::IsTrue(fake.IsReady(), L"FakeUci.exe is built next to the tests");
			fake.UseAsTheEngine();
			ChessEnginePlayer player(EngineLevel{ level }, PositionMode::StartPos);
			auto move = player.FindMove(Play({ "e2e4" }), clock);
			player.KillEngine();
			return move;
		}

	public:
		TEST_METHOD(EngineLevel_WithoutElo_PickerThenFullStrength)
		{
			for (int level = 1; level <= 4; ++level) {
				const EngineLevel withoutElo(level, false);
				Assert::IsTrue(withoutElo.UsesPicker(), (L"level " + to_wstring(level)).c_str());
				Assert::IsFalse(withoutElo.UsesEngineElo());
				Assert::IsTrue(withoutElo.SearchCap().count() > 0);
			}
			const EngineLevel top(5, false);
			Assert::IsFalse(top.UsesPicker());
			Assert::IsFalse(top.UsesEngineElo());
			Assert::AreEqual(2500ll, (long long)top.MoveTime().count());
			Assert::AreEqual(0, EngineLevel(3, false).DisplayElo(), L"no Elo is known for it");
			Assert::AreEqual(string(EngineLevel(3).Name()), string(EngineLevel(3, false).Name()), L"the same names");
		}

		TEST_METHOD(EngineLevel_Stockfish_AsBefore)
		{
			Assert::IsTrue(EngineLevel(1).UsesPicker() && EngineLevel(2).UsesPicker());
			for (int level = 3; level <= 5; ++level)
				Assert::IsTrue(EngineLevel(level).UsesEngineElo() && !EngineLevel(level).UsesPicker());
			Assert::AreEqual(1320, EngineLevel(3).DisplayElo());
			Assert::AreEqual(1500ll, (long long)EngineLevel(1).ThinkTime().count(), L"the picker's cap");
			Assert::AreEqual(500ll, (long long)EngineLevel(3).ThinkTime().count(), L"its move time");
		}

		TEST_METHOD(Level3_WithoutUciElo_PicksAmongItsBestMoves)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength");
			Assert::IsFalse(FindMove(fake, 3).empty());
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name UCI_Elo"), L"no Elo asked");
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name UCI_LimitStrength"));
			Assert::IsTrue(fake.Received("setoption name MultiPV value 6"));
			Assert::IsTrue(fake.Received("go depth 10 movetime 1500"), L"its depth, or the time");
		}

		TEST_METHOD(Level5_WithoutUciElo_FullStrengthForItsTime)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength");
			Assert::IsFalse(FindMove(fake, 5).empty());
			Assert::IsTrue(fake.Received("go movetime 2500"));
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption"), L"nothing to set");
		}

		TEST_METHOD(Level3_WithUciElo_UsesIt)
		{
			FakeUciRun fake;
			Assert::IsFalse(FindMove(fake, 3).empty());
			Assert::IsTrue(fake.Received("setoption name UCI_LimitStrength value true"));
			Assert::IsTrue(fake.Received("setoption name UCI_Elo value 1320"));
			Assert::IsTrue(fake.Received("go movetime 500"));
		}

		TEST_METHOD(Level1_WithoutMultiPV_ItsBestMoveForThePickersTime)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "MultiPV");
			Assert::IsFalse(FindMove(fake, 1).empty());
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name MultiPV"));
			Assert::IsTrue(fake.Received("go movetime 1500"));
		}

		TEST_METHOD(Picker_StaysWithinTheClock)
		{
			FakeUciRun fake;
			Assert::IsFalse(FindMove(fake, 1, chrono::milliseconds(100)).empty());
			Assert::IsTrue(fake.Received("go depth 6 movetime 100"), L"the robot's clock shortens the cap");
		}

		TEST_METHOD(DebugDump_SaysTheEngineHasNoElo)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength");
			fake.UseAsTheEngine();
			ChessEnginePlayer player(EngineLevel{ 5 }, PositionMode::StartPos);
			player.FindMove(Play({ "e2e4" }));
			const auto dump = player.DebugDump(Play({ "e2e4" }));
			player.KillEngine();
			Assert::IsTrue(dump.find("level 5 (the engine has no UCI_Elo), full strength, movetime 2500 ms") != string::npos);
		}
	};
}
