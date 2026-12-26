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

### 2026-12-24 — step 4: the UI (branch: features/robotsUi_241226)
- Settings → Computer → "Robot vs robot games" (off), Home's card, `RobotsGameDialog`: White and Black at the top, a click shows that
  side's choice, a swap button, the variant and clock folded. Its choices are remembered apart from the other dialogs'.
- `ComputerGameDialog`'s opponent part is now `RobotPicker`, which both dialogs use.
- The board: the speed and Pause / Go on (`P`) in the command bar; no Resign, takeback or draw offer; "Paused" or who is thinking.
- Long names: a level's card has the engine's name, its level beside it (`ChessConnector.Robots`), no longer "Stockfish 17.1 level 3".
- Games: the filter "Robots" (only with the setting on or such games there), "Ember vs Merlin", the 20 kept said in the summary.
- Beyond the plan: Home's cards align at the top beside a taller one; with an odd number of cards Games takes the last row (BL-64's B5).
- Tests: Release: ChessTests 180/180, ChessQtTests 541/541; all 23 UI test files (`tst_robots` has six new functions, 11-16): one failed, `tst_engines`,
  which read the dialog's moved `engineId`; corrected, passed. Every light screenshot and the new scenes in dark taken; the new and changed
  ones looked at, not compared with the baselines (stale). Not run: Debug.
- Left: the owner's hand tests, `docs/BL-52-ManualTests.md`. The ticket is closed when they passed.

### 2026-12-27 — two of the same robot told apart (branch: bugs/sameRobotsNames_271226)
- The owner's hand test: Merlin against Merlin, and nothing on the screen says which one won, or on which engine each plays.
- When both have the same name, the colour goes with it: "Merlin (Black) wins by checkmate", "Merlin (White) is thinking…"
  (`ChessConnector::sideName`); a level against itself on one engine too. A game finished before this keeps its old result text.
- A character's card names its engine: "Strong · Stockfish". A character always plays on its own one (Merlin: the bundled Stockfish), so both
  Merlins were the same engine; two engines against each other: Levels, with an engine chosen for each side.
- Checked, Release: `tst_robots` (new: test 17), `tst_robot`, `tst_characters`, `tst_games`; the scene `robots-game` in three sizes, dark.
- The owner's results: the speeds and the characters are fine.

### 2026-12-27 — on by default, Bullet is Fast (branch: bugs/sameRobotsNames_271226)
- The owner: the card on Home by default; the switch stays, for those who never want such games.
- Bullet looked wrong at Normal: the clock runs only while a robot thinks, so with 3 s from move to move it barely moved. A Bullet
  game (under 3 minutes for 40 moves, as lichess.org counts) now has a speed of its own, `AppSettings.robotsBulletSpeed`, Fast at first;
  the menu changes the one of the game on the board. `ChessConnector::robotsBullet`.
- Found on the way: a game left in the moment it opened logged a `TypeError` (`GamePage._reportShown`).
- The scene `home-robots` went: `home` shows the card now.
