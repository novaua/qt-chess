---
id: CE-02
title: "Local games never end in a draw by repetition, 50 moves or bare kings"
type: bug
status: done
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

## Resolution

### 2026-12-24 — done (branch: bugs/drawsInLocalGames_241226)
- **Cause:** nothing asked for these draws; only stalemate was checked after a move.
- **Fix:** `Game::FindDraw()` / `GetRepetitionCount()` in `ChessCore`; `ChessConnector::moveOnBoard` ends a local game by itself (the
  owner's decision, Q1): "Draw by repetition", "Draw by the 50-move rule", "Draw: not enough pieces to checkmate". A mate on the last
  move wins; Undo resumes the game; no Play from here at a drawn position; the analysis takes a drawn end as 0.
- **Also:** the robot was told only the last moves (a FEN every 8 plies), so it could walk into a repetition in a won game unaware. It now
  always gets every move since the last capture or pawn move.
- A kept unfinished game already past a draw goes on when continued; the next move that is a draw ends it.
- **Tests (Release):** `ChessTests` 180 passed (new `DrawTests`: 60 random games' repetition counts equal python-chess's), `ChessQtTests` 533
  passed, all 22 UI test files passed (new: a repetition vs the robot with Undo, and between two players). The first `ChessQtTests` run, beside the UI
  tests, had an unrelated failure: BL-63. The 50-move and material draws are tested in `ChessCore`, not played in the app.
