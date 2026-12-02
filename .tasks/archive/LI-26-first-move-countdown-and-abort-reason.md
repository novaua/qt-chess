---
id: LI-26
title: "Show the time left for the first move, and why a game was aborted"
type: task
status: done
priority: medium
---

# LI-26 Show the time left for the first move, and why a game was aborted

Found 2026-12-01, in the rookrelay acceptance test (ChessPpServer M2-06, scenarios 4, 7 and 9), Release build at
`ae37e92`.

**What happened:** three hand tests ran into the first-move abort without seeing it coming. Game `Y2g2fYwg`:
Chess++ accepted at 22:43:18 as Black, the web player (White) did not move, and at 22:43:48 the stream said
`"status":"aborted"` (30 s). The owner saw "a game aborted and rematch dialog after 10 seconds of doing nothing";
after closing the dialog the board stayed, pieces did not move, and the clock never started. Game `RTVxmsq9`
(23:46:37 to 23:47:07) went the same way.

**What the server sends:** while a first move is awaited, `gameState` has Lichess's
`"expiration":{"idleMillis":65,"millisToMove":30000}` (Lichess sends it too). The rookrelay server may
lengthen the time (its task M3-09), so take it from `millisToMove`, never a fixed 30 s.

**Wanted:**
- A countdown for the first move of the side to move (from `expiration`), for both players. The owner's wish:
  visible at least for the last 30 s, yellow from 20 s left, red from 10 s left.
- An aborted game says so on the board and on the result card ("Aborted: White did not move in time"), and a
  closed dialog doesn't leave a board that looks playable.
- Optional, the owner's idea: after 20 to 30 s of silence a nudge (the board shakes, or a faint "ghost" move).

**How to see it:** accept a 5+3 link made on the web as White and don't move on the web: 30 s later the game is
aborted.

## Resolution

### 2026-12-02 — done (branch: features/firstMoveCountdown_021226)

- **Countdown:** `OnlineClient` reads a state's `expiration` (`millisToMove` less `idleMillis`, never a fixed 30 s)
  from `gameFull` and each `gameState`: `firstMoveExpiration(msLeft, plies)`, -1 once a state has none. ChessGui's
  `FirstMoveTimer` counts it down; `ChessConnector.FirstMoveSeconds` only while the board is at that ply. The side to
  move's card shows "28 s to play the first move" in the captured pieces' place (none can be taken before it), for
  both players, the whole time it runs: yellow from 20 s, red from 10 s.
- **Abort's reason:** an abort once the countdown has run out says "Game aborted: <side> didn't move in time" (the
  result card, and once it is closed the moves panel's status); an earlier one "Game aborted". After the end the
  cards drop the turn's marks and the countdown, the clock stays still: the board no longer looks playable.
- **Not done here:** the optional nudge (a shake or a ghost move): LI-28.
- **Tests:** `FakeLichess.setFirstMoveTime()`; `tst_lichess` `test_17b_firstMoveCountdown` (the player's card, then
  the opponent's after 1. e4; an early abort without a reason) and `test_17c_firstMoveNotMade` (red, run out, the
  reason on the result card); `LichessClientTest` `FirstMoveExpiration_FromTheStates`. Scenes `first-move`
  (also `@1400x900`) and `first-move-aborted`. All 16 UI test files passed; the 141 light scenes are identical to
  `develop`'s (real window), the offscreen dark ones too but for LI-25's three (its baselines were taken before it).

### 2026-12-02 — review fixes (branch: bugs/reviewFixesLi24to26_021226)

- The reason "didn't move in time" only when the countdown is within 0.5 s of its end (was 2 s): an opponent's abort
  just before isn't taken for it. `FirstMoveTimerTest.cpp`.
- The urgent (bold) countdown's height follows its font in the row card; `updateFirstMoveExpiration` lost its unused
  parameter; test_17b allows a slow start (20 to 30 s).
