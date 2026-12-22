---
id: BL-06
title: "Implement engine selection"
type: task
status: open
priority: medium
---

# BL-06 Implement engine selection

Today the robot and the analysis can only use Stockfish (`engines\stockfish.exe` beside the app, or
`stockfish.exe` on `PATH`). This ticket lets the user use any UCI engine (Lc0, Berserk, …):

- add an engine by its path, or find one (known open-source engine names in the usual places, or in a folder
  the user picks), and set the default in Settings → Computer → Change…;
- pick the engine for each robot game in the computer-game dialog (at the setup only, never during a game);
- check each engine before it is used: `uci`, a few legal moves against itself, `quit`;
- check the default engine again at every start; when it's missing, fall back to the bundled Stockfish and say so;
- make the robot and the analysis work with engines that aren't Stockfish: no `UCI_Elo` (Lc0), a different idea of
  depth (a time cap), slow starts, the engine started in its own folder;
- record the engine beside the level: the kept game, its card, the PGN, the app log. Only games against the bundled
  Stockfish are rated.

Not here: copying engine binaries (no); BL-52 robot vs robot, BL-53 downloading engines, BL-54 robot characters,
BL-55 UCI options per engine.

Plan (four steps), with the owner's points one by one and the decisions of 2026-12-22:
[`docs/BL-06-EnginesPlan.md`](../../docs/BL-06-EnginesPlan.md).
