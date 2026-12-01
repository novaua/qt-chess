# rookrelay: the game export, as Lichess's

A request from Chess++ to rookrelay (2026-12-01; Chess++ ticket LI-22). Its companion is
[`chesspp-connection.md`](chesspp-connection.md), which lists the rest of the API that Chess++ uses.

## In short

After a rated game ends, Chess++ shows the player's rating change on the result card ("Rating 1741 +241"). It
gets the change from the game's export, as it does on lichess.org. rookrelay's export refuses Chess++'s request,
and gives PGN where Chess++ asks for JSON, so the rating change is never shown on rookrelay.

**Wanted:** `GET /game/export/{gameId}` as Lichess's "Export one game": it takes Lichess's query parameters, and
with `Accept: application/json` it answers the game as JSON, with each player's `ratingDiff`.

## What Chess++ sends

Once a rated game has ended (not for an aborted game), after 1 s, and again after 2 s and 4 s while the answer
has no `ratingDiff` yet:

```http
GET /game/export/{gameId}?moves=false&clocks=false&evals=false&opening=false
Accept: application/json
Authorization: Bearer <the player's token>
```

From the answer it reads only `players.white.ratingDiff` and `players.black.ratingDiff` (integers). Both must be
there; otherwise it asks again, three times in all, then shows no change.

## What rookrelay answers today

Seen on 2026-12-01 against server version 0.0.0, rated game `BKgDSk8z` (Robot1 vs G-Master1, Blitz 3+2, White won
by resignation):

| Request | Answer |
|---|---|
| Chess++'s request, above | `400 {"error":"querystring must NOT have additional properties"}` |
| The same without the query string | `200`, PGN (`[Event "Rated Blitz game"] …`), although JSON was asked for |

The game stream did carry the change, in the game's last `gameState`:
`"ratingDiff":{"white":241,"black":-241}`. The export has no such field, so Chess++ can't read it there.

## What is wanted, as Lichess's API has it

Lichess's operation is "Export one game" (`gamePgn`): https://lichess.org/api#tag/Games/operation/gamePgn. Its
OpenAPI source is `doc/specs/tags/games/game-export-gameId.yaml` in https://github.com/lichess-org/api.

### Path and sign-in

`GET /game/export/{gameId}`, an 8-character game id, with no `/api` prefix. Lichess's spec needs no token for it
(`security: []`). Chess++ sends its token anyway, so a token must be accepted.

### Query parameters

All are booleans (`true` / `false`). Lichess's defaults:

| Parameter | Default | Meaning (Lichess) | rookrelay |
|---|---|---|---|
| `moves` | true | the PGN moves; in JSON, a `moves` field | **needed** (Chess++ sends `false`) |
| `clocks` | true | the clock at each move: PGN `[%clk …]` comments, JSON `clocks` (centiseconds) | **needed** (sent `false`) |
| `evals` | true | analysis evaluations, when there are any | **needed** (sent `false`); rookrelay has none, so it changes nothing |
| `opening` | true | the opening's name | **needed** (sent `false`); may change nothing |
| `tags` | true | the PGN tags | accept |
| `pgnInJson` | false | the whole PGN in the JSON, as a `pgn` field | accept |
| `accuracy` | false | each player's accuracy (JSON only) | accept, may ignore |
| `division` | true | the middlegame and endgame plies (JSON only) | accept, may ignore |
| `literate` | false | textual notes in the PGN | accept, may ignore |
| `withBookmarked` | false | `bookmarked: true` when the signed-in player bookmarked the game | accept, may ignore |

"Needed": Chess++'s request fails without it. "Accept": a request with it must not be refused, even where
rookrelay has nothing to give for it.

### The answer's format

Chosen by the `Accept` header:

- `application/json`: the game as JSON (below);
- `application/x-chess-pgn`, or no `Accept` header: PGN, as rookrelay answers today. PGN stays the default.

### The JSON

Lichess's `GameJson` schema. Required fields:

| Field | Type | Example from `BKgDSk8z` |
|---|---|---|
| `id` | string | `"BKgDSk8z"` |
| `rated` | boolean | `true` |
| `variant` | string | `"standard"` |
| `speed` | string | `"blitz"` |
| `perf` | string | `"blitz"` |
| `createdAt` | ms since 1970 | `1796120304764` |
| `lastMoveAt` | ms since 1970 | the last move's time |
| `status` | string, Lichess's status names | `"resign"` |
| `players` | object: `white`, `black` | below |

Each player (`GamePlayerUser`) has `user` `{ id, name }` and `rating` (the rating before the game), and may have:

- `ratingDiff`: integer, the change this game made. **This is what Chess++ needs**, on both players of a rated game
  once the new ratings are computed. A casual or aborted game has none.
- `provisional`: boolean.

Optional fields, when they apply: `winner` (`"white"` / `"black"`; none for a draw), `moves` (when `moves=true`),
`clock` `{ initial, increment, totalTime }` (seconds), `initialFen`, `source`.

For the game above, an answer Chess++ reads would be (the times are examples):

```json
{
  "id": "BKgDSk8z",
  "rated": true,
  "variant": "standard",
  "speed": "blitz",
  "perf": "blitz",
  "createdAt": 1796120304764,
  "lastMoveAt": 1796120310000,
  "status": "resign",
  "players": {
    "white": { "user": { "id": "33umnq3e", "name": "Robot1" }, "rating": 1500, "ratingDiff": 241, "provisional": true },
    "black": { "user": { "id": "vswi62o0", "name": "G-Master1" }, "rating": 1500, "ratingDiff": -241, "provisional": true }
  },
  "winner": "white",
  "clock": { "initial": 180, "increment": 2, "totalTime": 260 }
}
```

## Done when

```bash
S=http://u-mac-10.local
# Chess++'s request: 200, JSON, both ratingDiff
curl -s -H "Accept: application/json" "$S/game/export/BKgDSk8z?moves=false&clocks=false&evals=false&opening=false"
# No Accept header: PGN, as today
curl -s "$S/game/export/BKgDSk8z"
# A casual game (e.g. 9c3xEX0Z): JSON without ratingDiff
curl -s -H "Accept: application/json" "$S/game/export/9c3xEX0Z?moves=false"
```

Then in Chess++: a rated game with a clock, played to its end, shows "Rating … +N" on the result card.

## Also seen (not needed by Chess++)

A `POST` with `Content-Type: text/plain` and an empty body is refused (`400 {"error":"body must be object"}`), for
example a move posted that way. A `POST` with no body, or an empty form body, works. Lichess takes all of these.
Chess++ sends no body, so nothing breaks; a browser's or a script's default `text/plain` would.
