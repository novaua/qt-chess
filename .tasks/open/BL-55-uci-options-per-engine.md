---
id: BL-55
title: "UCI options per engine"
type: task
status: open
priority: low
---

# BL-55 UCI options per engine

For advanced users: let the player set an engine's own UCI options (`Threads`, `Hash`, `SyzygyPath`, Lc0's `Backend`, …).
Someone who only plays the robot needs none of them.

Cut down on 2026-12-23 (the owner):
- **One "Advanced" text box** per engine in the Engines dialog, collapsed: a `Name = value` per line, checked against the
  options the engine reports. No row for each option (Lc0 0.32.1 has 66, most of them for its search's developers).
- Options the app sets itself are refused there: `UCI_Chess960`, `MultiPV`, `UCI_LimitStrength`, `UCI_Elo`, `Ponder`, and
  what changes the output (`UCI_ShowWDL`, `ScoreType`, `VerboseMoveStats`).
- Kept per engine in `engines.json`, sent after `uci` at each start. A change runs the engine's check again.
- The bundled Stockfish with options of its own: its games aren't rated (they change its strength).

The network file (`WeightsFile`) is BL-54's now. Context: `docs/BL-06-EnginesPlan.md` (point 9).
