# LI-30 Chat on Viger Chess (ex. rookrelay): the plan

The server's side: [`docs/rookrelay/chesspp-update-211226.md`](rookrelay/chesspp-update-211226.md) (the "update doc",
#305), its changes U1–U8. This plan was checked against `develop` at `2fc80e7` (2026-12-21): every file and line the
update doc names is where it says, and its description of today's code is right.

**The owner (2026-12-21):** yes, Viger Chess has chat, and it is part of its release 1.0.

## Do we need to change our code?

Yes, for chat. Only switching the trait on (U1) is not enough. The server's chat has Lichess's paths and JSON, so
LI-08's window, polling and refusals work as they are, but three things differ:

| | Today in Chess++ | On Viger Chess | What goes wrong |
|---|---|---|---|
| Whose line (U2) | `ChatModel::kindOf` compares the line's name with the player's | every guest is called `Player`; each line has `color` | two guests: the opponent's lines are shown as "mine": no badge, no sound, no message |
| The text (U3) | `chatText` drops control characters and emoji, trims, cuts to 140 | it also drops zero-width and direction marks, normalises to NFC and makes runs of white space one | "good␣␣game" comes back as "good game", isn't matched with our row and shows twice |
| A guest in the game (U4) | anyone can type; a phrase group goes once one of its phrases is said | with a guest, only the nine phrases go | every typed line is refused, and after one phrase per group nothing can be said |

The rest of the update doc (U5–U8) is not chat: separate tickets (below).

**Found while checking, not in the update doc:** Viger Chess can turn a rated game casual ("after 10 rated games
between the same two players in 24 hours", `casualReason: "pairLimit"`). `OnlineClient::seekMatches`
(`OnlineCore/OnlineClient.cpp:1121`) takes a game for our seek's only when its `rated` is the seek's. A rated quick
pairing turned casual would then not be taken as ours. Filed as LI-35.

## The changes (LI-30)

### U2. Whose line: by its side, then by its name

- `OnlineChatLine` (`OnlineCore/OnlineClient.h`) gets the side that wrote it: `color()`, `"white"`, `"black"` or `""`
  (Lichess sends none). Read from `color` in the stream's `chatLine` (`OnlineClient.cpp:1399`) and in
  `OnlineChatLine::fromJson` (`:1628`); part of `operator==` (`ChatModel::replace` compares lines).
- `ChatModel::setPeople` gets the player's side too (`""` when not known). `ChessConnector` passes it where it calls
  `setPeople` (`chessconnector.cpp:1107`, where the game's side is known).
- `ChatModel::kindOf(line)` and `titleOf(line)` take the line: a line with a side is "mine" when it is the
  player's side, else the opponent's (with the opponent's title); a line without a side is judged by its name, as
  today. So lichess.org works exactly as before.
- `ChessConnector::onOnlineChatLine` / `onOnlineChatLoaded` (`:2695`, `:2715`) call them with the line, so the
  sound and the window's message go by the side as well.

### U3. The text as the server keeps it

In `OnlineClient::chatText`, after dropping characters and before cutting to 140: also drop U+200B, U+200E, U+200F,
U+202A–U+202E, U+2060–U+2064, U+2066–U+2069 and U+FEFF; normalise to NFC; `simplified()` (runs of white space one
space, trimmed). For every server (Q1): on lichess.org a line with two spaces in a row then goes with one, and its
echo still matches our row, because we send the cleaned text. This is the update doc's one exception to "lichess.org
as today".

### U1. Chat on

`RookrelayServer::traits()`: `.setChat(true)`; `chatSystemUser()` stays `""` (the server writes no lines of its
own). `CoreVersion` stays 5: only a trait's value changes.

### U4. A game with a guest: the phrases only

- `OnlinePlayer` (`OnlineClient.h`) reads `profile` from `gameFull`'s players: `hasProfile()` (`toJson` writes it,
  so a kept game keeps it; LI-32 uses it too).
- `OnlineClient`: the started game is **phrases only** when its server's traits have `guestSignIn` and either
  player has no `profile` (Q3). Lichess has no `guestSignIn` and sends no `profile`: never phrases only there.
- `ChessConnector`: `ChatPhrasesOnly` (QML). In such a game `ChatPhrases` is all nine, all the time, and none
  goes once said (Q4); other games keep lichess.org's groups. `sendChat` there sends only one of the nine.
- `ChatPopup.qml`: the input is off in such a game, its placeholder "With a guest, only these phrases can be sent".
- A refusal shows as today ("Chat failed: You have just sent that." for the same phrase twice).

## Steps (one PR each)

1. **U2 + U3**, no visible change: the side of a line, the cleaning. Lichess's behaviour stays (its tests).
2. **U1 + U4**: chat on Viger Chess, phrases only with a guest. Never U1 without step 1 (two guests would see the
   opponent's lines as their own).
3. **Hand tests** on the owner's server (`docs/LI-30-ManualTests.md`, from the update doc's section 7), then LI-08's
   window checks on Viger Chess; close.

## Tests

- `ChessQtTests`: `OnlineChatLine` with and without `color` (stream and GET); `chatText`'s new cases (a zero-width
  space, a direction mark, two spaces, NFD letters); `ChatModelTest`: two lines both "Player", told apart by side;
  a line without a side by its name (Lichess's cases unchanged); `RookrelayTest.cpp:101`: chat true;
  `OnlinePlayer::fromJson` with `profile`.
- `FakeLichess` in rookrelay mode (`FakeRookrelay`): `color` in its chat lines and answers, `profile` in `gameFull`.
- UI: `tst_rookrelay` (`:109` says there is no chat): a guest's game, the chat button, the input off, all nine
  phrases after one is sent, the opponent "Player"'s line as the opponent's (badge). `tst_chat` and
  `tst_chatWindow` pass as they are (lichess.org).

## Docs touched

`OnlineCore/CLAUDE.md` (chat: `color`, the cleaning, phrases only), `RookrelayConnector/CLAUDE.md` and
`RookrelayServer.h` ("no chat"), `.claude/rules/chessgui-cpp.md` (chat), `ChessGui/ChessGui/qml/CLAUDE.md` if the
popup's rules are listed there.

## Not in LI-30 (tickets of their own)

| Ticket | Update doc | What | Size |
|---|---|---|---|
| LI-31 | U5 | The name **Viger Chess** ("V Chess" where short): `name()`, `rookrelay.json`, `seekRateLimitMessage`, `RookrelayAuth`'s four messages, tests and screenshots. The id `rookrelay` stays | small |
| LI-32 | U6 | Profile links `<address>/@/<name>` (escaped): the account's, not for a guest; the opponent's when `profile` | very small |
| LI-33 | U7 | Draw and takeback limits from `wdrawFrom` / `bdrawFrom`, `wtakebackUsed` / `btakebackUsed` (optional) | small |
| LI-34 | U8 | Challenge a name in another alphabet: `isUsername` per server (a server's method or trait: `CoreVersion` 6) | small |
| LI-35 | (found) | A rated quick pairing turned casual (`pairLimit`) isn't taken as our seek's game | small |

Emoji on Viger Chess (the update doc's "optional" in U3) would need a trait of its own (`CoreVersion` 6): not now
(Q2).

## To decide (the owner)

- **Q1. The cleaning (U3):** for every server, lichess.org too (recommended: one rule, the echo matches on both) /
  for Viger Chess only (a trait: `CoreVersion` 6).
- **Q2. Emoji on Viger Chess:** not now (recommended; lines from the website with emoji are shown anyway) / send
  them there (a trait, `CoreVersion` 6).
- **Q3. Knowing a guest (U4):** `guestSignIn` and a player without `profile` (recommended: no new trait, no
  `CoreVersion` change) / a trait of its own (`CoreVersion` 6).
- **Q4. The phrases with a guest (U4):** all nine, always (recommended: the server takes any of them at any time) /
  lichess.org's two groups, but none goes once said.
