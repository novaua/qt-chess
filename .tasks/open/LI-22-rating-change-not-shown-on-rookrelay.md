---
id: LI-22
title: "A rated rookrelay game's rating change isn't shown"
type: bug
status: open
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

**Fix, as it looks:** in `OnlineClient`, a final `gameState` (or `gameFull.state` of a finished game) with
`ratingDiff` gives `gameRatingChanged(gameId, white, black)` at once, and no export is asked then. Lichess
doesn't send it there, so its export stays as it is. A test: `FakeLichess` feeds that line; the UI's
`ratingChange` shows it (`tst_rookrelay`, a rated game of two accounts).

Also worth a word with rookrelay's side (not Chess++'s): its export takes no query and gives PGN only.

**How to see it:** link two rookrelay accounts (or one in the app, the other with `curl`), play a rated game with a
clock to its end: the result card has no rating line; the log says "the game's export not read … querystring must
NOT have additional properties".
