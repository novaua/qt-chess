#include "stdafx.h"
#include <CppUnitTest.h>
#include <algorithm>
#include <climits>
#include <sstream>
#include <string>
#include <vector>
#include "../ChessCore/Game.h"
#include "DrawReference.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace Chess;

namespace ChessTests {

// Game::FindDraw (CE-02): the draws that end a game by themselves.
TEST_CLASS(DrawTests)
{
    static void Play(Game& game, std::initializer_list<const char*> moves)
    {
        for (const char* move : moves)
            game.DoMove(Move::Parse(move));
    }
    static void AreEqual(DrawReason expected, Game& game, const wchar_t* message = nullptr)
    {
        Assert::AreEqual((int)expected, (int)game.FindDraw(), message);
    }

    // That many plies without a capture or a pawn move, each to the position seen least; only pieces standing
    // on `squares` move, and only to those.
    static void Shuffle(Game& game, int plies, const std::vector<int>& squares)
    {
        auto allowed = [&](int square) { return std::find(squares.begin(), squares.end(), square) != squares.end(); };
        for (int ply = 0; ply < plies; ++ply) {
            Move best{};
            int seen = INT_MAX;
            for (int from : squares) {
                if (game.GetPieceAt(from).Type == PAWN)
                    continue;
                for (const auto& move : game.GetAllowedMoves(from)) {
                    if (!allowed(move.To) || !game.GetPieceAt(move.To).IsEmpty())
                        continue;
                    game.DoMove(move);
                    const int count = game.GetRepetitionCount();
                    game.UndoMove();
                    if (count < seen) {
                        seen = count;
                        best = move;
                    }
                }
            }
            Assert::IsTrue(seen < 3, L"a move that doesn't repeat");
            game.DoMove(best);
        }
    }

public:
    TEST_METHOD(ThirdTime_IsARepetition)
    {
        Game game;
        game.Restart();
        Play(game, { "g1f3", "g8f6", "f3g1", "f6g8" });
        Assert::AreEqual(2, game.GetRepetitionCount(), L"the start position counts");
        Play(game, { "g1f3", "g8f6", "f3g1" });
        AreEqual(DrawReason::None, game);
        Play(game, { "f6g8" });
        Assert::AreEqual(3, game.GetRepetitionCount());
        AreEqual(DrawReason::Repetition, game);
        Assert::AreEqual(8, (int)game.GetGameRecord().size(), L"the game itself isn't touched");
        Assert::IsTrue(game.GetPieceAt(g1).Type == KNIGHT);
        game.UndoMove();
        AreEqual(DrawReason::None, game, L"taken back");
    }

    // The same pieces, but the kings have moved since: other castling rights, another position.
    TEST_METHOD(LostCastlingRights_AreAnotherPosition)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4", "e7e5", "e1e2", "e8e7", "e2e1", "e7e8", "e1e2", "e8e7", "e2e1", "e7e8" });
        Assert::AreEqual(2, game.GetRepetitionCount(), L"the board is there the third time, twice without the rights");
        Play(game, { "e1e2" });
        Assert::AreEqual(2, game.GetRepetitionCount(), L"Black could still castle the first time");
        Play(game, { "e8e7" });
        AreEqual(DrawReason::Repetition, game);
    }

    // After 2... d5 White can take en passant, once: that position doesn't come back.
    TEST_METHOD(EnPassantPossible_IsAnotherPosition)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4", "a7a6", "e4e5", "d7d5" });
        Play(game, { "g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1", "f6g8" });
        Assert::AreEqual(2, game.GetRepetitionCount());
        Play(game, { "g1f3" });
        AreEqual(DrawReason::Repetition, game, L"after Nf3 it is the third time");
    }

    // A double step no pawn can take: the same position.
    TEST_METHOD(DoubleStepNobodyCanTake_IsTheSamePosition)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4" });
        Play(game, { "g8f6", "g1f3", "f6g8", "f3g1", "g8f6", "g1f3", "f6g8", "f3g1" });
        AreEqual(DrawReason::Repetition, game);
    }

    // Castling lies between the positions: stepped back over, king and rook.
    TEST_METHOD(CastlingIsSteppedBackOver)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4", "e7e5", "f1c4", "b8c6", "g1f3", "c6b8", "e1g1", "b8c6" });
        Assert::AreEqual(1, game.GetRepetitionCount());
        Play(game, { "f1e1", "c6b8", "e1f1", "b8c6", "f1e1", "c6b8" });
        AreEqual(DrawReason::None, game);
        Play(game, { "e1f1" });
        AreEqual(DrawReason::Repetition, game, L"as right after the castling");
    }

    TEST_METHOD(FiftyMovesEach)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4", "e7e5" });
        const std::vector<int> squares = { a1, b1, a3, c3, a4, b5, c4, a8, b8, a6, c6, a5, b4, d4 };
        Shuffle(game, 99, squares);
        Assert::AreEqual(99, game.GetHalfMovesCount());
        AreEqual(DrawReason::None, game);
        Shuffle(game, 1, squares);
        AreEqual(DrawReason::FiftyMoves, game);
        Play(game, { "h2h3" });
        AreEqual(DrawReason::None, game, L"a pawn move: counted from the start");
    }

    // The 100th ply mates: the mate counts.
    TEST_METHOD(MateOnTheFiftiethMove)
    {
        Game game;
        game.Restart();
        Play(game, { "e2e4", "f7f6", "b1c3", "g7g5", "d2d3" });
        Shuffle(game, 99, { a1, b1, a3, c3, a4, b5, d5, c4, d4, a8, b8, a6, c6, b4, a5, c5 });
        AreEqual(DrawReason::None, game);
        Play(game, { "d1h5" });
        Assert::AreEqual(100, game.GetHalfMovesCount());
        Assert::IsTrue(game.IsCheckMate());
        AreEqual(DrawReason::None, game);
    }

    // Random games with many repetitions: each ply's count as python-chess has it.
    TEST_METHOD(RepetitionCounts_AsPythonChess)
    {
        int number = 0;
        for (const auto& reference : DrawReferenceGames) {
            Game game;
            game.Restart();
            std::istringstream moves(reference.Moves);
            std::string move;
            for (int ply = 0; moves >> move; ++ply) {
                game.DoMove(Move::Parse(move));
                Assert::AreEqual(reference.Counts[ply] - '0', std::min(9, game.GetRepetitionCount()),
                    (L"game " + std::to_wstring(number) + L", ply " + std::to_wstring(ply + 1)).c_str());
            }
            ++number;
        }
    }

    // Every piece taken but the kings.
    TEST_METHOD(BareKings_IsMaterial)
    {
        Game game;
        game.Restart();
        std::istringstream moves(BareKingsGame);
        std::string move;
        while (moves >> move)
            game.DoMove(Move::Parse(move));
        AreEqual(DrawReason::Material, game);
    }
};

}
