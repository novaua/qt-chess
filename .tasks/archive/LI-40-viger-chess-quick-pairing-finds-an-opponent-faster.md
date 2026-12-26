---
id: LI-40
title: "Viger Chess: quick pairing with bots, any clock, and who else is waiting"
type: task
status: done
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

### 2026-12-26 — U13: who else is waiting (branch: features/whoElseIsWaiting_261226)

- 10 seconds into a search, on either path, then every 3 seconds: `GET /x/seek/near`. Under the waiting line (`NearSeeks.qml`): up to
  three searches, each with "Play 5+0" (join), and "Any blitz" (widen; the search's tile is then that one). A search that is gone is
  said, and ours waits on.
- A joined game has the other's clock and rating: from the sending on `seekMatches` asks neither. New opponent repeats what was asked
  for, not the game it met.
- Checked: `RookrelaySeekTest` (12), `tst_rookrelay` `test_3_2_nearSeeks`, all 614 Qt tests, all UI test files, the scene
  `quick-pairing-nearby`. On the owner's server, two guests with the app's `OnlineClient` at 3+0 and 5+0: each saw the other after
  13 s, one join opened the same 5+0 game in both. Not played there from the app's window.
- The code review since LI-38 found two things, both fixed: a 429 ended the questions; a bot's Rated choice (LI-39) wasn't asked again
  with a new list or when an account took the guest's place.
