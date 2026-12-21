# LI-08: what lichess.org answered (recorded 2026-12-21)

Two test accounts (A white, B black), a casual Rapid 10+0 game made by a challenge, played through the Board API with
a throwaway script (not in the repo; tokens were read from a file outside it and never printed): the chat before the
first move, odd texts, a rejoin, four moves, a draw offer and a takeback request (both declined), a resignation, and
the chat after it. Account names are written A and B.

| Question | Answer |
|---|---|
| Does the stream echo our own line? | **Yes**: the sender gets its own `chatLine` too, at once |
| `chatLine` | `{"type":"chatLine","room":"player","username":"B","text":"Good luck"}` |
| `GET /api/board/game/<id>/chat` | `[{"text":"Hello","user":"A"},{"text":"Good luck","user":"B"}]`, oldest first; Lichess's own lines are in it, `"user":"lichess"` |
| `POST` | `room=player&text=…` → `200 {"ok":true}` |
| 141 characters | `400 {"text":["Maximum length is 140"],"error":{"text":["…"]}}`: **`error` is an object**, the words are in **the account's language** (Russian here), whatever `Accept-Language` says. The limit counts UTF-16 units of what was sent, before emoji are dropped |
| Empty text | `400 {"text":["This field is required"],"error":{…}}` |
| What the server changes | trims; **drops tabs and line breaks; drops emoji and "other symbols"** (`😀 ♟ ❤ ☺ ✓`; letters like `é я` stay); keeps inner spaces (`a 😀 b` → `a  b`); `<b>`, `&amp;`, quotes, a URL and `+ &` stay as typed. A line of emoji only: **`200` and no line at all** |
| Lichess's own lines | **in the stream** as `chatLine`, `room` `player`, `username` `lichess`: `Black offers draw`, `White declines draw`, `Black proposes takeback (2...Nc6)`, `White declines takeback` (not seen: a line for a resignation) |
| A rejoin (a second game stream) | its `gameFull` has **no chat** (no `chatLine` follows): the chat must be asked with `GET`. **A second stream of the same account closes the first one** (eof) |
| After the end | the streams close after the final `gameState` (`status: resign`); **`POST` still answers `200` for both players and `GET` shows the lines, 25 s later too**; a `POST` with `room=spectator` by a player also answered `200` |
| A game that doesn't exist | `404 {"error":"No such game"}` for `GET` and `POST` |
| 8 short lines in 1.2 s | all `200`: no 429 reached (not tried further, to leave the accounts alone) |

Not reachable with two ordinary accounts: a closed chat or a kid-mode account's answer (the `Chat failed: …` shown
under the input is the server's own words, as above), and a 429.

What it changed in the app: `OnlineClient::chatText` drops the same characters before sending, so the stream's echo
matches our row (else a line with an emoji showed twice); `errorMessage` reads the reason of a refused form out of the
`error` object.
