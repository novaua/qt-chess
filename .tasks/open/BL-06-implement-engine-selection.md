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
  the user picks), then choose it in Settings → Computer → Change…;
- check each engine before it is used: `uci`, a few legal moves against itself, `quit`;
- check the chosen engine again at every start; when it's missing, fall back to the bundled Stockfish and say so;
- make the robot and the analysis work with engines that aren't Stockfish: no `UCI_Elo` (Lc0), a different idea of
  depth (a time cap), slow starts, the engine started in its own folder.

Copying engine binaries into the app's folder: no. Robot vs robot and downloading engines: proposed as tickets of
their own.

Plan, with the owner's points one by one and the questions to decide: [`docs/BL-06-EnginesPlan.md`](../../docs/BL-06-EnginesPlan.md).
