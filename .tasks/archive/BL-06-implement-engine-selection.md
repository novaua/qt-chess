---
id: BL-06
title: "Implement engine selection"
type: task
status: done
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
Hand tests: [`docs/BL-06-ManualTests.md`](../../docs/BL-06-ManualTests.md) (steps 2–4; not run yet).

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

### 2026-12-22 — step 2: choose and check (branch: features/bl06ChooseEngine_221226)

- `EngineCheck`: the full check on a thread (start in its folder, `uciok`, `readyok`, 6 legal plies at 200 ms, 3
  MultiPV lines, a Chess960 move where it has the options; the step that failed and why) and the quick handshake
  at start. `UciConnector::Name()` / `Author()`.
- `EngineList`, QML `Engines`: the bundled engine and the added ones, `<data>/engines.json` (this computer's), the
  default chosen only after its check passed; at start the default is looked at (gone: missing; changed: checked
  again; else a handshake), and when it can't play the bundled engine does, the window says why once, and the
  choice stays. `AppInfo`'s engine forwards to it.
- Settings → Computer → Change… → `EnginesDialog` (Add engine…, choose, Check again, Remove); the robot and the
  analysis run the default engine; `[Robot]` / `[Analysis]` / `Engines:` log lines.
- The record's `engine` (`RobotEngine`: name, author, bundled; no path), the cards and the robot's card ("Lc0 … ·
  level 3"), the PGN's robot tag (the engine's name; its Elo only for the bundled one); rated only against the
  bundled engine; the setup dialog's note, Chess960 only with an engine that has it; the levels help and About.
- FakeUci: `FAKEUCI_NAME`, `FAKEUCI_BREAK` (`nouciok`, `illegal`), MultiPV lines, `fakeuci.env` beside a copy.
  `TestRun.copyFakeEngine`, `removeFile`; `AppDriver.find` now starts at the window's top item (a dialog's
  Repeater rows were missed).
- Not as planned: with `CHESS_ENGINE_PATH` set, that engine stands in for the bundled row and added engines are
  still listed (the UI tests add FakeUci copies). An added engine that isn't the default and whose file changed is
  marked failed ("check it again") rather than run at start. No "checking" scene (a moment that can't be held);
  the scenes are `engines` and `engines-failed` (an Add that failed).
- Checked: Debug build clean; ChessTests 169/169; ChessQtTests 470/470 (Debug, Stockfish on), then
  `EngineCheckTests` 12/12 with the Stockfish test added; UI tests 20 files, 0 failed (Debug), `tst_engines` two
  runs; scenes `settings`, `about`, `levels`, `computer`, `game`, `continue-list-robot`, `result`, `home` compared
  with develop's taken just before: the same but About's engine line and Settings' Change… button.
- Left: the hand tests (`docs/BL-06-ManualTests.md`, by the owner); step 3 (the engine at the setup), step 4 (find
  engines).

### 2026-12-22 — step 3: the engine at the setup (branch: features/bl06EngineAtSetup_221226)

- `ComputerGameDialog`'s Engine box (`computerEngine`): `Engines.gameEngines` (those whose check passed, the one
  used now first, "(default)"), shown with two or more; it remembers the last one picked
  (`AppSettings.computerEngine`), Play from here offers the kept game's (`PlayFromHere.engineId`). The picked
  engine drives the dialog's note, its Variant row, the level's hint and the levels help (`LevelsHelpDialog.engine`;
  in a game: the game's, `ChessConnector.RobotEngineId`).
- `startComputerGame(…, engineId)` / `startComputerGameFrom(…, engineId)`; Rematch keeps the game's engine;
  `EngineList::gameEngine(id)` (one that can't be used: the one used now), `usable`, `idOf(name, author, bundled)`.
- Continue finds the record's engine again by its name; gone, the window asks (`continueWithoutEngine`,
  `continueWithoutEngineConfirm`: "Lc0 … isn't there any more. Continue the game against Stockfish …?"), then the
  bundled engine goes on. The record's `engines: [{ name, author, bundled, fromPly }]` (`RobotEngines`; step 2's
  `engine` read as one): the cards and the PGN's robot tag "Lc0 …, then Stockfish …", rated only when every
  stretch was the bundled engine's.
- Tests: `EngineListTest::TheEnginesForAGame`, `GameLibraryTest::TheRobotsEngineStretchesAreKept`; `tst_engines`
  test 3b (the box, the bundled engine picked while Lc0 is the default, Rematch keeps it, remembered) and test 6
  (run 2: Continue without Lc0). Hand tests 7–9 in `docs/BL-06-ManualTests.md`.
- Checked: Debug build clean; ChessTests and ChessQtTests 642/642 (Debug, Stockfish on); UI tests 20 files, 0
  failed (Debug); scenes `computer`, `computer-960`, `levels`, `game`, `result`, `home`, `continue-list-robot`,
  `engines` the same as develop's taken just before (offscreen).
- Left: the hand tests (scenarios 7–9 with 1–6, by the owner); step 4 (find engines).
- Not as planned: no scene of the Engine box (a scene would need an added engine; the box is hidden with the
  bundled one alone, so the `computer` scene is unchanged). The analysis still runs the default engine.

### 2026-12-22 — step 4: find engines (branch: features/bl06FindEngines_221226)

- `EngineSearch`: `.exe` files by the known engines' names (`known-engines.txt`, resource `engines.qrc`: the
  plan's list, `!` patterns leave installers and updaters out), in the usual places (`engines\` beside the app and
  `<data>\engines\`, one folder down; PATH's folders) or a picked folder two levels down; each file once, at most
  40, 4000 folders; on a thread, nothing run.
- `EngineList::find(folder)` / `stopFinding()`, `finding`, `foundEngines`, `findStatus`, `findFinished`: each file
  found that isn't listed gets the quick look (`uci`), one at a time; those that answered are offered, and `add()`
  takes one with the full check (origin `found` in `engines.json`). "Found 1 engine; 1 is in the list already; 1
  didn't answer as a UCI engine." A new find stops the one running.
- `EnginesDialog`: **Find engines** and **Look in a folder…** (a `FolderDialog`), the status beside them, a
  **Found** section with Add per engine. Scene `engines-find` (a folder that isn't there). Hand tests 10–11.
- Tests: `EngineSearchTest` (6: the names, two levels down, PATH and `<data>\engines`, found → looked at → added,
  nothing found, a new find / stop); `tst_engines` test 2b (Look in a folder: Lc0 listed already, Berserk found
  and added). `FakeUciRun::Source()`.
- Checked: Debug build clean; ChessQtTests 479/479 (Debug, Stockfish on); UI tests 20 files, 0 failed (Debug), `tst_engines` two runs; scene `engines-find`
  looked at (offscreen); `engines` gains the Find row.
- Left: the hand tests (scenarios 1–11, by the owner; 3 OK on 2026-12-23), then close BL-06. The analysis stays on
  the default engine (the owner, 2026-12-23: plan's Q8).
- Not as planned: no scene of the Found rows (it would need engine files laid out for the scene; the UI test covers
  them).
- **Fixed in the same PR, found by the owner's Add of a found Lc0 v0.32.1:** "lc0.exe wasn't added: Asked for its 3
  best moves (MultiPV 3), it gave 1." Cause (step 1's `UciConnector::GetCandidateMoves`): its regex read an `info`
  line only in Stockfish's order (`multipv N score … pv`); Lc0 prints `score … multipv N pv` (and no `multipv` with
  MultiPV 1), so no line matched and the best move alone came back, scored 0. With Lc0 the check refused it, the
  weak levels (1–4) would have played its best move and the analysis scored every position 0. Fix: `UciInfoLine`
  reads rank, score and first move in any order. FakeUci `FAKEUCI_INFO=lc0`; tests `UciInfoLineTest` (4),
  `GetCandidateMoves_Lc0sOrderOfFields`, `AnEngineWithLc0sInfoLinesPasses`, `FakeEngineTests::Lc0Info_…`, and
  `RealEnginesPass` (opt-in, `CHESS_TEST_ENGINES`): Lc0 v0.32.1 and Stockfish 19 pass; the robot's tests with Lc0
  as the engine 7/7. ChessTests 170/170; ChessQtTests 486/486 (Debug, Stockfish on); UI tests 20 files, 0 failed (Debug).

### 2026-12-23 — hand tests: a live run with the real Lc0 (branch: docs/bl06LiveRun_231226)

- At the owner's request, scenarios 1, 2 and 4–11 of `docs/BL-06-ManualTests.md` run with Lc0 v0.32.1 (CPU) in the
  UI tests' window: six app starts on one data folder, Lc0's folder copied and its copies renamed, unplugged and
  replaced between the starts (a test file and script of the live harness, not committed). All OK; the results in
  the doc, with what wasn't as by hand (FakeUci as the bundled engine, the board's drop call for moves, no native
  dialogs, strength judged by the analysis: Lc0 at level 1 11 % accuracy with 3 blunders, at level 5 98 %).
  Scenario 3 was the owner's (OK, 2026-12-22).
- Filed: BL-56 (the Found rows can be below the dialog's list), BL-57 (About's "The LCZero Authors., which").
- Left: the owner's word whether BL-06 closes on this run, or after a pass of their own.

### 2026-12-23 — closed (branch: docs/bl06Close_231226)

- Done in four steps: any UCI engine in `UciConnector` (#313), choose and check (#314), the engine at the game's setup
  (#315), find engines (#316, with the fix for Lc0's MultiPV lines, `UciInfoLine`). The analysis stays on the default
  engine (the owner, plan's Q8).
- Hand tests: scenario 3 by the owner (2026-12-22), 1, 2 and 4–11 in the live run with the real Lc0 (#317), all OK;
  the owner closed it on that run (2026-12-23).
- Follow-ups open: BL-52 robot vs robot, BL-53 download engines, BL-54 robot characters, BL-55 UCI options per engine,
  BL-56 (the Found rows out of view), BL-57 (About's "Authors., which").
