# Chess++ and Viger Chess: what is new since 21.12.26

What Chess++ (`qt-chess`) can pick up from our server's latest API. It follows [chesspp-update-211226.md](chesspp-update-211226.md), and the changes are numbered on from there.

- **For:** a developer, or Claude Code, working in `qt-chess`. Nothing else is needed.
- **Chess++ read at:** `develop`, commit `c7a32142` (25.12.26). Lines in `OnlineClient.cpp` are at that commit.
- **Server read at:** `1feb3c4` (25.12.26), which is the version running now. Answers quoted here were sent by a local server of that commit, unless a line says otherwise. **One thing here is newer:** the waiting `/x/seek` of U12. It is written and tested, and goes live with the next version.
- **The rule for every change** is the old one: Chess++ behaves on lichess.org exactly as today.

U1 to U8 of the last document are all in Chess++.

## 1. In short

**Nothing breaks.** Everything Chess++ sends today still works and gets the same answers. The new things are mostly about finding an opponent faster.

| Change | What | Without it | Size |
|---|---|---|---|
| **U9** | A 503 while the database restarts: send the move again | a move is taken back, and the player must make it again | small |
| **U10** | Note the server's `X-Request-Id` in the log | a bug report is harder to follow on our side | very small |
| **U11** | "Play a bot": a list of the bots that are online | bots only by typing their name | small |
| **U12** | Quick pairing: allow a bot, or any clock of a speed | the player waits up to 3 minutes and may find nobody | medium |
| **U13** | While searching: who else is waiting, and join them | two people wait side by side at 3+2 and 5+0 | medium |
| **U14** | People online, and a link to Chess TV (optional) | nothing | very small |
| **U15** | The website's theme (optional) | the app does not follow the site's look | very small |

Suggested order: U9 and U10, then U11, then U12 with U13. The Christmas and Icy looks themselves are in [SeasonThemes.md](../design/SeasonThemes.md).

## 2. The changes

### U9. The server restarts its database

**What is new.** When the database restarts (automatic updates do that, and it takes a few seconds), any call may answer:

```
503   Retry-After: 5
{"error":"The server is restarting its database. Try again in a few seconds."}
```

Before, this was a 500 with `Internal error`. The streams of Chess++ are fine: they stop only on a 4xx and else try again.

**The problem.** `OnlineClient::postMove` (`OnlineClient.cpp:1574`) treats every status from 400 up as "the server did not play it" and takes the move back, with "Move failed". Here that is true, but the player's clock runs on while they make the move again.

**Do**, for our server:

1. On a move's **503 with `Retry-After`**: keep the move on the board and send it once more after that time. Do so only if it is still the same game and the move is still waiting for its answer.
2. If the second try also fails with a 5xx, or with a 4xx, call `resyncGame()` instead of taking the move back. The stream then says what is true. (If the first try was played after all, the second gets a 4xx, and the move must stay.)
3. Resign, draw and takeback offers: showing the text is enough, as today.

A 503 **without** `Retry-After` is something else: `New games are paused for now. Games that are running are not affected.`, `Quick pairing is paused for now. …`, `Rated games are paused for now. …` or `The server is stopping.` Show these, and do not try again by yourself.

**Done when:** a test server that answers 503 once and then 200 gives a move that is played once and never leaves the board.

### U10. `X-Request-Id`

Every answer has this header, and our log has the same id. Add it to the `qDebug()` lines that report a failed call to our server. With that id a report can be found on our side at once.

### U11. Play a bot

`GET /x/bots`, public, no token. Free bots come first. (The shape is from the server's code, since the local server had no bots online.)

```json
{"bots":[{"name":"Ada-bot","title":"BOT","botLevel":3,"botEngine":"stockfish","playing":false}]}
```

- **To play one:** a challenge by name, as for a person: `POST /api/challenge/{name}`. Chess++ has this already.
- **A clock is needed.** Bots decline a game without one.
- **Rated or casual:** the owner has a switch for rated games with bots. `GET /api/user/{name}` of a bot has `"botRated"`: `true` when a rated game may be asked for now. Guests always play casual.
- `playing: true`: the bot is in a game. It can be challenged, and answers when that game ends.
- `botLevel` goes from 1 to 5. An empty list is normal: hide the section then.

**Do:** a "Play a bot" list on the Online page, for our server only: name, level, "in a game". A click opens the usual challenge dialog with the name filled in. Load the list when the page opens and when the player refreshes. It needs no polling.

**Done when:** a guest starts a 5+3 game with a bot in two clicks.

### U12. Quick pairing: a bot, or any clock

Two wishes that Lichess's seek does not have. They work on **our own path only**, `POST /x/seek`. The path `/api/board/seek` keeps Lichess's shape and refuses both with a 400.

| Field | Values | Meaning |
|---|---|---|
| `allowBots` | `true` | if nobody comes, a free bot takes the seat after 15 seconds (30 while a waiting person could be joined, see U13). Casual only |
| `speed` | `bullet`, `blitz`, `rapid`, `classical`, `any` | takes any clock of that speed. Send it **instead of** `time` and `increment` |
| `time`, `increment`, `rated` | | as on `/api/board/seek` |

The body is a form, as Chess++ sends it. Two searches that both take any clock get 1+0, 5+3, 10+0 or 30+0, and 5+3 for `any` with `any`. Games without a clock are never part of it.

**The answer** depends on what the caller asks for:

| | with `Accept: application/x-ndjson` | without it (for the web page) |
|---|---|---|
| While waiting | an empty line every 6 seconds | **silence**, for up to 3 minutes |
| Found | the line `{"gameId":"TpnZyCD5"}`, then the end | the same as one JSON answer, status 200 |
| Nobody came in 3 minutes | the line `{"error":"No opponent found. Try again."}`, then the end | 408 with that body |
| Refused at the start | its status (400, 401, 403, 429, 503) with `{"error":"…"}` | the same |
| To cancel | hang up | hang up |

**Always send that `Accept`.** Then `/x/seek` answers just as `/api/board/seek` does, which Chess++ handles today, down to the last line. Chess++ sets the header on its seek already (`OnlineClient.cpp:1015`).

**Two traps in `OnlineClient`:**

1. **An older server ignores the `Accept`** and stays silent. `RequestTimeoutMs` (30 seconds, `OnlineClient.h:216`) then cuts the search, and hanging up cancels it. Before you build on it, check with `curl` (section 4) that the empty lines come. If they do not, the server is still the old version.
2. **The speed check.** `seekMatches` (`:1134`) refuses a game whose `speed` is not the one asked for. With `speed=any`, or after U13, the game may have another one, and Chess++ would never open it. Best: **take the `gameId` from the search's own answer** as the game, whatever its speed. Both paths send it. Keep `seekMatches` for Lichess and for a lost connection, but leave the speed out of it when the search takes any clock.

**Do:** in the quick-pairing part, for our server: a checkbox "Allow bots" (casual only, remembered) and buttons "Any bullet", "Any blitz", "Any rapid", "Any classical" and "Surprise me" (`any`). Without either wish keep using `/api/board/seek`, so nothing changes.

What a refusal says (400, always `{"error":"…"}`): `A search that allows bots is casual.` · `Send either speed, or time and increment, not both.` · `That clock is not available. Use one of: 1+0, 2+1, …`

**Done when:** a guest who allows bots plays within about 15 seconds while a bot is free. A search with "Any blitz" that meets a 3+2 search opens the 3+2 game. A search that waits 2 minutes is still alive.

### U13. Who else is waiting

After 10 seconds of searching, the server can name up to three searches that nearly fit.

**Ask** every 3 seconds while a search waits. It works with a search made on either path:

```
GET /x/seek/near
{"search":"miPYMsSgTib8","nearMisses":[{"id":"zazKtLRAf4Jb","name":"Player","rating":null,
  "provisional":false,"clock":"5+0","speed":"blitz","rated":false}]}
```

`rating` is `null` for a guest. A bot has `title`, `botLevel` and `botEngine` too, and is listed only if the search allows bots. `search` is the player's own search, or `null` when none is waiting: stop asking then.

| Button | Call | Answer |
|---|---|---|
| "Play 5+0" | `POST /x/seek/{id of the near miss}/join` | `{"gameId":"nGIrKiek"}`. The player's own search ends with the same game. 409 `That search is gone.` or `You are not searching any more.`: go on waiting or stop |
| "Any blitz" | `POST /x/seek/{id of the own search}/widen` | `{"ok":true}`, and the search goes on, now for every clock of its speed. 400 if it does that already |

**Do:** show the list in the waiting card, with these two buttons. After a join, the game has **another clock than the one asked for**, so U12's second trap applies here too, also with a search on `/api/board/seek`.

These calls count in the limit of 200 game actions a minute. Every 3 seconds is 20 a minute, which leaves enough room. Do not ask more often.

**Done when:** two guests search 3+0 and 5+0. After 10 seconds each sees the other, and one click starts one game in both.

### U14. People online, and Chess TV (optional)

- `GET /x/online`, public: `{"online":{"people":12,"bots":7},"games":3}`. One line on the Online page, loaded with it.
- Any game can be watched on the website: `<address>/<game id>?tv`. The list of games being shown is `GET /x/tv`. For Chess++ a link "Watch on Viger Chess" is enough.

### U15. The website's theme (optional)

```
GET /x/theme          public, Cache-Control: no-cache
{"theme":"christmas"}         or "classic", "icy"
```

For a look that follows the site ([SeasonThemes.md](../design/SeasonThemes.md), T5). Ask once when the app connects to our server. Without an answer, or with a name you do not know, keep the look you have. Never wait for it at the start of the app. Only change the look if the player has "Automatic", which is the default. By date both show Christmas on the same days, so this matters only when the site's owner chooses another look by hand.

## 3. What else has changed on the server

Nothing here needs a change in Chess++.

| Topic | Now |
|---|---|
| Rated quick pairing | players up to 500 rating points apart are paired at once (it was 200), and the range still grows with the wait |
| Blocks | quick pairing never pairs two players when one has blocked the other |
| Bots | they also play bullet and rapid |
| Empty POST | an empty body sent as `text/plain` is accepted |
| Report a problem | the website has a form for it. Its call (`POST /x/problem`) is made for that page and may change, so link to the website rather than calling it |

**Coming, not built yet:** `GET /api/games/user/{name}` will show only the latest 10 games to anybody but the player. Chess++ does not call it. If you plan "my games" from our server, tell us first.

**Still not there:** sign-in through the browser (use a token or play as a guest), Chess960, days per move, games from a position, an analysis page. `vigerchess.com` does not serve the site yet, so do not make it the default address.

## 4. Check it with `curl`

Two guests, no account and no browser. Use Git Bash.

```bash
S=http://127.0.0.1:3000                 # or the server's address
curl -s $S/x/theme; echo; curl -s $S/x/online; echo; curl -s $S/x/bots; echo
curl -s -X POST $S/x/guest              # run twice, and keep both tokens
A=<token from the first answer>
B=<token from the second answer>

# U13: two searches that nearly fit
curl -s -N -H "Authorization: Bearer $A" -d "time=3&increment=0" $S/api/board/seek &
curl -s -N -H "Authorization: Bearer $B" -d "time=5&increment=0" $S/api/board/seek &
sleep 11
curl -s -H "Authorization: Bearer $A" $S/x/seek/near; echo
N=<"id" of the near miss>
curl -s -X POST -H "Authorization: Bearer $A" $S/x/seek/$N/join; echo   # both searches end with this gameId

# U12: any blitz meets 3+2 (abort the game above first, or use two new guests)
curl -s -N -H "Accept: application/x-ndjson" -H "Authorization: Bearer $A" -d "speed=blitz" $S/x/seek &   # empty lines while it waits
curl -s -N -H "Authorization: Bearer $B" -d "time=3&increment=2" $S/api/board/seek
```
