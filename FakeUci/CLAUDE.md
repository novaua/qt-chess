# FakeUci/

A stand-in UCI engine for the tests (BL-05 step 3): a console exe on `ChessCore`, **no Qt**. It answers what the app
asks of Stockfish (`uci`, `isready`, `ucinewgame`, `setoption`, `position`, `go`, `quit`) at once and the same way
every time. The engine is `fakeengine.h/.cpp`; `main.cpp` only reads the environment.

- Its move: the move of the game in `FAKEUCI_MOVES` (`"e2e4 e7e5 g1f3 …"`) at that ply when it is legal there (a
  promotion without its piece: a queen); else the first legal move by its UCI text (a scripted move it can't play
  is said on stderr). A test writes the whole line; the robot plays its half.
- `FAKEUCI_DELAY_MS`: how long it "thinks" before each answer (a test can leave while it thinks).
- Its one line's score: `mate 1` when its move mates, else the material after it from the side to move's view
  (pawn 100, knight and bishop 300, rook 500, queen 900), so an analysis judges the same way every time.
- Chess960 as Stockfish plays it: `setoption name UCI_Chess960 value true`, then `position fen` of a Chess960 start
  and its moves; castling as the king onto its own rook.
- `moves` (not UCI) lists its legal moves.
- Another engine than Stockfish (BL-06): `FAKEUCI_WITHOUT` (options it doesn't have: `UCI_Elo UCI_LimitStrength
  MultiPV UCI_Chess960`; not listed, setting them does nothing), `FAKEUCI_ELO_RANGE` (`"1500 2800"`),
  `FAKEUCI_BANNER=1` (a logo before `id name`, as Lc0's), `FAKEUCI_LOG` (a file: `cwd <its folder>`, then every line
  it is sent), `FAKEUCI_NAME` (its `id name`), `FAKEUCI_AUTHOR` (its `id author`, else `Chess++`), `FAKEUCI_BREAK` (`nouciok`: never says `uciok`; `illegal`: every move
  `e2e5`; the engine check's failures), `FAKEUCI_INFO=lc0` (its `info` lines in Lc0's order: `score … multipv N pv …`,
  no `multipv` with MultiPV 1).
- `FAKEUCI_NETWORKS=1` (BL-54): plays with network files as Lc0 (`WeightsFile`, …): with `VerboseMoveStats` each move's
  policy, its own move 90 %, the others 0.5 %, castling as the king onto its rook. A file that isn't there, or begins
  with `broken`: `error …` for each `position` and `go`, no bestmove.
- `MultiPV` above 1 (`setoption name MultiPV value N`): its move first, then other legal moves as lines 2..N scored
  -20000, so the robot's picker still plays the scripted move.
- `fakeuci.env` beside the exe (`NAME=value` lines) overrides the environment: a copy is another engine with its
  own modes beside the app's FakeUci (an engine added in the Engines dialog, `TestRun.copyFakeEngine`;
  `FakeUciRun::SetForThisCopy`).

Who runs it: the UI tests (`TestSetup`, through `CHESS_ENGINE_PATH`), the robot screenshot scenes
(`Take-Screenshot.ps1`), the installer's smoke test, and `ChessQtTests`: `GameAnalysisTest.cpp`, and through
`FakeUciSupport.h` (a copy in a folder of its own, its log read back) `UciConnectorTest.cpp`,
`ChessEnginePlayerTest.cpp`, `EngineCheckTest.cpp` and `EngineListTest.cpp`. Its tests:
`ChessTests/FakeEngineTests.cpp`.
