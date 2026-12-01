---
id: LI-22
title: "A rated rookrelay game's rating change isn't shown"
type: bug
status: done
priority: medium
---

# LI-22 A rated rookrelay game's rating change isn't shown

Found 2026-12-01, checking LI-18 step 5b against the owner's rookrelay server (`http://u-mac-10.local`, server
version 0.0.0) with two accounts.

**What happens:** after a rated game on rookrelay the result card never shows "Rating 1741 +241" (LI-20); the
profile's ratings come only from the next `/api/account`.

**Cause:** `OnlineClient::fetchRatingChange` / `requestGameExport` ask Lichess's JSON export,
`GET /game/export/<id>?moves=false&clocks=false&evals=false&opening=false` with `Accept: application/json`
(`OnlineCore/OnlineClient.cpp`, about line 2000). rookrelay:
- answers that query `400 {"error":"querystring must NOT have additional properties"}` (three tries, then "no
  rating change");
- without the query, sends the game's PGN even when JSON is asked for: no `players.<side>.ratingDiff`.

But rookrelay already sends the change on the game stream, in the game's last `gameState` (seen in a rated 3+2
game, Robot1 vs G-Master1, resigned):

```json
{"type":"gameState","moves":"e2e4 e7e5","wtime":179905,"btime":180000,"winc":2000,"binc":2000,"status":"resign","winner":"white","ratingDiff":{"white":241,"black":-241}}
```

(The connection doc lists `ratingDiff` among rookrelay's extra fields, section 5.2.)

**The fix: on rookrelay's side** (the owner, 2026-12-01). The request, with Lichess's API as the reference:
[`docs/rookrelay/game-export-request.md`](../../docs/rookrelay/game-export-request.md): `GET /game/export/{gameId}`
takes Lichess's query parameters and, with `Accept: application/json`, answers JSON with
`players.<side>.ratingDiff`. Chess++ needs no change for it.

Closing: once rookrelay has it, the request's "Done when" `curl` checks pass, and a rated rookrelay game in Chess++
shows "Rating … +N" on the result card. Then a `tst_rookrelay` test (a rated game, `FakeRookrelay`'s export with
`ratingDiff`) may follow.

Fallback, only if rookrelay won't change: Chess++ reads `ratingDiff` from the last `gameState` (`OnlineClient`:
`gameRatingChanged` at once, no export asked then); Lichess doesn't send it there, so its path stays.

**How to see it:** link two rookrelay accounts (or one in the app, the other with `curl`), play a rated game with a
clock to its end: the result card has no rating line; the log says "the game's export not read … querystring must
NOT have additional properties".

## Resolution

### 2026-12-01 — fixed on rookrelay's side (branch: docs/li22RatingDiff_011226)

- Cause: Chess++ reads a rated game's rating change from Lichess's JSON export; rookrelay refused its query and
  answered PGN only. The fix is rookrelay's (the owner's choice): its export now answers as Lichess's, as
  `docs/rookrelay/game-export-request.md` asked. Chess++ unchanged.
- Checked against `http://u-mac-10.local` after the server's update: the request's three `curl` checks (Chess++'s
  request → JSON with `ratingDiff` +241 / −241; no `Accept` → PGN; a casual game → JSON without it); every other
  Lichess query parameter accepted; `Accept: application/x-chess-pgn` → PGN. In the app (a throwaway UI test, not
  committed): a rated 3+2 challenge from G-Master1 accepted by Robot1, won: the result card shows "Rating 1809 +68".
- Found on the way: LI-23 (a no-clock game "not playable here").

