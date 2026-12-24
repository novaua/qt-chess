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

The plan: `docs/BL-52-RobotVsRobotPlan.md` (go-ahead 2026-12-24; Q2-Q5 to be confirmed). Its first step, CE-02, is done.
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
