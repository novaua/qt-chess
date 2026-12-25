---
id: LI-38
title: "Viger Chess: a move survives a database restart; the request id in the log"
type: task
status: open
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
