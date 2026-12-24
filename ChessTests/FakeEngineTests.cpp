#include "stdafx.h"
#include <CppUnitTest.h>
#include <algorithm>
#include <sstream>
#include "../FakeUci/fakeengine.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace ChessTests {

// FakeUci (BL-05 step 3): the UI tests' stand-in engine. Its moves must be legal and the same every
// time: the scripted game's move when legal, else the first legal move by its UCI text.
TEST_CLASS(FakeEngineTests)
{
    static bool Has(const std::vector<std::string>& moves, const std::string& move)
    {
        return std::find(moves.begin(), moves.end(), move) != moves.end();
    }

public:
    TEST_METHOD(StartPosition_TwentyMoves_FirstByText)
    {
        FakeEngine engine({}, 0);
        const auto moves = engine.LegalMoves();
        Assert::AreEqual(size_t(20), moves.size());
        Assert::AreEqual(std::string("a2a3"), engine.ChooseMove());
    }

    TEST_METHOD(Script_PlaysTheGamesMoveAtItsPly)
    {
        FakeEngine engine({ "e2e4", "e7e5", "g1f3", "b8c6" }, 0);
        Assert::IsTrue(engine.Play("e2e4"));
        Assert::AreEqual(std::string("e7e5"), engine.ChooseMove());
        Assert::IsTrue(engine.Play("e7e5"));
        Assert::IsTrue(engine.Play("g1f3"));
        Assert::AreEqual(3, engine.Ply());
        Assert::AreEqual(std::string("b8c6"), engine.ChooseMove());
    }

    TEST_METHOD(Script_IllegalThere_FirstLegalInstead)
    {
        FakeEngine engine({ "e2e4", "e2e4" }, 0); // the second isn't Black's move
        Assert::IsTrue(engine.Play("e2e4"));
        Assert::AreEqual(std::string("a7a5"), engine.ChooseMove());
    }

    TEST_METHOD(IllegalMove_NotPlayed)
    {
        FakeEngine engine({}, 0);
        Assert::IsFalse(engine.Play("e2e5"));
        Assert::IsFalse(engine.Play("e7e5")); // White to move
        Assert::AreEqual(0, engine.Ply());
    }

    TEST_METHOD(Fen_SideToMoveAndPly)
    {
        FakeEngine engine({}, 0);
        Assert::IsTrue(engine.SetFen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"));
        Assert::AreEqual(1, engine.Ply());
        const auto moves = engine.LegalMoves();
        Assert::IsTrue(Has(moves, "e7e5"));
        Assert::IsFalse(Has(moves, "d2d4"));
        Assert::IsTrue(engine.SetFen("4k3/8/8/8/8/8/8/4K3 w - - 0 31"));
        Assert::AreEqual(60, engine.Ply());
    }

    TEST_METHOD(Fen_CastlingOnlyWhereTheFenAllows)
    {
        FakeEngine engine({}, 0);
        Assert::IsTrue(engine.SetFen("r3k2r/8/8/8/8/8/8/R3K2R w Kq - 0 1"));
        Assert::IsTrue(Has(engine.LegalMoves(), "e1g1"));
        Assert::IsFalse(Has(engine.LegalMoves(), "e1c1"));
        Assert::IsTrue(engine.Play("e1g1"));
        Assert::IsTrue(Has(engine.LegalMoves(), "e8c8"));
        Assert::IsFalse(Has(engine.LegalMoves(), "e8g8"));
    }

    TEST_METHOD(Fen_EnPassantFromItsSquare)
    {
        FakeEngine engine({}, 0);
        Assert::IsTrue(engine.SetFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2"));
        Assert::IsTrue(Has(engine.LegalMoves(), "e5d6"));
        Assert::IsTrue(engine.SetFen("4k3/8/8/3pP3/8/8/8/4K3 w - - 0 2"));
        Assert::IsFalse(Has(engine.LegalMoves(), "e5d6"));
    }

    TEST_METHOD(Promotion_NamesItsPiece)
    {
        FakeEngine engine({}, 0);
        Assert::IsTrue(engine.SetFen("8/P7/8/8/8/8/8/k6K w - - 0 1"));
        Assert::IsTrue(Has(engine.LegalMoves(), "a7a8q"));
        Assert::IsFalse(engine.IsLegal("a7a8"));  // a promotion without its piece
        Assert::IsTrue(engine.IsLegal("a7a8n"));  // the player's own choice
        Assert::IsTrue(engine.Play("a7a8n"));
    }

    TEST_METHOD(Script_PromotionWithoutItsPiece_AQueen)
    {
        FakeEngine engine({ "a7a8" }, 0);
        Assert::IsTrue(engine.SetFen("8/P7/8/8/8/8/8/k6K w - - 0 1"));
        Assert::AreEqual(std::string("a7a8q"), engine.ChooseMove());
    }

    TEST_METHOD(Mated_NoMove)
    {
        FakeEngine engine({}, 0);
        for (const char* move : { "f2f3", "e7e5", "g2g4", "d8h4" })
            Assert::IsTrue(engine.Play(move));
        Assert::IsTrue(engine.LegalMoves().empty());
        Assert::AreEqual(std::string(), engine.ChooseMove());
    }

    // BL-19 step 6: the score an analysis reads, the mover's material after its move, or a mate.
    TEST_METHOD(Score_MaterialAfterItsMove)
    {
        FakeEngine engine({}, 0);
        for (const char* move : { "e2e4", "d7d5" })
            Assert::IsTrue(engine.Play(move));
        Assert::AreEqual(0, engine.Material());
        Assert::AreEqual(std::string("cp 100"), engine.ScoreOf("e4d5"));
        Assert::AreEqual(std::string("cp 0"), engine.ScoreOf("a2a3"));
        Assert::AreEqual(2, engine.Ply()); // the position is as it was
        Assert::AreEqual(0, engine.Material());
    }

    TEST_METHOD(Score_MateIsMateOne)
    {
        FakeEngine engine({ "f2f3", "e7e5", "g2g4", "d8h4" }, 0);
        std::istringstream in("position startpos moves f2f3 e7e5 g2g4\ngo depth 14\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        Assert::IsTrue(out.str().find("info depth 1 multipv 1 score mate 1 pv d8h4") != std::string::npos);
    }

    // LI-01A: in Chess960 castling is the king onto its own rook (#3 BQNNRKRB: king f1, rook g1).
    TEST_METHOD(Chess960_CastlesAsTheKingOntoItsRook)
    {
        FakeEngine engine({}, 0);
        engine.SetChess960(true);
        engine.SetStartPosition(Chess::StartPosition::Chess960(3));
        Assert::IsTrue(Has(engine.LegalMoves(), "f1g1"));
        Assert::IsTrue(engine.Play("f1g1"));
        Assert::IsTrue(Has(engine.LegalMoves(), "f8g8"));
    }

    // As the app talks to it in a Chess960 game: UCI_Chess960, then the start FEN and every move.
    TEST_METHOD(Chess960_Protocol)
    {
        FakeEngine engine({}, 0);
        std::istringstream in("uci\nsetoption name UCI_Chess960 value true\n"
                              "position fen " + Chess::StartPosition::Chess960(3).Fen() + " moves f1g1\nmoves\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("option name UCI_Chess960 type check default false") != std::string::npos);
        Assert::IsTrue(text.find(" f8g8 ") != std::string::npos, L"Black may castle too");
        Assert::IsTrue(text.find("(ply 1)") != std::string::npos, L"White's castling was played");
    }

    TEST_METHOD(Protocol_AsTheAppTalksToIt)
    {
        FakeEngine engine({ "e2e4", "c7c5" }, 0);
        std::istringstream in("uci\nisready\nsetoption name MultiPV value 3\nucinewgame\n"
                              "position startpos moves e2e4\ngo depth 5\nquit\nisready\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("option name UCI_Elo") != std::string::npos);
        Assert::IsTrue(text.find("uciok") != std::string::npos);
        Assert::IsTrue(text.find("info depth 1 multipv 1 score cp 0 pv c7c5") != std::string::npos);
        Assert::IsTrue(text.find("bestmove c7c5") != std::string::npos);
        Assert::AreEqual(text.find("readyok"), text.rfind("readyok")); // one: nothing is read after quit
    }

    // BL-06: an engine without a strength limit, MultiPV or Chess960 (Lc0 has no UCI_Elo).
    TEST_METHOD(LeftOut_NotListed_AndSettingThemDoesNothing)
    {
        FakeEngine engine({}, 0);
        engine.LeaveOut({ "UCI_Elo", "UCI_LimitStrength", "UCI_Chess960" });
        std::istringstream in("uci\nsetoption name UCI_Chess960 value true\nposition startpos\nmoves\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("UCI_Elo") == std::string::npos);
        Assert::IsTrue(text.find("UCI_LimitStrength") == std::string::npos);
        Assert::IsTrue(text.find("UCI_Chess960") == std::string::npos);
        Assert::IsTrue(text.find("option name MultiPV") != std::string::npos, L"the others stay");
        Assert::IsTrue(text.find(" e2e4 ") != std::string::npos, L"a standard start: Chess960 wasn't switched on");
    }

    TEST_METHOD(EloRange_AsGiven)
    {
        FakeEngine engine({}, 0);
        engine.SetEloRange(1500, 2800);
        std::istringstream in("uci\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        Assert::IsTrue(out.str().find("option name UCI_Elo type spin default 1500 min 1500 max 2800") != std::string::npos);
    }

    TEST_METHOD(Banner_BeforeIdName)
    {
        FakeEngine engine({}, 0);
        engine.SetBanner(true);
        std::istringstream in("uci\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("Search algorithm") < text.find("id name"));
    }

    TEST_METHOD(Log_EveryLineItIsSent)
    {
        FakeEngine engine({}, 0);
        std::istringstream in("uci\ngo depth 10 movetime 1000\nquit\n");
        std::ostringstream out, log;
        engine.Run(in, out, &log);
        Assert::AreEqual(std::string("uci\ngo depth 10 movetime 1000\nquit\n"), log.str());
    }

    // BL-54: network files as Lc0 plays with them: the policy lines (castling the king onto its rook), and an error
    // for the position and the go when the file can't be read.
    TEST_METHOD(Networks_PolicyAndErrors)
    {
        FakeEngine engine({ "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1" }, 0);
        engine.SetTakesNetworks(true);
        std::istringstream in("uci\nsetoption name VerboseMoveStats value true\n"
                              "position startpos moves e2e4 e7e5 g1f3 b8c6 f1c4 f8c5\ngo nodes 1\n"
                              "setoption name WeightsFile value C:\\not there\\net.pb.gz\nposition startpos\ngo nodes 1\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("option name WeightsFile type string default <autodiscover>") != std::string::npos);
        Assert::IsTrue(text.find("info string e1h1  (322 ) N:       0 (+ 0) (P: 90.00%)") != std::string::npos);
        Assert::IsTrue(text.find("bestmove e1g1") != std::string::npos, L"the bestmove in the usual notation");
        const std::string error = "error Cannot read weights from C:\\not there\\net.pb.gz\n";
        const size_t first = text.find(error);
        Assert::IsTrue(first != std::string::npos && text.find(error, first + 1) != std::string::npos, L"twice");
        Assert::AreEqual(text.find("bestmove"), text.rfind("bestmove"), L"no move with it");
    }

    // BL-06: Lc0's order of an info line's fields ("score" before "multipv"), and no "multipv" with MultiPV 1.
    TEST_METHOD(Lc0Info_ScoreBeforeMultiPv)
    {
        FakeEngine engine({ "e2e4" }, 0);
        engine.SetLc0Info(true);
        std::istringstream in("position startpos\ngo movetime 100\nsetoption name MultiPV value 3\ngo movetime 100\nquit\n");
        std::ostringstream out;
        engine.Run(in, out);
        const std::string text = out.str();
        Assert::IsTrue(text.find("info depth 1 seldepth 1 time 1 nodes 1 score cp 0 nps 1000 tbhits 0 pv e2e4\n") != std::string::npos,
            L"MultiPV 1: no multipv");
        Assert::IsTrue(text.find("score cp 0 nps 1000 tbhits 0 multipv 1 pv e2e4\n") != std::string::npos);
        Assert::IsTrue(text.find("score cp -20000 nps 1000 tbhits 0 multipv 3 pv ") != std::string::npos);
    }
};

}
