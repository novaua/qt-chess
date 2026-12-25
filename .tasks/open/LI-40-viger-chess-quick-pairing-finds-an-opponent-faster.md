---
id: LI-40
title: "Viger Chess: quick pairing with bots, any clock, and who else is waiting"
type: task
status: open
priority: medium
---

# LI-40 Viger Chess: quick pairing with bots, any clock, and who else is waiting

Today a search waits up to 3 minutes and may find nobody, while another player waits at a nearly equal clock. The spec: [`docs/rookrelay/chesspp-update-251226.md`](../../docs/rookrelay/chesspp-update-251226.md),
**U12 and U13**. For our server only. Two PRs, in this order:

1. **U12:** "Allow bots" (casual only, remembered) and "Any bullet / blitz / rapid / classical", "Surprise me", through
   `POST /x/seek`, always with `Accept: application/x-ndjson`. Without either wish the search stays on `/api/board/seek`.
2. **U13:** after 10 seconds the waiting card shows up to three searches that nearly fit (`GET /x/seek/near`, every 3 seconds, not
   more often), with "Play 5+0" (join) and "Any blitz" (widen).

**Traps:** `seekMatches` refuses a game of another speed, which both steps can give: take the `gameId` from the search's own answer.
A join gives another clock on `/api/board/seek` too.

**Before starting:** the waiting `/x/seek` was written but **not live** on 2026-12-25. Check with the spec's `curl` (section 4) that
the empty lines come every 6 seconds; an older server stays silent, and `RequestTimeoutMs` (30 s) then cancels the search.

**Done when:** a guest who allows bots plays within about 15 seconds while a bot is free; "Any blitz" that meets a 3+2 search opens
the 3+2 game; a search that waits 2 minutes is still alive; two guests at 3+0 and 5+0 see each other, and one click starts one game
in both.
