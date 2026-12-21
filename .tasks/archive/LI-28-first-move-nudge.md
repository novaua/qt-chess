---
id: LI-28
title: "A nudge when the first move doesn't come"
type: task
status: done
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

**The owner's change (2026-12-21),** after a hand test: a challenge, a game with the AI and a game against the robot
showed nothing, because lichess.org sets a first-move time (`expiration`, the abort after 30 s) only for Quick pairing
(lobby) games.
- The nudge also comes in every game where the player is White and hasn't moved (the robot, any online game: no
  server time needed), not in a two-player game. The countdown (LI-26) stays for Quick pairing, the one game that
  can be aborted.
- A switch "Nudge before my first move" in Settings, Appearance, on by default (`AppSettings.nudgeFirstMove`);
  off: no wiggle, sound or flash.
- Where the server aborts the game the delay is halved (10–20 s): half of the 20–40 s draws came after the abort.

## Resolution

### 2026-12-03 — the nudge (branch: features/firstMoveNudge_031226)
`ChessConnector::movableSquares()` (the side to move's squares with a playable move, empty when the player can't
move); `GamePage`: a timer of a random 20–40 s (`firstMoveNudgeMs`) while the player's first move is awaited
(`FirstMoveSeconds >= 0`, the board settled), once per game: `ChessBoard.wiggle(squares)` (each piece's image
rocks ±10° twice, `ChessFigures`) and `firstMoveNudge` → the window's `lowTime` sound and `alert(0)` when not
active. Test: `tst_lichess` `test_17d_firstMoveNudge` (White's knights and pawns, once per game, not for the
opponent's first move, Black's after 1. e4, Reduce animations: sound only). All UI test files pass. Left: the
owner sees it once on lichess.org, then close.

### 2026-12-21 — every game as White, the switch (branch: features/firstMoveNudgeAll_211226)
The hand test found no nudge vs the robot or in a challenge: checked live on lichess.org (a casual challenge: no
`expiration`, never aborted; a Quick pairing game: `expiration` 30 s, aborted at 31 s) and in the app with the test
accounts (Quick pairing as Black after 1. d4: the 8 pawns, b8 and g8 wiggled, the sound, no abort). Also seen: the
Release build of 2026-12-03 predates LI-28 and has no nudge. `GamePage`: `_whiteFirstMove` (the player White, no move
yet, the robot or an online game) or `_firstMoveTimed` (the server's time: also the player Black there);
`AppSettings.nudgeFirstMove` and `nudgeFirstMoveSwitch` in Settings; the delay halved when timed. Tests: new
`tst_nudge` (the switch, robot White, Reduce animations, switch off, robot Black, two players) and `tst_lichess`
`test_17e` (a game without a server time: White yes, Black no; switch off). All 19 UI test files pass (Debug).
Left: the owner sees it vs the robot and in a challenge, then close.

### 2026-12-21 — closed
The owner saw the nudge vs the robot and in a challenge ("looks nice"); the PR #296 is merged into `develop`. Built and tested as in the two entries above (all 19 UI test files pass, Debug).
