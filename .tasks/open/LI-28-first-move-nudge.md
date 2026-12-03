---
id: LI-28
title: "A nudge when the first move doesn't come"
type: task
status: in_progress
priority: low
---

# LI-28 A nudge when the first move doesn't come

Split from LI-26 (the owner's optional idea there). LI-26 shows the time left for a game's first move on the side
to move's card ("17 s to play the first move", yellow from 20 s, red from 10 s; `ChessConnector.FirstMoveSeconds`).

**Wanted:** after some silence before the player's first move, something that draws the eye to the board. Only
for the player's own first move (not the opponent's), once per game, and not with Reduce animations
(`Theme.reduceMotion`).

**The owner's decisions (2026-12-03):**
- The player's pieces that can actually move (a legal move from their square) wiggle in place; the board stays.
- After a random 20–40 s of silence, only before the player's first move (White's first ply, or Black's after the
  opponent's first move). On Lichess (30 s) a delay drawn above ~29 s never comes: the game is aborted first.
- With the low-time sound, and the taskbar button flashes when the window isn't in front (as for a challenge).
- With Reduce animations: no wiggle; the sound and the flash still.

## Resolution

### 2026-12-03 — the nudge (branch: features/firstMoveNudge_031226)
`ChessConnector::movableSquares()` (the side to move's squares with a playable move, empty when the player can't
move); `GamePage`: a timer of a random 20–40 s (`firstMoveNudgeMs`) while the player's first move is awaited
(`FirstMoveSeconds >= 0`, the board settled), once per game: `ChessBoard.wiggle(squares)` (each piece's image
rocks ±10° twice, `ChessFigures`) and `firstMoveNudge` → the window's `lowTime` sound and `alert(0)` when not
active. Test: `tst_lichess` `test_17d_firstMoveNudge` (White's knights and pawns, once per game, not for the
opponent's first move, Black's after 1. e4, Reduce animations: sound only). All UI test files pass. Left: the
owner sees it once on lichess.org, then close.
