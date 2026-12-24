---
id: CE-02
title: "Local games never end in a draw by repetition, 50 moves or bare kings"
type: bug
status: open
priority: medium
---

# CE-02 Local games never end in a draw by repetition, 50 moves or bare kings

Found while planning BL-52 (2026-12-24), by reading the code; not tried in the app. A game vs the robot or between two players
ends only by mate, stalemate (`ChessConnector::moveOnBoard`), resignation or the clock. Missing:
- **threefold repetition:** nothing counts positions (`BoardPositionsCache` is a cache of attack maps, not a history);
- **the 50-move rule:** `Game::GetHalfMovesCount()` counts, but only for the FEN;
- **not enough material** on both sides: `Board::CanMate()` is asked only when a flag falls.

So king against king goes on until someone resigns. Online games aren't affected: the server ends them.

Wanted: the rules in `ChessCore` (a position repeats with the same side to move, castling rights and en passant possibility),
the result in the app ("Draw by repetition", "Draw by the 50-move rule", "Draw: not enough material"), a takeback resuming the
game as after a mate. Whether the first two end the game by themselves is Q1 of `docs/BL-52-RobotVsRobotPlan.md`.

CE-01 (rules per variant) will move them later; they don't need to wait for it.
