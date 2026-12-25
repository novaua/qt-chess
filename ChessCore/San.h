#pragma once
#include <memory>
#include <string>
#include <vector>
#include "Move.h"
#include "Board.h"
#include "StartPosition.h"

namespace Chess {

    // Formats m as Standard Algebraic Notation (SAN).
    // boardAfter: state after the move; BeforeLastMove() is used for disambiguation.
    // isMate: caller must determine this (requires full legal-move generation).
    std::string FormatMoveSan(const HistoryMove& m,
                              const Board& boardAfter,
                              bool isMate);

    class Game;

    // Reads a game written in SAN, as Lichess exports its games ("e4", "Nbd7", "exd8=Q+", "O-O"): each move is
    // looked up among the legal ones and played on a game of the reader's own (LI-15).
    class SanReader
    {
    public:
        explicit SanReader(const StartPosition& start = StartPosition());
        // False, and nothing played: it isn't SAN, or not exactly one legal move fits it.
        bool Play(const std::string& san);
        const std::vector<std::string>& UciMoves() const { return _uci; } // what was played, as the game's record has it
        std::string MakeFen() const; // the position now

    private:
        std::string UciOf(std::string san) const; // "" when no single legal move fits

        std::shared_ptr<Game> _game;
        std::vector<std::string> _uci;
    };

    struct PgnTag
    {
        std::string Name;
        std::string Value;
    };

    // A PGN game: the tags, a blank line, then the numbered moves wrapped at 80 columns and
    // the result ("1-0", "0-1", "1/2-1/2" or "*"). Ends with a newline.
    std::string FormatPgn(const std::vector<PgnTag>& tags,
                          const std::vector<std::string>& sanMoves,
                          const std::string& result);
}
