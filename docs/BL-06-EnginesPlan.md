# BL-06 Other chess engines: choose, check, find: the plan

This plan was checked against `develop` at `1897f0c` (2026-12-22). It covers the owner's input of 2026-12-22, point by
point, and was tried against a real second engine: Lc0 v0.32.1 (the CPU/DNNL build, with its network
`791556.pb.gz` beside the exe).

## What is there today

| | Today | Where |
|---|---|---|
| Which engine | `./engines/stockfish.exe` beside the app, else `stockfish.exe` on `PATH`; `CHESS_ENGINE_PATH` forces one (FakeUci in the tests) | `UciConnector::EngineCandidates()` |
| Check at start | `uci` → `uciok` for each candidate, 5 s, async; the name from `id name` | `AppInfo::probeEngine()`, `AppServices::start()` |
| Settings | Computer: the engine's name and path, or "not found". A comment marks where BL-06's "Change…" goes | `SettingsPage.qml:236` |
| Levels 1–2 | `go depth 6` / `8` with MultiPV 12 / 8, then `PickWeakMove` | `EngineLevel.h` |
| Levels 3–5 | `UCI_LimitStrength` + `UCI_Elo` 1320 / 2000 / 3190, `go movetime` | `UciConnector::SetDifficulty` (clamped to Stockfish's 1320–3190) |
| Analysis | `go depth 10 / 14 / 18` per position, MultiPV | `GameAnalyzer`, `UciConnector::GetCandidateMoves` |
| Chess960 | `UCI_Chess960`; an engine without it throws | `UciConnector::SetChess960` |
| Rating | every finished robot game by level (`GameRecord::rateable`) | `gamelibrary.cpp:90` |
| Texts naming Stockfish | the missing-engine hint, the levels help ("Levels 3–5 use Stockfish's built-in strength limit"), About's credit | `SettingsPage.qml:241, 425`, `LevelsHelpDialog.qml:111` |

Two other parts take the engine from `EngineCandidates()` by themselves: `ChessEnginePlayer` (the robot) and
`GameAnalyzer`. Nothing records which engine played a game.

## What Lc0 showed (a real run)

- **It has no strength limit:** no `UCI_LimitStrength` and no `UCI_Elo`. With Lc0 today, levels 3–5 throw at
  `SetOption` ("Unknown option"): the robot can't start.
- **It has `UCI_Chess960` and `MultiPV`** (to 500), so Chess960 and the weak-move picker work.
- **Its depth isn't Stockfish's.** On the CPU build it searches about 170 nodes a second: `go depth 10` took 18.5 s
  for one position. Analysing a 40-move game at "Fast" would take about 25 minutes, and "Deep" (18) would never
  finish. Level 2's `go depth 8` takes several seconds a move. **A search by depth needs a time cap** for every
  engine but Stockfish. A GPU build is much faster, but it can take seconds to start its backend on the first `go`.
- **It prints a banner** (ASCII art, "Search algorithm: classic") before `id name`. Today's parser ignores those
  lines, which is right.
- **It loads its network at the first `go`, not at `isready`.** It finds the network beside its exe
  (`WeightsFile <autodiscover>`). We ran it from its own folder. The app runs every engine from the app's working
  directory, so it should **start each engine in the engine's own folder**: Lc0's `lc0.config`, and the NNUE files
  of some engines, are relative paths.
- **Its scores are `score cp`** (its default `ScoreType WDL_mu` prints cp), so the analysis can read them.
- **The exe alone doesn't run.** It needs `dnnl.dll`, `mimalloc-*.dll` and the network beside it (see "Copy
  binaries" below).

## The owner's points, one by one

### 1. A proper settings page for engines: **yes**

Settings → Computer keeps one row for the robot's engine (name, path, state) with a **Change…** button, which
opens an **Engines** dialog:

- A list of engines: name (`id name`, e.g. "Lc0 v0.32.1"), path, state (checked ✓ / checking… / failed: why /
  missing). The bundled Stockfish is always first and can't be removed.
- Choose one: the robot and the analysis use it from the next game or analysis on (a game going on keeps its
  engine).
- **Add engine…** (a file dialog, `.exe`), **Find engines** (point 2), **Check again**, **Remove** (from the list
  only: no file is ever deleted).
- What the engine can do, from its check: Chess960 yes/no, strength limit (its Elo range) or "no strength limit",
  how long it took to start and to make its first move.

### 2. Detect engines automatically: **yes, when asked**

**Find engines** looks, without going deep, in:
- `engines\` beside the app (the installer's Stockfish) and `<data>\engines\` (for downloads later, point 7);
- the folders on `PATH` (this also covers WinGet's `Links` and Scoop's `shims` when they are on it);
- a folder the user picks (**Look in a folder…**), two levels deep. For example, picking `D:\Tools` finds
  `D:\Tools\lc0-v0.32.1-windows-cpu-dnnl\lc0.exe`.

It matches `.exe` names against a list of known open-source engines, kept as a resource file so it is easy to
extend: `stockfish*` (the official downloads are named `stockfish-windows-x86-64-avx2.exe`, which today's
`PATH` lookup misses), `lc0*`, `berserk*`, `ethereal*`, `rubichess*`, `koivisto*`, `igel*`, `caissa*`,
`obsidian*`, `plentychess*`, `viridithas*`, `alexandria*`, `clover*`, `seer*`, `arasan*`, `texel*`, `weiss*`,
`halogen*`, `fairy-stockfish*` (variants: useful for LI-01B Crazyhouse), and the free `dragon*` / `komodo*`.

Each match gets the quick check (`uci` → `uciok`) before it is listed. **Why only when asked, not at every
start:** finding means running exes picked by their name, which the user should start themselves. A start only
checks the chosen engine (point 8).

### 3. A path to an engine's exe: **yes**

**Add engine…** opens a file dialog. The full check (point 5) runs before the engine is added. One that fails
isn't added, and the dialog says why ("didn't answer `uci` within 10 s", "its move e2e5 isn't legal", …).
Arguments on the command line aren't needed for v1: engines take their settings through UCI options (point 9).

### 4. The user chooses among found and added engines: **yes**

The choice is **for this computer, not per profile**: a path is the machine's, and engines aren't exported with
a profile (Q4). It is kept in `<data>/engines.json`, written with `AppConfig::writeFileAtomically`:

```json
{ "version": 1, "chosen": "lc0-1",
  "engines": [ { "id": "lc0-1", "path": "D:/Tools/lc0-v0.32.1-windows-cpu-dnnl/lc0.exe", "origin": "added",
                 "name": "Lc0 v0.32.1", "author": "The LCZero Authors.",
                 "check": { "ok": true, "at": "2026-12-22T14:03:00Z", "size": 2412544, "modified": "…",
                            "chess960": true, "multiPv": true, "elo": null, "firstMoveMs": 310 } } ] }
```

The bundled Stockfish isn't stored: it is always there when found. `CHESS_ENGINE_PATH` still forces the one engine
(the tests), and the list then shows only that engine.

### 5. The app checks the engine: `uci`, a few moves, exit: **yes**

`EngineCheck` (ChessGui) runs the real `UciConnector` on a thread of its own, as `GameAnalyzer` does. That way it
checks the same code the robot will use, not a copy of it:

1. Start it in its own folder; `uci` → `uciok` within 10 s. Read `id name`, `id author` and the options with their
   ranges (`UCI_Elo … min 1320 max 3190`).
2. `isready` → `readyok` within 30 s (networks load).
3. `ucinewgame`, then a short game against itself from the start position: 6 plies at `go movetime 200`. Each
   `bestmove` must be legal there (checked with `ChessCore`).
4. With `MultiPV`: one search with MultiPV 3 must give three lines (levels 1–2 need it).
5. With `UCI_Chess960`: one move from a Chess960 start.
6. `quit`; kill it if it is still running 2 s later.

The result goes into `engines.json`: ok or the failed step and why, what it can do, the times. **The robot and the
analysis use an engine only after its check passed.**

### 6. Two-player games: engine vs engine ("bot battles"): **a ticket of its own, after BL-06**

Worth doing, but it is a new mode, not engine selection:
- two robots at once: two `EngineWorker`s; `ChessConnector` has one today;
- a watch-only board: no input, pause and speed, the result, the PGN;
- its own setup dialog: the engine and level for each side, the time per move or a clock.

It needs BL-06's engine list: **BL-52** (decided, Q7; the owner's setting, off by default: B below). BL-06 gives
the other cross-engine game, a person against any engine.

### 7. Copy engine binaries into our own folder: **no**

- An engine often isn't one file. Lc0 needs `dnnl.dll`, the `mimalloc` DLLs and its network beside it; a CUDA
  build needs hundreds of MB of DLLs. A copy of the exe alone doesn't run.
- An engine the user updates in place wouldn't reach the copy.
- The GUIs we know don't copy: Arena, Cute Chess, BanksiaGUI, ChessBase and En Croissant all point at the exe
  where it is. The owner made the same point.
- **The exception:** an engine **the app downloads** (point 8) goes into the app's own `<data>\engines\<name>\`,
  as En Croissant does.

### 8. Download known open-source engines: **later, a ticket of its own**

Useful (Stockfish's updates, Lc0 with a network), but it is bigger than it looks:
- picking the build for the CPU (Stockfish: `avx2`, `bmi2`, `avx512`, `vnni`; Lc0: CPU, CUDA, DirectML). The
  installer's `Resolve-Stockfish.ps1` / `Prepare-Stockfish.ps1` do part of this, in PowerShell;
- unzipping: Qt has no public zip API, but Windows 10+ has `tar.exe`, which unpacks zip; a SHA-256 check for each
  download, as the installer does;
- Lc0's network is a separate download of 40–100+ MB, and which one to pick is a choice;
- licences (GPL for both), shown before the download.

**BL-53** "Download engines" (Stockfish's update first, then Lc0), after BL-06 (decided, Q7).

### 9. Check the engine's health at start, asynchronously: **yes**

This replaces `AppInfo::probeEngine()`'s look at the candidates:
- **The chosen engine:** is the file there, with the same size and time as when it was checked? Then the quick
  handshake only (as now, 5 s from the process's start, BL-49). If the file changed (updated), the full check runs
  again in the background.
- **Missing or failing** (a moved file, an unplugged drive, a deleted `PATH` entry): it is marked **missing** in
  the list. The robot falls back to the bundled Stockfish for this run, and the window says so once: "Lc0 wasn't
  found at D:\Tools\…; the robot plays Stockfish." The choice stays, so a drive plugged back in works again (Q2).
- Settings and each game page's moves panel look again while it is missing, as they do today.

**UCI options per engine** (Threads, Hash, `WeightsFile`, `SyzygyPath`, Lc0's `Backend`) would be a later step.
v1 runs each engine with its own defaults (Q6).

## What has to change for any engine (found while checking)

These parts of the robot and the analysis assume Stockfish. Without these changes, choosing an engine isn't enough:

- **`UciConnector` takes the engine's path** (`Init(path)`). `EngineCandidates()` stays only for the default and
  `CHESS_ENGINE_PATH`. It starts the engine in the engine's own folder (`QProcess::setWorkingDirectory`).
- **Option ranges:** the `option name … type spin … min … max …` lines are read with their ranges. `SetDifficulty`
  clamps to **the engine's** `UCI_Elo` range, not 1320–3190. `HasOption(name)`.
- **Levels for an engine without a strength limit** (Lc0, and any engine without `UCI_Elo`): levels 1–4 use the
  weak-move picker (MultiPV and `PickWeakMove`, a lower temperature at each level), and level 5 plays at full
  strength with its move time. An engine that has `UCI_Elo` uses it for levels 3–5 as Stockfish does (clamped to
  its range). `EngineLevel` gets the second set of profiles; the levels help names the engine and says which way
  it plays. An engine with neither `UCI_Elo` nor `MultiPV` gets only level 5 (Q3).
- **A time cap on every depth search:** `go depth N movetime T` (UCI stops at whichever comes first; the check
  confirms the engine honours both). The robot's levels 1–2 get about 1.5 s. The analysis gets a cap per setting
  (Fast 1 s, Normal 3 s, Deep 8 s a position). Stockfish reaches the depth first, so it plays and analyses as
  today.
- **Timeouts:** a line read during a search waits for the move time plus a margin, not a fixed 10 s, because a GPU
  engine's first `go` is slow. The handshake stays 10 s, and `isready` gets 30 s.
- **Which engine played:** the record, the cards, the PGN and the app log name it (D below).
- **The rating:** the levels' Elo is Stockfish's, so **only games against the bundled Stockfish are rated**
  (`GameRecord::rateable`, like Chess960 today). Games against other engines are kept and counted in the
  statistics, not rated (Q1).
- **Chess960 with an engine without `UCI_Chess960`:** the computer-game dialog offers Chess960 only when the chosen
  engine has it, instead of today's throw when the game starts.
- **Texts:** the missing-engine hint, the levels help and About name the chosen engine. About credits Stockfish
  (bundled), and a chosen engine is shown with its `id author`.
- **QML:** a new typed singleton `Engines` (`EngineList`: the list model, `chosen`, `add`, `remove`, `find`,
  `lookIn`, `check`) in `ChessPlusPlus`, registered by `AppServices`. It isn't part of the game, so it isn't
  forwarded through `ChessConnector` (rule 2). `ChessConnector` takes the chosen engine's path when a game or an
  analysis starts. `AppInfo.engineFound` / `engineName` either become `Engines`' or forward to it, so that
  `AnalysisSummary` and the Analyse buttons keep working.
- **Android (later):** an engine chosen by its path is a desktop feature. On Android an engine has to ship inside
  the app, so the list's "bundled" part is the part that carries over.

## Tests

- **FakeUci gets modes** (environment variables, as `FAKEUCI_DELAY_MS`): no `UCI_Elo`, no `UCI_Chess960`, no
  `MultiPV`, a banner before `id name`, a slow `isready`, an illegal move, no `uciok`. Its tests:
  `ChessTests/FakeEngineTests.cpp`.
- **ChessQtTests:**
  - `EngineCheck` against each FakeUci mode (pass, or fail at the right step) and against Stockfish;
  - `EngineList`'s `engines.json` (written, read, a missing file, a changed file);
  - Find in a temporary folder under `CHESS_TEST_DATA_DIR` with copies of FakeUci named `lc0.exe` and
    `stockfish-windows-x86-64-avx2.exe` (found) and `notes.exe` (not);
  - `UciConnector` option ranges and the `UCI_Elo` clamp.
- **UI tests:** Settings → Change… → the list. Add an engine (a FakeUci copy): no UI test drives a native file
  dialog today, so the test gives the path to `Engines.add` and checks the dialog's list and states. Choose it, and play a robot move at level 3 (the picker,
  no `UCI_Elo`). Remove it. A chosen engine that is gone at start: the fallback and its message. Chess960 is hidden
  for an engine without it.
- **Screenshots:** the Engines dialog (list, checking, failed), as new scenes; the Settings row.
- **Hand tests** (`docs/BL-06-ManualTests.md`): Lc0 (CPU) added by path and by Look in a folder: a game at levels 1,
  3 and 5, and an analysis at Fast; a Stockfish download on `PATH` under its long name; the engine's folder
  renamed while the app is closed; a USB drive unplugged.

## The owner's second input (2026-12-22)

### A. Robot characters, depending on the engine: **BL-54, after BL-06 step 3**

**The owner's choice:** a character is an engine, a level and a style. It has a name, an avatar and a short bio,
for example a sharp Stockfish tactician or a calm, positional Lc0. The style is made of what the robot can already
vary, plus one new thing:

- how it picks its move: the picker's candidates and temperature, or the engine's `UCI_Elo`;
- its time per move;
- the variety of its openings (new): the first plies picked among the best moves at a higher temperature, so it
  doesn't play the same game twice;
- later, its engine's own options (Lc0's `Contempt`, a network): those need BL-55, UCI options per engine.

The built-in characters are in a resource file. Each names the engine family it needs, matched on `id name`
("Stockfish", "Lc0"), and it is offered only when such an engine is in the list and passed its check. Worth
trying for Lc0: the **Maia** networks (trained on Lichess games, one per rating from 1100 to 1900, played at one
node a move) play like people of that rating. A Maia character needs the network file chosen (`WeightsFile`,
BL-55) and `go nodes 1`. **The rating (Q1):** the five plain levels on the bundled Stockfish stay rated, and every
character is unrated, because a style changes its strength. Its plan is written when it starts.

### B. Two robots against each other, with different engines, a setting off by default: **BL-52**

Point 6 above, with the owner's switch: Settings → Computer → **Robot vs robot games**, off by default. When it is
on, the new-game choices offer it, and each side picks its engine (a character, once BL-54 is there) and its level.
Its games are kept with both engines, and they are never rated.

### C. The engine chosen at the game's setup: **in BL-06 (step 3)**

**The owner's choice:** at the setup only. The computer-game dialog gets an **Engine** box: the engines whose
check passed, with the Settings choice (now *the default engine*) first; the dialog remembers the last one picked,
as it does the side. The game keeps its engine: **Rematch** and **Play from here** take the same one. There is no
change during a game, as there is none for the level.

**Continue** with the game's engine gone: the dialog says "Lc0 isn't there any more; continue against Stockfish?".
The record then keeps each stretch, `engines: [{ name, fromPly }]` (one entry in every other game). Characters
(BL-54) later take the box's place: a character brings its engine.

### D. The game's records show the level and the engine: **in BL-06 (step 2)**

The level is recorded today, but the engine isn't:
- **The kept record:** `engine` (its `id name` and `id author`; not the path, which belongs to this computer),
  besides `level`. The game cards and the robot avatar's tooltip say "Lc0 v0.32.1 · level 3".
- **The PGN:** the robot's player tag is the engine's name ("Lc0 v0.32.1"), and the Event says "Casual game vs the
  robot, level 3 (Club Player)" as today. A game from before BL-06 says "Stockfish" (no old formats before the
  release).
- **The app log:** a line when a robot game or an analysis starts: the engine's name, path and version check, the
  level and how it plays (`UCI_Elo` *n* or picker *k*/*t*), the time caps. Another line when it falls back to
  Stockfish. These lines turn a bug report into "which engine was it".

## Steps (one PR each)

1. **Any engine, no UI.** `UciConnector` by path, working folder, option ranges, `HasOption`, the time caps,
   timeouts, `EngineLevel`'s profiles for engines without a strength limit, the Chess960 check. FakeUci's modes and
   their tests. The app still uses only the bundled Stockfish, which plays and analyses as before (the screenshots
   unchanged).
2. **Choose and check.** `EngineCheck`, `EngineList` and `engines.json`, the singleton `Engines`; Settings'
   Change… and the Engines dialog (Add engine…, choose the default, Check again, Remove). The robot and the
   analysis use the default engine. The start check and the fallback. The record's `engine`, the cards, the PGN,
   the log lines (D), the texts, rating only against Stockfish. UI tests, scenes, hand tests.
3. **The engine at the setup** (C): the computer-game dialog's Engine box. Rematch, Play from here and Continue
   keep it, and the record's `engines` stretches cover a fallback at Continue.
4. **Find engines.** The list of known names, the places, Look in a folder…, its tests.

Follow-ups, filed: **BL-52** Robot vs robot (point 6, B), **BL-53** Download engines (point 8), **BL-54** Robot
characters (A), **BL-55** UCI options per engine (point 9, Q6).

## Decided (the owner, 2026-12-22)

Q1–Q7 as proposed:
- **Q1** Only games against the bundled Stockfish are rated. Other engines' games are kept, not rated.
- **Q2** A chosen engine that is missing at start: fall back to Stockfish with a message, and keep the choice.
- **Q3** An engine without a strength limit: the picker for levels 1–4, full strength at 5. The levels help says so.
- **Q4** The default engine is for this computer, not per profile. Choosing an engine per game is now in BL-06
  (C, step 3).
- **Q5** Find engines only when asked.
- **Q6** UCI options per engine: later (BL-55).
- **Q7** Robot vs robot (BL-52) and Download engines (BL-53) filed now.

Then: the engine is chosen at the setup only, never during a game (C); a character is an engine, a level and a
style (A).

**Q8** (the owner, 2026-12-23, after analysing games with Lc0): the analysis keeps running the **default engine**
(Settings → Computer → Change…), not the engine a game was played against; one engine for every analysis keeps
accuracy and marks comparable between games.
