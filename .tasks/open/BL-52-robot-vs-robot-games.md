---
id: BL-52
title: "Robot vs robot games"
type: task
status: open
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

The plan: `docs/BL-52-RobotVsRobotPlan.md` (2026-12-24, waits for the owner's answers to Q2-Q5). Its first step, CE-02, is done.
Context: `docs/BL-06-EnginesPlan.md` (point 6, B).
