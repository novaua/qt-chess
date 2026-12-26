---
id: LI-38
title: "Viger Chess: a move survives a database restart; the request id in the log"
type: task
status: done
priority: high
---

# LI-38 Viger Chess: a move survives a database restart; the request id in the log

The spec: [`docs/rookrelay/chesspp-update-251226.md`](../../docs/rookrelay/chesspp-update-251226.md), **U9 and U10**. For our server only; lichess.org stays exactly as today.

- **U9:** while the server's database restarts, any call may answer 503 with `Retry-After: 5`. `OnlineClient::postMove` takes the
  move back on every status from 400 up, and the player makes it again on a running clock. Instead: keep the move on the board and
  send it once more after that time, only if it is the same game and the move still waits for its answer. If the second try fails
  too: `resyncGame()`, no taking back (the first try may have been played).
- A 503 **without** `Retry-After` is a refusal ("New games are paused for now. …"): show it, no second try.
- **U10:** the answer's `X-Request-Id` in the log lines of a failed call.

**Done when:** a test server that answers 503 once and then 200 gives a move that is played once and never leaves the board.
**Tests also:** 503 twice; 503, then a 4xx; the game left or changed while waiting; a 503 on Lichess as today.

## Resolution

### 2026-12-26 — U9 and U10 (branch: features/moveSurvivesRestart_261226)

- The trait `retryAfter` (Viger Chess only; `OnlineHub::CoreVersion` 8, the plugins' JSON too: build the solution again).
- A move's 503 with `Retry-After`: it stays on the board and is sent once more after that time, unless it was played, taken
  back or its game left meanwhile. A second refusal: `resyncGame()`. A wait of more than 30 s counts as a refusal.
- From the code review: a game that ends during the wait takes the move back first (it was kept with it); a mate is sent again
  even when the player has left the result.
- A 503 without `Retry-After`: "Move failed: <the server's text>", the move is taken back. Lichess: as before.
- `X-Request-Id`: one log line for every refused call that has it (`OnlineClient::logRequestId`; the sign-in's too).
- Tests: `RookrelayMoveRetryTest` (12); all of `ChessQtTests` passed (601), and the UI tests. Not tried on the real server: a
  restart of its database can't be started from here.
