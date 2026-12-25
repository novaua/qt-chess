#include "stdafx.h"
#include <CppUnitTest.h>
#include <QCoreApplication>
#include <CppUnitTestAssert.h>
#include "ChessException.h"
#include "Move.h"
#include "Game.h"
#include "Serializer.h"
#include "LruCacheMap.hpp"
#include "UciConnector.h"
#include "FakeUciSupport.h"
#include <chrono>
#include <map>

namespace fs = std::filesystem;
using namespace Microsoft::VisualStudio::CppUnitTestFramework;

using namespace Chess;
using namespace std;

// QProcess requires a QCoreApplication; the VS test runner doesn't create one.
static int   s_argc = 0;
static char* s_argv[] = { nullptr };
static std::unique_ptr<QCoreApplication> s_app;

TEST_MODULE_INITIALIZE(ModuleSetup)
{
	if (!QCoreApplication::instance())
		s_app = std::make_unique<QCoreApplication>(s_argc, s_argv);
}

TEST_MODULE_CLEANUP(ModuleTeardown)
{
	s_app.reset();
}

namespace ConnectorTests
{
	TEST_CLASS(BasicTests)
	{
		UciConnectorAPtr _connector;
	public:
		TEST_METHOD_INITIALIZE(initTests)
		{
			_connector = std::make_shared<UciConnector>();
			_connector->Init();
		}

		// Every UciConnector (its QProcess and the engine process) must be gone before
		// TEST_MODULE_CLEANUP destroys the QCoreApplication; a QProcess that outlives it makes
		// the test host crash with an access violation.
		TEST_METHOD_CLEANUP(teardownTests)
		{
			_connector.reset();
		}

		TEST_METHOD(MainInit_IsGoood_Test)
		{
			UciConnector conn;

			conn.Init();

			Assert::IsTrue(conn.IsInitialized());
			Assert::IsTrue(conn.GetOption("id").find("Stockfish") != string::npos);
		}

		TEST_METHOD(MainInit_Options_Test)
		{
			Assert::IsTrue(_connector->GetOptions().size() > 1);
		}

		TEST_METHOD(MakeMove_Test)
		{
			auto response = _connector->GetEngineMove({ {}, { "e2e4",  "e7e5" , "b1c3" } }, chrono::seconds(1));

			Assert::IsFalse(response.BestMove.empty());
			Assert::IsFalse(response.Ponder.empty());
		}

		TEST_METHOD(SetDifficulty_Boundaries_Test)
		{
			_connector->SetDifficulty(1000); // below supported range, should clamp to 1320
			Assert::AreEqual(string("true"), _connector->GetOption("UCI_LimitStrength"),
				L"Setting difficulty should enable UCI_LimitStrength");
			Assert::AreEqual(string("1320"), _connector->GetOption("UCI_Elo"),
				L"Elo below the supported range should clamp to 1320");

			_connector->SetDifficulty(5000); // above supported range, should clamp to 3190
			Assert::AreEqual(string("3190"), _connector->GetOption("UCI_Elo"),
				L"Elo above the supported range should clamp to 3190");

			_connector->SetDifficulty(2255);
			Assert::AreEqual(string("2255"), _connector->GetOption("UCI_Elo"),
				L"Elo within the supported range should be reflected by GetOption");
		}

		TEST_METHOD(MakeMove_AfterDifficultySet_Test)
		{
			_connector->SetDifficulty(1320);
			Assert::AreEqual(string("1320"), _connector->GetOption("UCI_Elo"));

			auto response = _connector->GetEngineMove({ {}, { "e2e4", "e7e5", "b1c3" } }, chrono::milliseconds(2000));

			Assert::IsFalse(response.BestMove.empty(),
				L"Engine must return a move at low difficulty");
		}

		TEST_METHOD(GetCandidateMoves_ReturnsRequestedCount_BestFirst_Test)
		{
			auto candidates = _connector->GetCandidateMoves({ {}, { "e2e4", "e7e5" } }, 8, 6);

			Assert::AreEqual(size_t(8), candidates.size());
			for (size_t i = 1; i < candidates.size(); ++i)
				Assert::IsTrue(candidates[i - 1].ScoreCp >= candidates[i].ScoreCp,
					L"Candidates must be ordered best first");
		}

		TEST_METHOD(GetCandidateMoves_MateInOne_ScoredAsMate_Test)
		{
			// White to move: Qh5xf7# after 1.e4 e5 2.Qh5 Nc6 3.Bc4 Nf6??
			auto candidates = _connector->GetCandidateMoves(
				{ {}, { "e2e4", "e7e5", "d1h5", "b8c6", "f1c4", "g8f6" } }, 4, 6);

			Assert::AreEqual(string("h5f7"), candidates[0].Move);
			Assert::AreEqual(MateScoreCp - 1, candidates[0].ScoreCp);
		}

		// LI-01A: with UCI_Chess960 Stockfish's root moves are exactly ours in a Chess960 position, castling
		// written as the king onto its own rook (#3 BQNNRKRB: king f1, rook g1, O-O at once).
		TEST_METHOD(Chess960_TheEnginesMovesAreOurs_Test)
		{
			auto ourMoves = [](const vector<string>& moves) {
				Game game;
				game.Restart(true, StartPosition::Chess960(3));
				for (const auto& m : moves)
					game.DoMove(Move::Parse(m));
				set<string> legal;
				for (int square = 0; square < BpMax; ++square)
					for (const auto& m : game.GetAllowedMoves(square))
						legal.insert(BoardPositionToString(m.From) + BoardPositionToString(m.To));
				return legal;
			};
			auto enginesMoves = [this](const vector<string>& moves) {
				set<string> root;
				for (const auto& c : _connector->GetCandidateMoves({ StartPosition::Chess960(3).Fen(), moves }, 100, 1))
					root.insert(c.Move);
				return root;
			};

			_connector->SetChess960(true);
			Assert::AreEqual(string("true"), _connector->GetOption("UCI_Chess960"));
			const auto white = enginesMoves({});
			Assert::IsTrue(white.count("f1g1") == 1, L"O-O as the king onto its rook");
			Assert::IsTrue(ourMoves({}) == white, L"White's first moves");
			const auto black = enginesMoves({ "f1g1" });
			Assert::IsTrue(black.count("f8g8") == 1);
			Assert::IsTrue(ourMoves({ "f1g1" }) == black, L"Black's after White castled");
		}

		TEST_METHOD(SetChess960_OffWhenNeverOn_SendsNothing_Test)
		{
			const auto before = _connector->GetOption("UCI_Chess960");
			_connector->SetChess960(false);
			Assert::AreEqual(before, _connector->GetOption("UCI_Chess960"), L"not set: the engine's default");
			_connector->SetChess960(true);
			_connector->SetChess960(false);
			Assert::AreEqual(string("false"), _connector->GetOption("UCI_Chess960"));
		}

		TEST_METHOD(GetCandidateMoves_GameOver_ReturnsNone_Test)
		{
			auto candidates = _connector->GetCandidateMoves({ {}, { "f2f3", "e7e6", "g2g4", "d8h4" } }, 4, 6);

			Assert::AreEqual(size_t(1), candidates.size());
			Assert::AreEqual(string("(none)"), candidates[0].Move);
		}

		TEST_METHOD(PickWeakMove_LowTemperature_AlwaysPicksBest_Test)
		{
			std::mt19937 rng(42);
			std::vector<EngineCandidate> candidates = { { "a", 50 }, { "b", -250 }, { "c", -900 } };

			for (int i = 0; i < 200; ++i)
				Assert::AreEqual(string("a"), PickWeakMove(candidates, 1, rng));
		}

		TEST_METHOD(PickWeakMove_HighTemperature_SometimesBlunders_Test)
		{
			std::mt19937 rng(42);
			std::vector<EngineCandidate> candidates = { { "a", 50 }, { "b", 30 }, { "c", -300 } };

			int blunders = 0;
			for (int i = 0; i < 1000; ++i)
				blunders += PickWeakMove(candidates, 250, rng) == "c";

			// weight of "c" is exp(-350/250) ≈ 0.25 against ≈ 1.92 for the other two: ~11%
			Assert::IsTrue(blunders > 50 && blunders < 200);
		}

		TEST_METHOD(PickWeakMove_FarAhead_StillPrefersBest_Test)
		{
			// Scores far above any clamp must still be told apart, or a winning robot plays aimlessly.
			std::mt19937 rng(42);
			std::vector<EngineCandidate> candidates = { { "a", 2500 }, { "b", 1600 } };

			int best = 0;
			for (int i = 0; i < 1000; ++i)
				best += PickWeakMove(candidates, 100, rng) == "a";

			Assert::IsTrue(best >= 990);
		}

		TEST_METHOD(PickWeakMove_PrefersShorterMate_Test)
		{
			std::mt19937 rng(42);
			std::vector<EngineCandidate> candidates = { { "mate5", MateScoreCp - 5 }, { "mate1", MateScoreCp - 1 } };

			for (int i = 0; i < 200; ++i)
				Assert::AreEqual(string("mate1"), PickWeakMove(candidates, 1, rng));
		}

		TEST_METHOD(PickWeakMove_CanMissMate_Test)
		{
			std::mt19937 rng(42);
			std::vector<EngineCandidate> candidates = { { "mate", MateScoreCp - 1 }, { "quiet", 1000 } };

			int missed = 0;
			for (int i = 0; i < 1000; ++i)
				missed += PickWeakMove(candidates, 250, rng) == "quiet";

			Assert::IsTrue(missed > 0, L"Mate is clamped to a big advantage, so a weak player can miss it");
		}

		TEST_METHOD(Init_AfterEngineKilled_RestartsEngine_Test)
		{
			// Stockfish 18+ exits on an illegal move in "position ... moves"; Init() must be
			// able to bring up a fresh process on the same connector.
			_connector->Kill();
			_connector->Init();

			Assert::IsTrue(_connector->IsRunning());
			Assert::IsTrue(_connector->IsInitialized());

			auto response = _connector->GetEngineMove({ {}, { "e2e4", "e7e5" } }, chrono::milliseconds(500));
			Assert::IsFalse(response.BestMove.empty(), L"Restarted engine must answer");
		}

		// Kill() terminates the process behind QProcess's back; IsRunning() must say so at once, or
		// ChessEnginePlayer::FindMove would send the next request to the dead process instead of
		// restarting it (BL-15 review addendum).
		TEST_METHOD(IsRunning_IsFalseRightAfterKill_Test)
		{
			Assert::IsTrue(_connector->IsRunning());
			_connector->Kill();
			Assert::IsFalse(_connector->IsRunning());

			_connector->Init(); // the recovery FindMove() does
			Assert::IsTrue(_connector->IsRunning());
		}

		TEST_METHOD(DebugState_AfterEngineDied_DescribesRequestAndProcess_Test)
		{
			_connector->Kill();
			bool threw = false;
			try {
				_connector->GetEngineMove({ {}, { "e2e4" } }, chrono::milliseconds(200));
			}
			catch (const std::logic_error&) {
				threw = true;
			}
			Assert::IsTrue(threw, L"A dead engine cannot answer");

			auto state = _connector->DebugState();
			Logger::WriteMessage(state.c_str());

			Assert::IsTrue(state.find("engine: ") != string::npos);
			Assert::IsTrue(state.find("process: not running") != string::npos);
			Assert::IsTrue(state.find(">> position startpos moves e2e4") != string::npos,
				L"The failed request must be in the traffic log");
			Assert::IsTrue(state.find("engine process is not running") != string::npos);
		}

		TEST_METHOD(Checkmate_Detection_Test)
		{
			_connector->SetDifficulty(1320);
			Assert::AreEqual(string("1320"), _connector->GetOption("UCI_Elo"));

			auto response = _connector->GetEngineMove({ {}, { "f2f3", "e7e6", "g2g4", "d8h4"} }, chrono::milliseconds(500));

			Assert::AreEqual(string("(none)"), response.BestMove,
				L"Engine must return a move at low difficulty");
		}

		TEST_METHOD(PawnPromotion_Detection_Test)
		{
			// Black to move with a pawn on e2 that can promote (e1 or exf1). The move list
			// must be legal: a promotion without its piece letter ("e2f1") is rejected, and
			// Stockfish 18+ exits on it instead of ignoring it.
			_connector->SetDifficulty(3190);
			Assert::AreEqual(string("3190"), _connector->GetOption("UCI_Elo"));

			auto moves1 = std::vector<std::string>{
				 "h2h3",
				 "e3e2", "b3b4",
				 "f4e3", "e2e3",
				 "e5f4", "h3f4",
				 "d7d5", "b2b3",
				 "b8c6", "c2c3",
				 "g8f6", "g1h3",
				 "e7e5", "f2f3"
			};

			std::ranges::reverse(moves1);

			auto response = _connector->GetEngineMove({ {}, moves1 }, chrono::milliseconds(500));
			auto move = Move::Parse(response.BestMove);

			Assert::AreNotEqual<int>(move.PromotedTo.Type, PieceTypes::EMPTY, L"Likely promoted!");
		}
	};
	// BL-06: any UCI engine, by its path: FakeUci copied into a folder of its own, as an engine the user added.
	TEST_CLASS(AnyEngineTests)
	{
		static void Start(UciConnector& conn, const FakeUciRun& fake)
		{
			Assert::IsTrue(fake.IsReady(), L"FakeUci.exe is built next to the tests");
			conn.Init();
			Assert::IsTrue(conn.IsInitialized());
		}

	public:
		TEST_METHOD(Init_ByPath_StartsThatEngine_InItsOwnFolder)
		{
			FakeUciRun fake;
			{
				UciConnector conn(fake.Exe());
				Start(conn, fake);
				Assert::IsTrue(conn.GetOption("id").find("FakeUci") != string::npos, L"that engine, not Stockfish");
				Assert::AreEqual(fake.Exe(), conn.EnginePath());
			}
			const string log = fake.Log();
			const string cwd = log.substr(0, log.find('\n'));
			Assert::IsTrue(cwd.rfind("cwd ", 0) == 0);
			Assert::IsTrue(cwd.find(fake.FolderName().toStdString()) != string::npos, L"started in the engine's folder");
		}

		TEST_METHOD(Init_ByPath_Missing_Throws)
		{
			UciConnector conn("C:\\no such folder\\lc0.exe");
			bool threw = false;
			try { conn.Init(); }
			catch (const std::runtime_error& e) {
				threw = string(e.what()).find("lc0.exe") != string::npos;
			}
			Assert::IsTrue(threw, L"says which engine isn't there");
		}

		TEST_METHOD(Options_TypesDefaultsAndRanges)
		{
			FakeUciRun fake;
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			const UciOption* elo = conn.Option("UCI_Elo");
			Assert::IsNotNull(elo);
			Assert::AreEqual(string("spin"), elo->Type());
			Assert::IsTrue(elo->HasRange());
			Assert::AreEqual(1320, elo->Min());
			Assert::AreEqual(3190, elo->Max());
			const UciOption* chess960 = conn.Option("UCI_Chess960");
			Assert::IsNotNull(chess960);
			Assert::AreEqual(string("check"), chess960->Type());
			Assert::AreEqual(string("false"), chess960->Default());
			Assert::IsFalse(chess960->HasRange());
			Assert::IsNull(conn.Option("Hash"));
			Assert::IsTrue(conn.HasStrengthLimit());
			Assert::IsTrue(conn.PlaysChess960());
		}

		TEST_METHOD(Option_StringAndComboLines)
		{
			const UciOption weights("string default <autodiscover>");
			Assert::AreEqual(string("string"), weights.Type());
			Assert::AreEqual(string("<autodiscover>"), weights.Default());
			const UciOption empty("string default ");
			Assert::AreEqual(string(""), empty.Default());
			const UciOption backend("combo default blas var blas var eigen");
			Assert::AreEqual(string("blas"), backend.Default());
			const UciOption threads("spin default 0 min 0 max 128");
			Assert::IsTrue(threads.HasRange());
			Assert::AreEqual(128, threads.Max());
		}

		TEST_METHOD(WithoutUciElo_NoStrengthLimit)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength UCI_Chess960");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			Assert::IsFalse(conn.HasStrengthLimit());
			Assert::IsFalse(conn.PlaysChess960());
			Assert::IsTrue(conn.HasOption("MultiPV"));
			bool threw = false;
			try { conn.SetDifficulty(1500); }
			catch (const std::exception&) { threw = true; }
			Assert::IsTrue(threw, L"no Elo can be asked of it");
		}

		TEST_METHOD(SetDifficulty_ClampsToTheEnginesRange)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_ELO_RANGE", "1500 2800");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			conn.SetDifficulty(1320);
			Assert::AreEqual(string("1500"), conn.GetOption("UCI_Elo"), L"below its range: its lowest");
			conn.SetDifficulty(3190);
			Assert::AreEqual(string("2800"), conn.GetOption("UCI_Elo"), L"above its range: its highest");
			conn.SetDifficulty(2000);
			Assert::AreEqual(string("2000"), conn.GetOption("UCI_Elo"));
		}

		TEST_METHOD(Banner_BeforeIdName_IdStillRead)
		{
			FakeUciRun fake;
			fake.Set("FAKEUCI_BANNER", "1");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			Assert::AreEqual(string("FakeUci (Chess++ tests)"), conn.GetOption("id"));
			Assert::IsTrue(conn.HasOption("UCI_Elo"));
		}

		TEST_METHOD(GetCandidateMoves_TimeCap_DepthAndMovetime)
		{
			FakeUciRun fake;
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			Assert::AreEqual(size_t(1), conn.GetCandidateMoves({ {}, { "e2e4" } }, 1, 10, chrono::milliseconds(1000)).size());
			conn.GetCandidateMoves({ {}, { "e2e4" } }, 1, 12);
			Assert::IsTrue(fake.Received("go depth 10 movetime 1000"), L"stops at the depth or the time");
			Assert::IsTrue(fake.Received("go depth 12"), L"no cap: the depth alone, as before");
		}

		// BL-06: Lc0 puts "score" before "multipv" (and leaves "multipv" out with MultiPV 1). Read in Stockfish's
		// order only, its three lines came back as one, the best move scored 0: the check refused Lc0, the weak
		// levels played its best move and the analysis scored every position 0.
		TEST_METHOD(GetCandidateMoves_Lc0sOrderOfFields)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_INFO", "lc0");
			fake.SetForThisCopy("FAKEUCI_MOVES", "e2e4 d7d5 e4d5");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			const auto three = conn.GetCandidateMoves({ {}, { "e2e4", "d7d5" } }, 3, 10, chrono::milliseconds(500));
			Assert::AreEqual(size_t(3), three.size());
			Assert::AreEqual(string("e4d5"), three[0].Move);
			Assert::AreEqual(100, three[0].ScoreCp, L"a pawn taken: its score, not 0");
			Assert::AreEqual(-20000, three[1].ScoreCp);
			Assert::AreNotEqual(three[1].Move, three[2].Move);
			const auto one = conn.GetCandidateMoves({ {}, { "e2e4", "d7d5" } }, 1, 10, chrono::milliseconds(500));
			Assert::AreEqual(size_t(1), one.size());
			Assert::AreEqual(string("e4d5"), one[0].Move);
			Assert::AreEqual(100, one[0].ScoreCp, L"no multipv field with MultiPV 1: rank 1");
		}

		// BL-54: a network's policy, without a search: every legal move, the likeliest first.
		TEST_METHOD(GetPolicyMoves_TheLikeliestFirst)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			fake.SetForThisCopy("FAKEUCI_MOVES", "e2e4 c7c5");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			Assert::IsTrue(conn.TakesNetworks());
			const string network = fake.WriteNetwork("a net.pb.gz");
			conn.SetNetwork(network);
			const auto moves = conn.GetPolicyMoves({ {}, { "e2e4" } });
			Assert::AreEqual(size_t(20), moves.size());
			Assert::AreEqual(string("c7c5"), moves[0].Move());
			Assert::AreEqual(90.0, moves[0].Percent());
			Assert::AreEqual(0.5, moves[1].Percent());
			Assert::IsTrue(fake.Received("setoption name WeightsFile value " + network));
			Assert::IsTrue(fake.Received("setoption name PolicyTemperature value 1.0"));
			Assert::IsTrue(fake.Received("go nodes 1"));
		}

		// BL-53: Lc0 doesn't find the network beside it in a folder whose letters the code page lacks: it is named.
		TEST_METHOD(OwnNetwork_NamedOnlyInAFolderTheEngineCantRead)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			fake.WriteNetwork("own.pb.gz");
			UciConnector plain(fake.Exe());
			plain.Init();
			Assert::IsTrue(plain.IsInitialized());
			Assert::IsFalse(fake.ReceivedAnyStartingWith("setoption name WeightsFile"));

			// An e with an acute and a Cyrillic letter: no code page but UTF-8 has both.
			const QString folder = fake.Folder() + QStringLiteral("/net ") + QChar(u'\u00e9') + QChar(u'\u0436');
			QDir().mkpath(folder);
			for (const char* file : { "FakeUci.exe", "fakeuci.env", "own.pb.gz" })
				Assert::IsTrue(QFile::copy(fake.Folder() + "/" + file, folder + "/" + file));
			UciConnector there(QDir::toNativeSeparators(folder + "/FakeUci.exe").toStdString());
			there.Init();
			Assert::IsTrue(there.IsInitialized());
			if (GetACP() != CP_UTF8)
				Assert::IsTrue(fake.Received("setoption name WeightsFile value own.pb.gz"));
			Assert::IsFalse(there.GetPolicyMoves({}).empty());
		}

		// A folder that isn't ASCII: the engine opens the file by the path as it gets it, in the code page.
		TEST_METHOD(SetNetwork_AFolderThatIsntAscii)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			// e with an acute, a Cyrillic letter: at most one of them is in this computer's code page.
			for (const char16_t letter : { u'\u00e9', u'\u0436' }) {
				const QString folder = QStringLiteral("net ") + QChar(letter);
				QDir(fake.Folder()).mkpath(folder);
				conn.SetNetwork(fake.WriteNetwork(folder + "/net.pb.gz"));
				try {
					Assert::IsFalse(conn.GetPolicyMoves({}).empty());
				} catch (const EngineError&) {
					// Neither in the code page nor with a short name (they can be off for a drive): nothing helps.
					const QString path = QDir(fake.Folder()).filePath(folder);
					wchar_t shortPath[MAX_PATH] = {};
					GetShortPathNameW(reinterpret_cast<LPCWSTR>(path.utf16()), shortPath, MAX_PATH);
					const QString s = QString::fromWCharArray(shortPath);
					Assert::IsTrue(QString::fromLocal8Bit(s.toLocal8Bit()) != s, L"it could have been opened");
				}
			}
		}

		// Lc0 says "error …" for the position and for the go, and never a bestmove: the wait ends at once with its
		// text, and nothing of it is left for the next search.
		TEST_METHOD(ABrokenNetwork_EndsAtOnceWithItsText)
		{
			FakeUciRun fake;
			fake.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			conn.SetNetwork(fake.WriteNetwork("broken.pb.gz", "broken"));
			const auto start = chrono::steady_clock::now();
			try {
				conn.GetPolicyMoves({});
				Assert::Fail(L"no error");
			} catch (const EngineError& e) {
				Assert::AreEqual(string("The file is truncated."), string(e.what()));
			}
			Assert::ExpectException<EngineError>([&] { conn.GetEngineMove({}, chrono::milliseconds(50)); }, L"any search");
			Assert::IsTrue(chrono::steady_clock::now() - start < chrono::seconds(5), L"not after a wait");
			conn.SetNetwork(fake.WriteNetwork("good.pb.gz"));
			Assert::AreEqual(90.0, conn.GetPolicyMoves({}).front().Percent());
		}

		TEST_METHOD(SetNetwork_AnEngineWithoutThem_Throws)
		{
			FakeUciRun fake;
			UciConnector conn(fake.Exe());
			Start(conn, fake);
			Assert::IsFalse(conn.TakesNetworks());
			Assert::ExpectException<std::runtime_error>([&] { conn.SetNetwork("net.pb.gz"); });
			const auto moves = conn.GetPolicyMoves({});
			Assert::AreEqual(size_t(1), moves.size(), L"its best move alone");
			Assert::AreEqual(0.0, moves[0].Percent());
		}
	};
}

namespace InfoLineTests
{
	// BL-54: lines of a real Lc0 v0.32.1 with VerboseMoveStats, and picking by them.
	TEST_CLASS(PolicyMoveTest)
	{
	public:
		TEST_METHOD(Lc0sLines)
		{
			const auto e4 = PolicyMove::FromInfoLine("info string e2e4  (322 ) N:       0 (+ 0) (P: 66.09%) (WL:  -.-----) (D: -.---) (M:  -.-) (Q:  0.04558) (U: 1.15332) (S:  1.19890) (V:  -.----) ");
			Assert::IsTrue(e4.has_value());
			Assert::AreEqual(string("e2e4"), e4->Move());
			Assert::AreEqual(66.09, e4->Percent());
			const auto queen = PolicyMove::FromInfoLine("info string a7a8q (1792) N:       0 (+ 0) (P: 91.33%) (WL:  -.-----)");
			Assert::AreEqual(string("a7a8q"), queen->Move());
			for (const char* other : { "info string node  (  20) N:       1 (+ 0) (P:  0.00%) (WL:  0.04324) (D: 0.037) (M:  0.0)",
			                           "info depth 1 seldepth 1 time 59 nodes 1 score cp 116 tbhits 0 pv e2e4",
			                           "info string NNUE evaluation using nn-1111cefa1111.nnue", "bestmove e2e4", "" })
				Assert::IsFalse(PolicyMove::FromInfoLine(other).has_value());
		}

		TEST_METHOD(PickByPolicy_AmongTheLikelyOnes)
		{
			const vector<PolicyMove> moves = { { "d2d4", 21 }, { "e2e4", 66 }, { "e2e3", 4.9 }, { "g1h3", 0 } };
			mt19937 rng(42);
			map<string, int> picked;
			for (int i = 0; i < 1000; ++i)
				++picked[PickByPolicy(moves, 5, rng)];
			Assert::AreEqual(size_t(2), picked.size(), L"none under 5 %");
			Assert::IsTrue(picked["e2e4"] > 700 && picked["d2d4"] > 180, L"as often as the network says");
			for (int i = 0; i < 100; ++i)
				Assert::AreEqual(string("e2e4"), PickByPolicy(moves, 101, rng), L"none has as much: the likeliest");
			Assert::AreEqual(string("a2a3"), PickByPolicy({ { "a2a3", 0 } }, 5, rng), L"an engine that doesn't tell");
		}
	};

	// BL-06: an info line read for its rank, score and first move, in any order of its fields.
	TEST_CLASS(UciInfoLineTest)
	{
	public:
		TEST_METHOD(StockfishsOrder)
		{
			const UciInfoLine line("info depth 18 seldepth 25 multipv 2 score cp -31 nodes 812345 nps 1203456 hashfull 301 tbhits 0 time 675 pv d7d5 e4d5 d8d5");
			Assert::IsTrue(line.IsResult());
			Assert::AreEqual(2, line.Rank());
			Assert::AreEqual(-31, line.ScoreCp());
			Assert::AreEqual(string("d7d5"), line.Move());
		}

		TEST_METHOD(Lc0sOrder)
		{
			const UciInfoLine line("info depth 3 seldepth 8 time 312 nodes 45 score cp 26 nps 159 tbhits 0 multipv 2 pv d2d4 g8f6 c2c4");
			Assert::IsTrue(line.IsResult());
			Assert::AreEqual(2, line.Rank());
			Assert::AreEqual(26, line.ScoreCp());
			Assert::AreEqual(string("d2d4"), line.Move());
			const UciInfoLine single("info depth 3 seldepth 8 time 312 nodes 45 score cp 26 nps 159 tbhits 0 pv e2e4 e7e5");
			Assert::IsTrue(single.IsResult());
			Assert::AreEqual(1, single.Rank(), L"no multipv: rank 1");
		}

		TEST_METHOD(MateScores)
		{
			Assert::AreEqual(MateScoreCp - 3, UciInfoLine("info depth 9 multipv 1 score mate 3 pv d1h5").ScoreCp());
			Assert::AreEqual(-MateScoreCp + 2, UciInfoLine("info depth 9 score mate -2 multipv 1 pv g1f3").ScoreCp());
		}

		TEST_METHOD(NotResults)
		{
			Assert::IsFalse(UciInfoLine("info depth 12 seldepth 14 multipv 1 score cp 40 lowerbound nodes 9 pv e2e4").IsResult(), L"a bound");
			Assert::IsFalse(UciInfoLine("info depth 12 seldepth 14 multipv 1 score cp 40 upperbound pv e2e4").IsResult(), L"a bound");
			Assert::IsFalse(UciInfoLine("info depth 5 currmove e2e4 currmovenumber 1").IsResult(), L"no score, no pv");
			Assert::IsFalse(UciInfoLine("info string NNUE evaluation using nn-1111cefa1111.nnue multipv 1 score cp 1 pv e2e4").IsResult());
			Assert::IsFalse(UciInfoLine("info depth 1 multipv 1 score cp 12").IsResult(), L"no pv");
			Assert::IsFalse(UciInfoLine("bestmove e2e4 ponder e7e5").IsResult());
			Assert::IsFalse(UciInfoLine("").IsResult());
		}
	};
}
