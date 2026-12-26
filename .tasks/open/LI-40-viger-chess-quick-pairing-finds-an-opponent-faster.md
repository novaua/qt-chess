---
id: LI-40
title: "Viger Chess: quick pairing with bots, any clock, and who else is waiting"
type: task
status: in_progress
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

## Resolution

### 2026-12-26 — U12: Allow bots, any clock (branch: features/quickPairingWishes_261226)

- The waiting `/x/seek` is live on the owner's server: an empty line every 6 seconds.
- "Allow bots" (`AppSettings.quickBots`, off at first; casual only, so off while Rated is chosen; the Custom seek takes it too) and five
  tiles, "Any bullet" to "Any classical" and "Surprise me". The trait `seekWishes`; `OnlineHub::CoreVersion` is 10.
- The game is the one the search's own answer names, on both paths; nobody came: the server's words, at once. New opponent repeats
  the wish.
- Checked: `RookrelaySeekTest` (6), `tst_rookrelay` (`test_3_1_quickPairingWishes`). On the owner's server with guests: a bot
  took the seat after 16.6 s (the request alone, not from the app's window); with the app's `OnlineClient`, "Any blitz" was
  alive after 125 s, then met a 3+2 search, and both clients opened that game.
- Left: U13, who else is waiting.
