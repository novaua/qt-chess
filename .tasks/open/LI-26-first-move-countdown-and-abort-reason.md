---
id: LI-26
title: "Show the time left for the first move, and why a game was aborted"
type: task
status: open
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
