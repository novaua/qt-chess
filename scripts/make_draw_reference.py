"""Makes ChessTests/DrawReference.h (CE-02): random games of mostly quiet moves, and for each ply how often its
position has been there, by python-chess (pip install chess). A fixed seed: the same file every time.

    python scripts/make_draw_reference.py
"""
import random
from pathlib import Path

import chess

GAMES, PLIES = 60, 90


def count(board):
    n = 1
    while n < 9 and board.is_repetition(n + 1):
        n += 1
    return n


def make_game(rng):
    board = chess.Board()
    moves, counts = [], []
    for _ in range(PLIES):
        legal = list(board.legal_moves)
        if not legal:
            break
        # Often the way back of the side's last move, so positions repeat; now and then a pawn move or a castling.
        back = []
        if len(board.move_stack) >= 2:
            last = board.move_stack[-2]
            back = [m for m in legal if m.from_square == last.to_square and m.to_square == last.from_square]
        castling = [m for m in legal if board.is_castling(m)]
        double = [m for m in legal if board.piece_type_at(m.from_square) == chess.PAWN
                  and abs(m.to_square - m.from_square) == 16]
        quiet = [m for m in legal if not board.is_zeroing(m)]
        r = rng.random()
        pool = (back if r < 0.7 else castling if r < 0.74 else double if r < 0.8 else quiet if r < 0.93 else legal) or legal
        move = rng.choice(pool)
        moves.append(move.uci())
        board.push(move)
        counts.append(count(board))
    return moves, counts


def bare_kings(rng):
    """A short random game that captures whenever it can, down to the two kings."""
    best = None
    for _ in range(3000):
        board = chess.Board()
        while not board.is_game_over() and len(board.move_stack) < 400:
            legal = list(board.legal_moves)
            board.push(rng.choice([m for m in legal if board.is_capture(m)] or legal))
        if len(board.piece_map()) == 2 and (best is None or len(board.move_stack) < len(best)):
            best = [m.uci() for m in board.move_stack]
    return best


def main():
    rng = random.Random(20261224)
    lines = ["#pragma once", "// Made by scripts/make_draw_reference.py (python-chess); never edited by hand.", "",
             "namespace ChessTests {", "", "struct DrawReferenceGame", "{", "    const char* Moves;",
             "    const char* Counts; // per ply: how often its position has been there, one digit each (9: or more)", "};", "",
             "inline constexpr DrawReferenceGame DrawReferenceGames[] = {"]
    for _ in range(GAMES):
        moves, counts = make_game(rng)
        lines.append('    { "%s",\n      "%s" },' % (" ".join(moves), "".join(map(str, counts))))
    lines += ["};", "", "// Down to the two kings, by the last move.",
              'inline constexpr const char* BareKingsGame = "%s";' % " ".join(bare_kings(rng)), "", "}", ""]
    out = Path(__file__).resolve().parent.parent / "ChessTests" / "DrawReference.h"
    out.write_text("\n".join(lines), encoding="ascii")


main()
