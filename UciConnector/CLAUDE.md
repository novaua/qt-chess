# UciConnector/

Talks to an external UCI engine (Stockfish) through `QProcess`: a static library, Qt Core only. The robot's player
on top of it, `ChessEnginePlayer`, and its thread, `EngineWorker`, are in `ChessGui/ChessGui/`.

- API: `UciConnector(path)` (BL-06: that engine; none: `EngineCandidates()`), `Init()` (also the restart after the
  engine exited: Stockfish 18+ quits on an illegal move in `position … moves`), `NewGame()`,
  `GetEngineMove(StartPosMoveRequest, moveTime)` (one line: it puts MultiPV back to 1; `Fen` empty → `position startpos`, then `Moves`),
  `GetCandidateMoves(req, count, depth, maxTime)` (MultiPV, full strength to a depth, or `maxTime` first: `go depth N
  movetime T`; the robot's levels pick one with `PickWeakMove`; the analysis; each `info` line read by
  `UciInfoLine`: rank, score, first move in any order of the fields, Stockfish's or Lc0's, whose "multipv" comes
  after "score" and is left out with MultiPV 1), `SetDifficulty(elo)` (clamped to the
  engine's `UCI_Elo` range, 1320–3190 when it gives none; throws without one), `PickWeakMove` (a candidate's `BonusCp`, the player's taste, counts on top of an ordinary
  score, never a mate's; BL-54), `Kill()` (from
  another thread, through the process's own Win32 handle), `DebugState()` (for bug reports, Release too).
- What the engine can do (BL-06), from its `option` lines: `Option(name)` (`UciOption`: type, default, `Min`/`Max`
  of a spin), `HasOption`, `HasStrengthLimit()` (`UCI_LimitStrength` and `UCI_Elo`: Lc0 has neither),
  `PlaysChess960()`; `Name()` and `Author()` (its `id name`, `id author`). `GetOption` stays the option's type line until it is set, then its value.
- A network's policy (BL-54, Maia on Lc0): `TakesNetworks()` (`WeightsFile`, `VerboseMoveStats`, `PolicyTemperature`),
  `SetNetwork(path)` (sent in the system's code page, or as the short 8.3 name, or relative to the engine's folder: Lc0 doesn't open a UTF-8 path),
  `GetPolicyMoves(req)` (`go nodes 1`: every `PolicyMove`, the likeliest first; castling as Lc0 writes it there, the king
  onto its rook, in standard chess too: `ChessEnginePlayer::WithOwnCastling` puts it right), `PickByPolicy`.
- An engine's `error …` line ends a search at once: `EngineError`, its text (a broken network fails only at the first
  search, with no bestmove); the rest up to `readyok` is read first, or the next search would take it for its own.
- Waits: the handshake 10 s, `isready` 30 s (a network loads), a line of a search 10 s plus its time.
- `SetChess960(on)` (LI-01A): `UCI_Chess960`, sent only when it changes something; it throws for an engine
  without the option when `on`.
- The engine (`EngineCandidates()`): the one the app downloaded (`SetOwnEngine(path)`, BL-53) while its file is there, then
  `./engines/stockfish.exe` beside the app, else one on `PATH`; a candidate
  that fails to start falls through to the next. `CHESS_ENGINE_PATH` names the only one instead: the tests'
  FakeUci, never Stockfish then. A path given to the constructor is used alone (a missing file throws, naming it).
  Every engine starts in its own folder (Lc0 finds its network there; not in a folder whose letters the code page
  lacks: `Init()` names it the file then, `NameOwnNetwork`, BL-53).

## Invariants
- A Chess960 game's request is always its start FEN and every move since, whatever the `PositionMode`
  (`ChessEnginePlayer::MakeRequest(history, plies, mode, start)`; `ChessEnginePlayer`, `EngineWorker` and the
  analysis get the game's `StartPosition`).
- The tests of this library are `ChessQtTests/UciConnectorTest.cpp` (they need Stockfish; `AnyEngineTests` runs
  FakeUci by its path, `FakeUciSupport.h`).
