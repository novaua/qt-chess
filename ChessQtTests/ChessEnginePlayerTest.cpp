#include "stdafx.h"
#include <CppUnitTest.h>
#include <CppUnitTestAssert.h>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include <set>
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
			ChessEnginePlayer player(EngineLevel{ 5 }.Style(), mode);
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
			ChessEnginePlayer player(EngineLevel{ 5 }.Style(), PositionMode::StartPos);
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

		// CE-02: the moves since the last capture or pawn move are always sent, so the engine sees a repetition.
		TEST_METHOD(MakeRequest_FenWindow_SendsTheReversibleMoves_Test)
		{
			vector<string> moves = { "e2e4", "e7e5" };
			for (const char* m : { "g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "b8c6" })
				moves.push_back(m);
			moves.push_back("f3g1"); // ply 9: the window alone would send a FEN at ply 8 and this move
			const auto req = ChessEnginePlayer::MakeRequest(Play(moves), moves.size(), PositionMode::FenWindow);
			Assert::AreEqual(Play({ "e2e4", "e7e5" }).size(), moves.size() - req.Moves.size(), L"a FEN after 1... e5");
			Assert::IsTrue(vector<string>(moves.begin() + 2, moves.end()) == req.Moves);

			vector<string> late = LongMateInOne; // its last pawn move is ply 12
			for (const char* m : { "g1f3", "b8c6", "f3g1", "c6b8", "g1f3" })
				late.push_back(m);
			const auto window = ChessEnginePlayer::MakeRequest(Play(late), late.size(), PositionMode::FenWindow);
			Assert::AreNotEqual(string(), window.Fen);
			Assert::IsTrue(vector<string>(late.begin() + 12, late.end()) == window.Moves, L"since ply 12, not 16");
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
				ChessEnginePlayer player(EngineLevel{ level }.Style(), PositionMode::FenWindow, true, start);
				const auto move = Move::Parse(player.FindMove(game.GetGameRecord(), chrono::milliseconds(300)));
				player.KillEngine();
				const auto legal = game.GetAllowedMoves(move.From);
				Assert::IsTrue(any_of(legal.begin(), legal.end(), [&](const Move& m) { return m.To == move.To; }),
					(L"level " + to_wstring(level)).c_str());
			}
		}

		TEST_METHOD(DebugDump_ShowsThePositionOfTheMoves_Test)
		{
			ChessEnginePlayer player(EngineLevel{ 5 }.Style(), PositionMode::FenWindow);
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
			EngineWorker worker(EngineLevel{ 5 }.Style());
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
			EngineWorker worker(EngineLevel{ 5 }.Style());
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
			auto* worker = new EngineWorker(EngineLevel{ 5 }.Style()); // movetime 2500 ms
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
			auto* worker = new EngineWorker(EngineLevel{ 5 }.Style());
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
			ChessEnginePlayer player(EngineLevel{ level }.Style(), PositionMode::StartPos);
			auto move = player.FindMove(Play({ "e2e4" }), clock);
			player.KillEngine();
			return move;
		}

	public:
		// The levels' numbers (BL-54): a change here changes how the levels, and so the rating, play.
		static void AssertPicker(const PlayStyle& style, int candidates, int depth, int temperatureCp, long long capMs)
		{
			const wstring name(style.Name().begin(), style.Name().end());
			Assert::IsTrue(style.UsesPicker() && !style.UsesEngineElo(), name.c_str());
			Assert::AreEqual(candidates, style.CandidateCount(), name.c_str());
			Assert::AreEqual(depth, style.SearchDepth(), name.c_str());
			Assert::AreEqual(temperatureCp, style.TemperatureCp(), name.c_str());
			Assert::AreEqual(capMs, (long long)style.ThinkTime().count(), name.c_str());
		}
		static void AssertElo(const PlayStyle& style, int elo, long long moveMs)
		{
			const wstring name(style.Name().begin(), style.Name().end());
			Assert::IsTrue(style.UsesEngineElo() && !style.UsesPicker(), name.c_str());
			Assert::AreEqual(elo, style.Elo(), name.c_str());
			Assert::AreEqual(moveMs, (long long)style.ThinkTime().count(), name.c_str());
		}

		TEST_METHOD(EngineLevel_Stockfish_Numbers)
		{
			AssertPicker(EngineLevel(1).Style().For(true), 12, 6, 250, 1500);
			AssertPicker(EngineLevel(2).Style().For(true), 8, 8, 100, 1500);
			AssertElo(EngineLevel(3).Style().For(true), 1320, 500);
			AssertElo(EngineLevel(4).Style().For(true), 2000, 1500);
			AssertElo(EngineLevel(5).Style().For(true), 3190, 2500);
			Assert::AreEqual(1320, EngineLevel(3).DisplayElo());
		}

		TEST_METHOD(EngineLevel_WithoutElo_PickerThenFullStrength)
		{
			AssertPicker(EngineLevel(1).Style().For(false), 12, 6, 250, 1500);
			AssertPicker(EngineLevel(2).Style().For(false), 8, 8, 100, 1500);
			AssertPicker(EngineLevel(3).Style().For(false), 6, 10, 50, 1500);
			AssertPicker(EngineLevel(4).Style().For(false), 4, 12, 20, 2000);
			const PlayStyle top = EngineLevel(5).Style().For(false);
			Assert::IsTrue(!top.UsesPicker() && !top.UsesEngineElo());
			Assert::AreEqual(2500ll, (long long)top.ThinkTime().count());
			Assert::AreEqual(string("level 5"), top.Name());
			Assert::AreEqual(0, EngineLevel(3, false).DisplayElo(), L"no Elo is known for it");
			Assert::AreEqual(string(EngineLevel(3).Name()), string(EngineLevel(3, false).Name()), L"the same names");
		}

		TEST_METHOD(EngineLevel_NoOpeningAndNoTaste)
		{
			for (int level = 1; level <= EngineLevel::Count; ++level)
				for (bool hasElo : { true, false }) {
					const PlayStyle style = EngineLevel(level).Style().For(hasElo);
					Assert::IsFalse(style.Opening().Covers(0));
					Assert::IsTrue(style.Taste().IsNone());
				}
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
			ChessEnginePlayer player(EngineLevel{ 5 }.Style(), PositionMode::StartPos);
			player.FindMove(Play({ "e2e4" }));
			const auto dump = player.DebugDump(Play({ "e2e4" }));
			player.KillEngine();
			Assert::IsTrue(dump.find("level 5 (the engine has no UCI_Elo), full strength, movetime 2500 ms") != string::npos);
		}
	};

	// BL-54: a style's openings and taste.
	TEST_CLASS(PlayStyleTests)
	{
		static PlayStyle Varied() // UCI_Elo 2000, the first 4 plies picked among 5 moves
		{
			return PlayStyle::EngineElo(2000, chrono::milliseconds(700)).Named("Test").WithOpening({ 4, 5, 12, 40 });
		}
		static MoveTaste Attacker() { return MoveTaste().Captures(40).Checks(50).PawnAdvances(30); }
		static MoveTaste Calm() { return MoveTaste().QuietMoves(30).Castling(60); }

		static int Bonus(const MoveTaste& taste, const vector<string>& before, const string& move, int temperatureCp = 100)
		{
			vector<EngineCandidate> candidates = { { move, 0 }, { move, 0 } };
			ChessEnginePlayer::AddTaste(candidates, taste, temperatureCp, Play(before));
			return candidates[0].BonusCp;
		}
		// How many of 1000 picks (a fixed seed) are `move`.
		static int Picks(const vector<EngineCandidate>& candidates, int temperatureCp, const string& move)
		{
			mt19937 rng(42);
			int picked = 0;
			for (int i = 0; i < 1000; ++i)
				picked += PickWeakMove(candidates, temperatureCp, rng) == move;
			return picked;
		}

	public:
		TEST_METHOD(Opening_PicksAmongGoodMoves_ThenTheEnginesOwnMove)
		{
			FakeUciRun fake;
			Assert::IsTrue(fake.IsReady(), L"FakeUci.exe is built next to the tests");
			fake.UseAsTheEngine();
			ChessEnginePlayer player(Varied(), PositionMode::StartPos);
			player.FindMove(Play({ "e2e4", "e7e5", "g1f3" })); // ply 4, the opening's last
			Assert::IsTrue(fake.Received("setoption name UCI_Elo value 2000"));
			Assert::IsTrue(fake.Received("setoption name MultiPV value 5"));
			Assert::IsTrue(fake.Received("go depth 12 movetime 700"));
			Assert::IsFalse(fake.Received("go movetime 700"));

			player.FindMove(Play({ "e2e4", "e7e5", "g1f3", "b8c6" }));
			player.KillEngine();
			Assert::IsTrue(fake.Received("setoption name MultiPV value 1"), L"the whole time for one line again");
			Assert::IsTrue(fake.Received("go movetime 700"));
		}

		// The real engine, its strength limited: its first moves differ, and all are sound ones.
		TEST_METHOD(Opening_Stockfish_GamesDiffer)
		{
			ChessEnginePlayer player(Varied(), PositionMode::StartPos);
			const vector<string> sound = { "e2e4", "d2d4", "g1f3", "c2c4", "e2e3", "c2c3", "g2g3", "b1c3", "a2a3", "d2d3", "b2b3", "h2h3" };
			set<string> played;
			for (int i = 0; i < 20; ++i)
				played.insert(player.FindMove({}));
			player.KillEngine();
			Assert::IsTrue(played.size() > 1, L"always the same first move");
			for (const auto& move : played)
				Assert::IsTrue(find(sound.begin(), sound.end(), move) != sound.end(), wstring(move.begin(), move.end()).c_str());
		}

		TEST_METHOD(Opening_WithoutMultiPV_TheEnginesOwnMove)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "MultiPV");
			fake.UseAsTheEngine();
			ChessEnginePlayer player(Varied(), PositionMode::StartPos);
			Assert::IsFalse(player.FindMove(Play({})).empty());
			player.KillEngine();
			Assert::IsTrue(fake.Received("go movetime 700"));
		}

		TEST_METHOD(WithoutElo_NoReplacement_FullStrengthWithItsOpening)
		{
			const PlayStyle style = Varied().For(false);
			Assert::IsTrue(!style.UsesEngineElo() && !style.UsesPicker());
			Assert::AreEqual(700ll, (long long)style.ThinkTime().count());
			Assert::IsTrue(style.Opening().Covers(3) && !style.Opening().Covers(4));
		}

		TEST_METHOD(Taste_OnlyThePickers)
		{
			Assert::IsTrue(Varied().WithTaste(Attacker()).Taste().IsNone());
			Assert::IsFalse(PlayStyle::Picker(8, 8, 100, chrono::milliseconds(1500)).WithTaste(Attacker()).Taste().IsNone());
		}

		TEST_METHOD(Taste_KnowsTheKindsOfMoves)
		{
			Assert::AreEqual(40, Bonus(Attacker(), { "e2e4", "d7d5" }, "e4d5"), L"a capture");
			Assert::AreEqual(40, Bonus(Attacker(), { "e2e4", "a7a6", "e4e5", "d7d5" }, "e5d6"), L"en passant");
			Assert::AreEqual(50, Bonus(Attacker(), { "e2e4", "d7d5" }, "f1b5"), L"a check");
			Assert::AreEqual(90, Bonus(Attacker(), { "e2e4", "e7e5", "d1h5", "b8c6" }, "h5f7"), L"both");
			Assert::AreEqual(30, Bonus(Attacker(), { "e2e4" }, "e7e5"), L"a pawn advance, Black's too");
			Assert::AreEqual(0, Bonus(Attacker(), {}, "e2e3"), L"a small pawn move");
			Assert::AreEqual(0, Bonus(Attacker(), {}, "g1f3"));
			Assert::AreEqual(30, Bonus(Calm(), {}, "g1f3"), L"a quiet move");
			Assert::AreEqual(0, Bonus(Calm(), {}, "e2e4"));
			Assert::AreEqual(60, Bonus(Calm(), { "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5" }, "e1g1"), L"castling");
			Assert::AreEqual(20, Bonus(Attacker(), { "e2e4", "d7d5" }, "e4d5", 20), L"never above the temperature");
			Assert::AreEqual(MoveTaste::MaxBonusCp, Bonus(MoveTaste().Captures(900), { "e2e4", "d7d5" }, "e4d5", 250));
		}

		TEST_METHOD(Taste_Chess960Castling)
		{
			const auto start = StartPosition::Chess960(3); // f1 king, g1 rook
			Game game;
			game.Restart(true, start);
			for (const auto& m : { "e2e4", "e7e5" })
				game.DoMove(Move::Parse(m));
			vector<EngineCandidate> candidates = { { "f1g1", 0 }, { "a2a3", 0 } };
			ChessEnginePlayer::AddTaste(candidates, Calm(), 100, game.GetGameRecord(), start);
			Assert::AreEqual(60, candidates[0].BonusCp, L"the king onto its rook is castling, not a capture");
			Assert::AreEqual(30, candidates[1].BonusCp);
		}

		TEST_METHOD(Taste_ChangesTheChoiceBetweenNearEqualMoves)
		{
			const auto history = Play({ "e2e4", "d7d5" });
			vector<EngineCandidate> candidates = { { "b1c3", 30 }, { "e4d5", 20 } };
			Assert::IsTrue(Picks(candidates, 100, "e4d5") < 500);
			ChessEnginePlayer::AddTaste(candidates, Attacker(), 100, history);
			Assert::IsTrue(Picks(candidates, 100, "e4d5") > 500);
		}

		TEST_METHOD(Taste_NeverPrefersAMoveThatLosesAPiece)
		{
			const auto history = Play({ "e2e4", "e7e5", "f1c4", "b8c6" });
			const auto greedy = MoveTaste().Captures(900).Checks(900);
			for (int temperatureCp : { 20, 100, 250 }) {
				vector<EngineCandidate> plain = { { "g1f3", 30 }, { "c4f7", -270 } }, liked = plain;
				ChessEnginePlayer::AddTaste(liked, greedy, temperatureCp, history);
				const int before = Picks(plain, temperatureCp, "c4f7"), after = Picks(liked, temperatureCp, "c4f7");
				Assert::IsTrue(after >= before && after < 400, to_wstring(after).c_str());
			}
		}

		TEST_METHOD(Taste_LeavesMatesAlone)
		{
			vector<EngineCandidate> candidates = { { "mate", MateScoreCp - 1 }, { "liked", 100, MoveTaste::MaxBonusCp } };
			Assert::AreEqual(1000, Picks(candidates, 20, "mate"));
		}

		// A network's policy (Maia on Lc0), which writes a castling as the king onto its rook.
		TEST_METHOD(Policy_PlaysTheNetworksMove_CastlingInOurNotation)
		{
			FakeUciRun fake;
			fake.UseAsTheEngine();
			fake.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			fake.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength");
			fake.SetForThisCopy("FAKEUCI_MOVES", "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1");
			const string network = fake.WriteNetwork("maia-1100.pb.gz");
			ChessEnginePlayer player(PlayStyle::NetworkPolicy(10, 5).Named("Maia").WithNetwork(network), PositionMode::StartPos);
			Assert::AreEqual(string("e1g1"), player.FindMove(Play({ "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5" }), chrono::milliseconds(50)));
			const string described = player.Describe();
			Assert::IsTrue(described.find("Maia (the engine has no UCI_Elo), the policy of " + network) != string::npos,
				wstring(described.begin(), described.end()).c_str());
			player.KillEngine();
			Assert::IsTrue(fake.Received("setoption name WeightsFile value " + network));
			Assert::IsFalse(fake.ReceivedAnyStartingWith("go movetime"), L"no search");
		}

		TEST_METHOD(Policy_WithOwnCastling)
		{
			const auto open = Play({ "e2e4", "e7e5", "g1f3", "g8f6", "f1c4", "f8c5", "b1c3", "b8c6", "d2d3", "d7d6",
			                         "c1e3", "c8e6", "d1d2", "d8d7" }); // both sides may castle either way
			Assert::AreEqual(string("e1g1"), ChessEnginePlayer::WithOwnCastling("e1h1", open));
			Assert::AreEqual(string("e1c1"), ChessEnginePlayer::WithOwnCastling("e1a1", open));
			Assert::AreEqual(string("e1g1"), ChessEnginePlayer::WithOwnCastling("e1g1", open), L"written so already");
			Assert::AreEqual(string("h1g1"), ChessEnginePlayer::WithOwnCastling("h1g1", open), L"a rook's move");
			auto black = open;
			black = Play({ "e2e4", "e7e5", "g1f3", "g8f6", "f1c4", "f8c5", "b1c3", "b8c6", "d2d3", "d7d6",
			               "c1e3", "c8e6", "d1d2", "d8d7", "a2a3" });
			Assert::AreEqual(string("e8g8"), ChessEnginePlayer::WithOwnCastling("e8h8", black));
			Assert::AreEqual(string("e8c8"), ChessEnginePlayer::WithOwnCastling("e8a8", black));
		}

		TEST_METHOD(Policy_DrawnInTheOpeningOnly)
		{
			const PlayStyle style = PlayStyle::NetworkPolicy(10, 5);
			Assert::AreEqual(5.0, style.MinPercentAt(9));
			Assert::IsTrue(style.MinPercentAt(10) > 100, L"then the likeliest");
			Assert::IsTrue(style.For(false).UsesPolicy(), L"Lc0 has no UCI_Elo");
		}
	};
}
