---
id: BL-52
title: "Robot vs robot games"
type: task
status: in_progress
priority: low
---

# BL-52 Robot vs robot games

Two robots play each other on one board, each with its own engine and level (later its own character, BL-54).
This is the owner's "bot battles" (2026-12-22).

- **A setting, off by default:** Settings → Computer → "Robot vs robot games". Only when it is on do the new-game
  choices offer it.
- The setup: the engine and level for each side, and the time per move or a clock.
- A board to watch: no moves by the player; pause, speed, the result, the PGN.
- Two robots at once: two `EngineWorker`s, where `ChessConnector` has one today.
- Kept with both engines and levels, never rated.

The plan: `docs/BL-52-RobotVsRobotPlan.md` (go-ahead 2026-12-24; Q2-Q5 answered). Its first step, CE-02, is done.
Context: `docs/BL-06-EnginesPlan.md` (point 6, B).

## Resolution

### 2026-12-24 — step 2: `RobotSeat`, no change to see (branch: features/robotSeat_241226)
- `RobotSeat` has what `ChessConnector` kept for its one robot: the level or character, the engine and its stretches, the
  worker, its thread, the request awaited. `ChessConnector` has one seat; `robotToMove()` replaces the comparisons of the
  side to move with the player's where the robot is asked.
- The robot's level is the seat's now, no longer read from the setting (`lastLevel`) during a game.
- The stop is as it was (BL-15, BL-16): never waited for but at the app's exit, never terminated.
- Tests (Release): `RobotSeatTest` is new (5 tests, one with two seats at once). ChessTests 180, ChessQtTests 538, all 22
  UI test files: 0 failed.
- Left: step 3 (the game itself, no UI), step 4 (the UI). Not measured yet: the memory of two engines at once, planned for
  this step; it needs two real engines, so it goes with step 3.

### 2026-12-24 — step 3: the game itself, no UI yet (branch: features/robotsGame_241226)
- `ChessConnector::startRobotsGame`, `pauseRobots`, `RobotsSpeed`; two `RobotSeat`s; the record `kind: "robots"` with `white` and
  `black`; PGN, replay, Continue (paused), Rematch (colours swapped), the analysis. Not in the statistics (Q4), a limit of
  their own of 20 finished games (Q5).
- The speeds: 7 s, 3 s (at first), 1 s from move to move (Q3, the owner's). Home gets the card (Q2), in step 4.
- **The clock** runs only while a robot thinks: the pause between moves would else take the time of a short game.
- **An earlier version** of the app reads such a record and shows its moves, but takes it for a two-player game, and going on
  with it there would write it as one, without its robots. Finished ones it keeps as they are.
- **Memory of two engines** (working set, after a 2 s search each): two Stockfish 258 + 200 MB, two Lc0 (its own network) 176 + 175 MB.
  They stop when the game is over.
- **Found on the way, fixed here:** `ChessQtTests` crashed at random (heap corruption, 6 of 30 runs of the library tests on
  develop too): `GameLibrary::remove` took the id by reference, a test gave it the removed record's own, and it was used after the
  erase (AddressSanitizer). It takes a copy now: 0 of 40. The app itself always passed a copy.
- `RobotSeatTest` set `FAKEUCI_DELAY`, which FakeUci doesn't know: now `FAKEUCI_DELAY_MS`, so its engine really is thinking when stopped.
- Tests, Release: ChessTests 180/180, ChessQtTests 541/541 (twice), all 23 UI test files (new: `tst_robots.qml`, 13).
  A weak picker (Ember, levels 1-2) misses a mate about once in thirty by design: a test's mate is given by Merlin. Debug: builds; tst_robot, tst_characters, tst_engines passed,
  tst_robots 12 of 13: Windows Defender quarantined `x64\Debug\FakeUci.exe` during the run, so the last test had no engine. The
  Debug unit tests and the screenshot comparison weren't run.
- After the speeds were changed: tst_robots, tst_robot and tst_characters again in Release, passed; tst_robots in Debug 11 of 13
  (Defender took the copy of FakeUci that two of its tests need).
- Left: step 4, the UI (the setting, Home's card, the setup, the board with Pause and Speed, the Games page: its card still
  takes such a game for a two-player one; long names like "Stockfish 17.1 level 3" are cut on the player card).
