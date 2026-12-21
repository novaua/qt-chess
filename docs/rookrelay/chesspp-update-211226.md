# Chess++ and Viger Chess: what changed since the connection was built

What to change in Chess++ (`qt-chess`) so that it has **chat** on our server, and what else has changed there since [chesspp-connection.md](chesspp-connection.md) (26.11.26) was built.

- **For:** a developer, or Claude Code, working in `qt-chess`. Nothing else is needed.
- **Chess++ read at:** branch `develop`, commit `5bc9b889a41da6b90a912fe2b9fd578a97542e13` (21.12.26). All files and line numbers are at that commit.
- **Server read at:** `21bb56e` (21.12.26). The answers quoted here were sent by a local server of that commit.
- **This answers LI-30** ("does rookrelay mean to serve chat?"): **yes.** Chat is meant to be there and is part of release 1.0. The owner has a switch for it, and it can be off.
- **The rule for every change** is the old one: Chess++ behaves on lichess.org exactly as today. U3 has one small exception, named there.

**The name.** The site is now called **Viger Chess**, "V Chess" where there is little room. "rookrelay" was a working name. In Chess++ the id `rookrelay` stays (U5).

## 1. In short

The connection still works, and nothing Chess++ sends has to change. LI-08 already built the chat window, and our chat has Lichess's paths and JSON. **Do not only switch the trait on:** U1 without U2 shows a guest their opponent's lines as their own.

| Change | What | Without it | Size |
|---|---|---|---|
| **U1** | Turn chat on for our server | no chat | very small |
| **U2** | Tell whose line it is by `color`, not by the name | with two guests, the opponent's lines look like the player's own, with no badge and no sound | small |
| **U3** | Clean the text as the server does | a line with two spaces in a row shows twice | very small |
| **U4** | A game with a guest: ready phrases only | typed lines are all refused, and after one phrase nothing can be said | small |
| **U5** | The name Viger Chess | the old working name on screen | small |
| **U6** | Profile links | no "Open profile" for our accounts | very small |
| **U7** | Know when a draw or takeback may be asked (optional) | the server's refusal is shown instead | small |
| **U8** | Challenge a name in another alphabet (optional) | such a player cannot be challenged by name | small |

U1 to U4 belong together, as LI-30. The others are separate.

## 2. How our chat works

| | Viger Chess |
|---|---|
| Send | `POST /api/board/game/{id}/chat` with `room=player&text=…`, as Chess++ sends it. Answer: `{"ok":true}`. No other fields are allowed |
| Receive | a `chatLine` on the game stream. The sender gets their own line back too |
| The chat so far | `GET /api/board/game/{id}/chat`: an array, oldest first. `gameFull` has no chat, so ask after a rejoin, as Chess++ does |
| Who | the two players. There is no spectator room, and the server writes no lines of its own (no draw offers, no takebacks) |
| Which token | a guest's token or a personal API token |
| **`color`** (ours) | `"white"` or `"black"` in every `chatLine` and in every element of the `GET`: the side that wrote the line |
| **With a guest in the game** (ours) | only the nine ready phrases can be sent. Between two accounts, any text |
| After the game | open for 30 days. The game stream of a finished game closes, so asking with `GET`, as Chess++ does, is right |
| Length | 140 characters, counted after the cleaning of U3. An emoji counts as one |
| Speed | 1 line a second and 20 a minute for each player, over all their games. 429 with `Retry-After` |
| Emoji | kept, unlike on Lichess |
| Bots | names end in `-bot`, `title` is `"BOT"`. They do not answer in chat |
| A blocked player | whoever blocked their opponent does not get that opponent's lines, neither on the stream nor from the `GET`. The sender is not told |
| Chat switched off by the owner | the `GET` answers `[]`, and a `POST` 403 `Chat is off.` Nothing says so before |

The nine phrases are the ones Chess++ has, spelled exactly so: `Hello`, `Good luck`, `Have fun!`, `You too!`, `Good game`, `Well played`, `Thank you`, `I've got to go` (a straight apostrophe), `Bye!`. Any of them can be sent at any time, not only before or after the end.

### What a refusal says

The body is always `{"error":"…"}` with a plain string, which Chess++ already shows as "Chat failed: …".

| Status | `error` | When |
|---|---|---|
| 400 | `Write something first.` | nothing is left after the cleaning |
| 400 | `A line has at most 140 characters.` | |
| 400 | `With a guest in the game, only the ready phrases can be sent.` | U4 |
| 400 | `Not sent: it holds a blocked word.` | a list of insults, in several languages |
| 400 | `You have just sent that.` | the same text as the player's last line in this game |
| 400 | `Only the players' chat is open.` | `room=spectator` |
| 400 | `body must have required property 'text'` and similar | a missing or an unknown field |
| 403 | `Chat is off.` | the owner's switch |
| 403 | `You cannot chat at the moment.` | the player has a chat ban |
| 403 | `You are not playing this game.` | also for the `GET` |
| 403 | `The chat of this game is closed.` | more than 30 days after the end |
| 404 | `There is no such game.` | also for the `GET` |
| 429 | `You are sending too fast. Wait a moment.` | Chess++ words its own, which is fine |

**Blocking and reporting** a player are on the website only: they need a full sign-in, which Chess++ does not have. A link to the opponent's profile page is the way there (U6).

## 3. The changes

### U1. Turn chat on

1. `RookrelayServer::traits()` (`RookrelayConnector/RookrelayServer.cpp`): add `.setChat(true)`.
2. `chatSystemUser()` stays `""`: there are no server lines.
3. `CoreVersion` stays 5 for this step: only a trait's value changes.

Two tests say there is no chat, and change with it: `ChessQtTests/RookrelayTest.cpp:101` and `ChessGuiTests/qml/tst_rookrelay.qml:109`. So do the texts in `RookrelayConnector/CLAUDE.md` and `RookrelayServer.h`.

**Done when:** a game on our server shows the chat button, and a line goes both ways.

### U2. Whose line it is

**The problem.** `ChatModel::kindOf` (`ChessGui/ChessGui/chatmodel.cpp:49-56`) compares the line's name with the player's. On our server **every guest is called `Player`**. When two guests play, the opponent's lines become "mine": in the player's colour, with no unread badge, no sound and no message.

**Do:**

1. Give `OnlineChatLine` (`OnlineCore/OnlineClient.h:16-31`) the line's side: white, black or unknown. Read it from `color` in both places: the `chatLine` branch of the game stream (`OnlineCore/OnlineClient.cpp:1399-1402`) and `OnlineChatLine::fromJson` (`:1628-1645`). Add it to `operator==`.
2. Tell `ChatModel` which side the player has. `setPeople` is called at `chessconnector.cpp:1107`, where `playingAsWhite` is known.
3. In `kindOf`, a line with a side is "mine" when it is the player's side, else "opponent". Only a line without a side is judged by its name, as today. **Lichess sends no `color`, so nothing changes there.**
4. `kindOf` and `titleOf` take only a name today. Give them the line, also where `ChessConnector` calls them (`chessconnector.cpp:2695-2699`, `:2715-2716`). Otherwise the sound and the message still go by the name.

**Done when:** with two guests, both called `Player`, the other's line shows as the opponent's, with badge and sound, both from the stream and from the `GET` after a rejoin.

### U3. The text as the server keeps it

**The problem.** The row that Chess++ adds for a sent line and its echo are matched by their text (`ChatModel::addReceived`, `chatmodel.cpp:99-114`). Our server also makes several spaces into one. "good&nbsp;&nbsp;game" comes back as "good game", does not match, and shows twice.

**Do:** in `OnlineClient::chatText` (`OnlineCore/OnlineClient.cpp:1652-1664`), after dropping characters and before cutting to 140:

1. drop these invisible characters too: U+200B, U+200E, U+200F, U+202A to U+202E, U+2060 to U+2064, U+2066 to U+2069, U+FEFF;
2. normalise to NFC (`QString::normalized(QString::NormalizationForm_C)`);
3. make runs of white space one space, and trim (`QString::simplified()` does both).

**The exception for Lichess.** `chatText` serves all servers, and Lichess keeps inner spaces (`docs/LI-08-Recorded.md`). With this change a line with two spaces in a row goes to Lichess with one. The line and its echo still match there, because the cleaned line is what is sent. If you do not want even that, do the three steps for our server only.

**Optional:** `chatText` drops emoji because Lichess does. Our server keeps them, so on our server they could be sent. Lines from the website may have emoji, and Chess++ should show them.

**Done when:** "good&nbsp;&nbsp;game" sent on our server shows once, as "good game".

### U4. A game with a guest

**How to know it.** Look at `white` and `black` in `gameFull`: a player with an account has `"profile":true`. **If either side has no `profile`, only the phrases can be sent.** That covers the player and the opponent with one rule. (A banned or deleted account has no `profile` either. It then gets the phrases only, which the server also takes.)

Lichess never sends `profile`, so the rule must hold only for a server with guests: the trait `guestSignIn()` is true for ours alone. If you prefer a trait of its own, `OnlineTraits` changes shape: check whether `CoreVersion` must go up.

**Do**, in such a game:

1. Turn the input off (`ChatPopup.qml:187-200`), with a text such as "With a guest, only these phrases can be sent."
2. **Keep the phrases.** Today the group goes once one of its phrases is sent (`_chatGroupsUsed`, `chessconnector.cpp:1741-1746` and `:2613`). With the input off, nothing could be said any more. Best: offer all nine all the time.
3. Show the server's refusal as today. The same phrase twice in a row gets `You have just sent that.`

**Done when:** a guest can send "Hello" and then "Good luck", and cannot type.

### U5. The name

**Change** what the player reads, from `rookrelay` to `Viger Chess`:

- `RookrelayServer::name()` and `seekRateLimitMessage()` (`RookrelayServer.h`), `name` in `RookrelayConnector/rookrelay.json`;
- the four messages in `RookrelayAuth.cpp` (`:31`, `:57`, `:72`, `:73`), such as "No rookrelay server at …";
- the tests that compare the name, for example `tst_rookrelay.qml:108`.

**Keep** the id `rookrelay` (`RookrelayServer::id()`, the plugin's metadata): saved accounts and kept games are stored under it. Folder, class and file names can stay too.

**The address** stays the player's to type. `vigerchess.com` is ours, but **does not serve the site yet**, so do not make it the default. When it does, it will be `https://`, which `normalAddress` already takes.

### U6. Profile links

Every account has a public page at `<address>/@/<name>`. Override `profileUrl` in `RookrelayServer`, as `LichessServer.h:19` does:

```cpp
QString profileUrl(const QString& username) const override { return webUrl() + QStringLiteral("/@/") + username; }
```

- **Guests have no page.** `OnlineAccount.qml:28` would show "Open profile" to every signed-in player, so leave it out when the account's kind is `guest`. A link to an opponent's page would be new: offer it only when the player object has `"profile":true`.
- Escape the name for the address: it may have letters outside ASCII.
- There is still no analysis page, so `gamePage(true, false)` stays.

### U7. Draw and takeback limits (optional)

- **Draw:** a side may offer once both have moved, and again 20 half-moves after its last offer. Chess++ waits for one more (`chessconnector.cpp:1375-1381`), which is fine. But `_drawOfferPly` is forgotten on a rejoin, and then the server refuses: `You have already offered a draw. You can offer again in 7 moves.` To know it, read **`wdrawFrom`** / **`bdrawFrom`** in a `gameState`: how many half-moves must have been played before that side may offer again. The field is there only while it may not.
- **Takeback:** one request for each move of one's own. A second one is refused: `You have already asked to take back a move. You can ask again after your next move.` **`wtakebackUsed`** / **`btakebackUsed`** (`true`) say so before.

Both fields are ours. Without them Chess++ shows the refusal, which is correct, only less smooth.

### U8. Challenge a name in another alphabet (optional)

A name on our server may be in another alphabet than the Latin one, such as Cyrillic or Greek: `Ольга`. `OnlineClient::isUsername` (`OnlineCore/OnlineClient.cpp:1743-1748`) takes only `[a-zA-Z0-9_-]`, so Chess++ says "That isn't a rookrelay username" and sends nothing. This was so before, but now anybody can make an account.

**Do:** for our server, also take letters and marks of other alphabets (`\p{L}`, `\p{M}`), and escape the name where it goes into the path (`:1770`, `QUrl::toPercentEncoding`). Keep refusing `open`, `ai`, spaces, `/`, `?` and `.`. The server answers an unknown name with its own message. `isUsername` is `static` and also used by `OnlinePage.qml:32`, so it needs to know the server.

Until then, such a player can be reached by a link, or can send the challenge themselves.

## 4. What else has changed on the server

Nothing here needs a change in Chess++.

| Topic | Now |
|---|---|
| Accounts | anybody can make one on the website (`<address>/login`), with a sign-in link sent by mail. The old document said that only the owner can. The personal token for Chess++ is made at `<address>/me` |
| First move | 3 minutes in a friend game; in quick pairing 20 s (bullet), 25 s (blitz), 30 s (rapid), 35 s (classical). It is sent as `expiration`, which Chess++ reads since LI-26. An aborted game names the side that did not move in `missedFirstMove` |
| Rematch | a challenge to the last opponent, with the same clock and within 10 minutes, is marked `rematchOf`, in both directions between Chess++ and the website. An offer from the website lives 30 seconds. Two offers that cross start one game. Chess++ shows all this today, although its trait `rematchOffers` is false |
| Rated turned casual | after 10 rated games between the same two players in 24 hours (a setting), the next is casual: `gameFull` has `"rated":false` and `"casualReason":"pairLimit"`. Read `rated` from `gameFull`, not from what was asked for |
| Bots | they have `"title":"BOT"`, as on Lichess, and our `botLevel` (1 to 5) and `botEngine`. In quick pairing a bot meets only bots. A person can challenge one by name, casual only: a rated one is refused with 400 `Rated games between people and bots are off.` while the owner's switch is off |
| Blocks | a challenge or rematch to a player who has blocked you: 400 `This player does not take challenges from you.` |
| Limits | new: 200 game actions a minute for each player (moves, offers, resigning), then 429 `Too many game actions. Try again later.` As before: 30 challenges and 120 searches an hour, and 10 game streams |
| Clocks | a player on the website gets back a little of the time lost to a slow connection. Chess++ does not, because the server cannot measure it over HTTP. The clocks in each `gameState` are the truth, as always |
| Message texts | many were reworded. Show them, and do not compare them |

**Still not there:** sign-in through the browser (use a token or play as a guest), Chess960, days per move, games from a position, an analysis page.

## 5. Check the chat with `curl`

Two guests, no account and no browser. Use Git Bash. Chat must be on: on a new server it is off, and the owner turns it on in the admin console (`<address>/admin`).

```bash
S=http://127.0.0.1:3000                 # or the server's address
curl -s -X POST $S/x/guest              # run twice, and keep both tokens
W=<token from the first answer>
B=<token from the second answer>

curl -s -X POST -H "Authorization: Bearer $W" -d "color=white&variant=standard" $S/api/challenge/open
G=<"id" from the answer, the first one>
curl -s -X POST -H "Authorization: Bearer $B" $S/api/challenge/$G/accept

# In a second terminal, with S, B and G set: B's stream
curl -s -N -H "Authorization: Bearer $B" $S/api/board/game/stream/$G

say() { curl -s -X POST -H "Authorization: Bearer $1" -d room=player --data-urlencode "text=$2" $S/api/board/game/$G/chat; echo; }
say $W "Good luck"                      # {"ok":true}, and a chatLine on the stream
say $B "Have fun!"                      # {"ok":true}
say $B "hi there"                       # 400: only the ready phrases
curl -s -H "Authorization: Bearer $W" $S/api/board/game/$G/chat
```

If the first `say` answers `Chat is off.`, the switch is off.

For the rest (free text, a doubled line, emoji) you need two accounts with a token each.

## 6. Example lines

A chat between two guests. The names are the same, only `color` differs:

```json
{"type":"chatLine","room":"player","username":"Player","text":"Good luck","color":"white"}
{"type":"chatLine","room":"player","username":"Player","text":"Have fun!","color":"black"}
```

`GET /api/board/game/{id}/chat` for the same game:

```json
[{"user":"Player","text":"Good luck","color":"white"},{"user":"Player","text":"Have fun!","color":"black"}]
```

Between two accounts. `good`, two spaces, `game` and an emoji were sent:

```json
{"type":"chatLine","room":"player","username":"AnnPlays","text":"good game 😀","color":"white"}
```

The players in `gameFull`: a guest, an account and a bot (`profile` is what U4 and U6 read):

```json
{"id":"v9kaf8f3","name":"Player","title":null,"rating":1500,"provisional":true}
{"id":"u5jfrzkl","name":"AnnPlays","title":null,"rating":1500,"provisional":true,"profile":true}
{"id":"7vj58wgh","name":"Ada-bot","title":"BOT","botLevel":3,"botEngine":"stockfish","rating":1500,"provisional":true,"profile":true}
```

## 7. Check it in the app

1. **Two guests**, Chess++ and a private browser window: each sends a phrase. In Chess++ the other's line is the opponent's, with badge and sound. The input is off, and the phrases stay.
2. **Two accounts:** a typed line shows once on both sides. So does one with two spaces in a row. An emoji from the website shows.
3. **Leave and rejoin** the running game: the lines are there, on the right sides.
4. **After the end:** a line from the website arrives with the next poll (5 seconds, 20 after a quiet while).
5. **A refusal:** send the same line twice: "Chat failed: You have just sent that." and no second row.
6. **lichess.org:** `tst_chat`, `tst_chatWindow`, `ChatModelTest` and `LichessChatTest` still pass. `ChatModelTest` gets new cases for `color` and for equal names.
