---
id: BL-06
title: "Implement engine selection"
type: task
status: in_progress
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

## Resolution

### 2026-12-22 — step 1: any engine, no UI (branch: features/bl06AnyEngine_221226)

- `UciConnector(path)`: that engine alone (a missing file throws, naming it), started in its own folder; its
  options read with type, default and range (`UciOption`, `Option`, `HasOption`, `HasStrengthLimit`,
  `PlaysChess960`); `SetDifficulty` clamps to the engine's `UCI_Elo` range; `GetCandidateMoves(…, maxTime)` sends
  `go depth N movetime T`; waits: `isready` 30 s, a search's line 10 s plus its time.
- `EngineLevel(level, engineHasElo)`: without `UCI_Elo` the picker for levels 1–4, full strength for 2.5 s at 5;
  `ChessEnginePlayer::StartEngine` picks the table from the engine; without MultiPV the picker's levels play the
  engine's best move for their time; the picker's search capped (1.5–2 s, shortened by the robot's clock).
  `GameAnalyzer::searchCap(depth)`: Fast 1 s, Normal 3 s, Deep 8 s a position.
- FakeUci's modes: `FAKEUCI_WITHOUT`, `FAKEUCI_ELO_RANGE`, `FAKEUCI_BANNER`, `FAKEUCI_LOG`; `ChessQtTests/FakeUciSupport.h`.
- Checked: both engines stop at the first limit of `go depth N movetime T` (Lc0 v0.32.1 at the time, Stockfish 19 at
  the depth). ChessTests 169/169, ChessQtTests 451/451 (Debug), the robot's tests also with Lc0 as the engine
  (`CHESS_ENGINE_PATH`): 7/7. The app still runs only the bundled Stockfish, as before.
- Left for step 2: the chosen engine (`EngineCheck`, `EngineList`, Settings), Chess960 offered only with an engine
  that has it (`PlaysChess960`), the records and texts.
