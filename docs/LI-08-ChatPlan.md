# LI-08 — Chat in online games: plan

The ticket: [LI-08](../.tasks/open/LI-08-chat-in-lichess-games.md). While a Lichess game is going on, the player can
chat with the opponent as lichess.org allows, but not in a panel: a round **chat button** in the game page's
bottom right corner, with a count of unread lines, opens a small chat window above it. Line numbers are from
`develop` at 3e1d29e. **Nothing is built yet.** The owner decided the four open points on 2026-12-21 (see "Decided").

## Familiar to Lichess users

The chat follows lichess.org's round page where that costs nothing, so a Lichess player knows it at once. To compare
with the web page when the scenes are taken (step 2):

- The window's header says **"Chat room"**, with the on/off switch at its right. The input's placeholder is
  **"Please be nice in the chat!"**. Enter sends. Up to 140 characters.
- A line is **`name: text`**, newest at the bottom, the list stuck to the end. An opponent's **title** ("GM", "BOT") goes
  before the name, as on the player card. Our own lines carry **our name** too (not "You"), only slightly marked.
  The server's own lines (`lichess`: a draw offered, a takeback…) are **grey italics**.
- **The preset phrases are two groups**, as on lichess.org:
  - while the game goes on: *Hello · Good luck · Have fun! · You too!*
  - once it is over: *Good game · Well played · Thank you · I've got to go · Bye!*
  - a group goes once one of its phrases has been sent (as lichess.org does, as far as I remember: to check against
    the web page). Typing is always possible.
- **The `C` key** focuses the chat (lichess.org's key). Plain letters are already shortcuts here (`F`), and a text
  field takes its own keys first.
- **No chat against the AI** ("Stockfish level N", `OnlinePlayer::isAi()`): lichess.org has none.
- **It stays after the game ends**, as on lichess.org, so "Good game" can be said (D below).

## What is there today

- **No chat code at all.** The game stream's `handleGameStreamLine` (`OnlineCore/OnlineClient.cpp:1295`) is an
  `if / else if` chain on the line's `type` (`gameFull`, `opponentGone`, `opponentLeft`, `gameState`); a `chatLine`
  falls through and is ignored. `docs/ChessUserMultiplayerSpec.md` (the old spec) lists `sendChat` and `chatLine`,
  never built.
- **LI-18 made the Board API the app's own** (`OnlineClient` in `OnlineCore`, which knows no server; Lichess and
  rookrelay are plugins). Chat is a Board API call, so it goes into `OnlineClient`. What a server does its own
  way goes into `OnlineServer` / `OnlineTraits`. rookrelay's connection doc (`docs/rookrelay/chesspp-connection.md`)
  says nothing about chat, so today it has none.
- **How a game's event reaches the page** (the model to follow, `opponentLeft`): `OnlineClient` signal →
  `ChessConnector`'s `connect(client, …)` in `setOnlineHub` (`chessconnector.cpp:1715`; heard only from
  `_onlineClient`, only for an online game) → a `ChessConnector` signal → a `Connections` in `ChessGame.qml`
  (`onOpponentLeft`, `ChessGame.qml:727`) → `MessageCenter`.
- **The game's end** (`ChessConnector::onOnlineGameEnded`, `chessconnector.cpp:1197`) calls
  `_onlineClient->stopStream()`, which closes the stream and **clears `OnlineClient::_currentGameId`**
  (`stopAll`, `OnlineClient.cpp:1947`). `ChessConnector::_onlineGameId` stays until the game is left (`endGame`,
  `:2584`). So a chat request after the end must carry the game's id itself, as `resign(gameId)` does.
- **The game page** (`GamePage.qml`): `area` (the board, the two cards, and in a wide window the moves panel; `:462`);
  in a narrow window the moves are in a bottom sheet whose handle sits under `area` (`bottomMargin:
  Theme.sheetHandleHeight + Theme.s2`). The result card is over the board. `MovesPanel` has its own buttons at its
  bottom (Rematch, New game…) once the card is closed. A page's `dialogOpen` makes the window's shortcuts, Esc
  among them, wait (`ChessGame.qml:30`).
- **Messages and sounds:** `MessageCenter.addRecent()` puts a line in "Recent messages" (`MessagesFlyout`, Ctrl+M);
  `GameSounds` plays every sound (`sounds/*.wav`, made by `scripts/make_sounds.py`).

## The Board API (to confirm, step 1)

What I expect, from the Lichess docs and the ticket; **step 1 checks each line against a real game** (see "Steps")
before any code relies on it:

| | Expected |
|---|---|
| In the game stream | `{"type":"chatLine","room":"player"\|"spectator","username":"…","text":"…"}` |
| Send | `POST /api/board/game/{id}/chat`, form body `room=player&text=…`; `{"ok":true}`; text up to 140 characters; rate-limited (429) |
| History | `GET /api/board/game/{id}/chat` → a JSON array of `{ "text", "user" }` (no room: the player chat) |
| Lichess's own lines | (draw offered, takeback…) `username: "lichess"` |
| Scope | `board:play`, which the app already asks for |
| A kid-mode account (LI-29, from lila's source) | The stream leaves its chat out, but `GET` and `POST` work as for anyone: the app keeps away from them |
| The opponent in kid mode, a line Lichess drops (LI-29) | Our `POST` answers ok; nothing says that it isn't seen |

Unknown, to look for in the recorded game: does the stream **echo our own lines**; does a `gameFull` after a
reconnect **replay** the chat; how a **closed chat** or a kid-mode account answers a POST; whether `gameFull` says
the chat is off; and, for D, **whether POST and GET still work after the game has ended**. The design below holds
whatever the first four answers are; if the last is "no", D falls back to closing the chat with the game.

## 1. `OnlineCore`: the client (step 1)

- **`OnlineChatLine`** (a small value class in `OnlineClient.h`, like `OnlinePlayer`): `user()`, `text()`.
- `handleGameStreamLine`: a `chatLine` of `room == "player"` → `chatReceived(OnlineChatLine)`. Spectator lines are
  dropped (the app has no spectator mode). A line of an unknown shape is ignored, as every unknown `type` is.
- **`sendChat(gameId, text)`** → `POST /api/board/game/<gameId>/chat` (`room=player`). Text cut to 140 characters,
  empty text refused. Failure: `chatFailed(gameId, "Chat failed: <reason>")`, worded as `gameActionFailed`
  ("Chat failed: Lichess didn't answer"; a 429: "Chat failed: you are sending too fast").
- **`fetchChat(gameId)`** → `GET …/chat`; `chatLoaded(gameId, QList<OnlineChatLine>)`. Asked once after the started
  game's `gameFull` (a rejoin, BL-18), after a stream **resync** (LI-06), and by the poll after the game's end
  (section 2). A failed GET is silent: a chat that can't be read is not an error to show.
- **Both take the game's id and are not stopped by `stopStream()`**: they must work after the game has ended
  (`_currentGameId` is clear then). Their replies end with the request's 30 s timeout like every request; a reply
  for a game that isn't on the board any more is ignored by `ChessConnector`.
- `OnlineServer` gets `chatSystemUser()` (default `""`; Lichess: `"lichess"`). `OnlineTraits` gets **`chat`**
  (a new trait allows none, as the others: Lichess true, rookrelay false until its server has it). QML and
  `ChessConnector` decide by the trait, never by the server's id.
- **`OnlineHub::CoreVersion` 4 → 5** (a changed `OnlineTraits` and `OnlineServer`): every plugin is rebuilt (the
  gotcha in `PROGRESS.md`: "build the solution again"). `scripts\Check-OnlineIsolation.ps1` stays green: the
  only Lichess-specific piece, the name `"lichess"`, is in `LichessServer`.

## 2. `ChessConnector` and `ChatModel` (step 1)

One state for one online game, in C++; QML only shows it and asks for one call per action (root rule 1).

- **`ChatModel`** (new class, `chatmodel.h/cpp`, a `QAbstractListModel`): rows `{ who, title, text, kind }`, `kind` one
  of `mine`, `opponent`, `server`. At most 200 rows (the oldest go). Methods: `addOpponent`, `addMine`, `addServer`,
  `replace(lines)` (history or a poll; returns the new lines that aren't ours, so only they count as unread),
  `clear()`; `unread()`.
- **Own lines.** A line we send is added **when its POST succeeds** (`{"ok":true}`), as `mine`. If the stream
  echoes it, the echo is **dropped**: a line from our own username with the text of an unmatched own line is its
  echo (the model keeps a short list of the unmatched ones). This holds whether Lichess echoes or not. After a
  `chatLoaded` the model is `replace`d by the server's copy, so a line that never arrived is not shown as sent.
- **`ChessConnector`** (the properties capitalised as its others):
  - `Chat` — the `ChatModel`.
  - `ChatAvailable` — an online game on the board (not a replay) whose `GameServer` has the `chat` trait, whose
    opponent is **not the AI**, and which we have not turned chat off for. **True after the game's end too**, while
    the game is on the board.
  - `ChatUnread`, `ChatOpen` (read/write: QML sets it while the window is open; unread stays 0 while it is).
  - `ChatPhraseGroup`: `"start"` while the game goes on, `"end"` once it is over, `""` after one phrase of the
    group was sent. Sending a phrase and typing are the same call.
  - `Q_INVOKABLE void sendChat(text)`, `Q_INVOKABLE void setChatMuted(bool)` / `ChatMuted`: **the switch "Chat
    off"**: **this game only**, not saved (`ChatModel` and the mute are cleared with the game). Muted: new lines are
    dropped, nothing is counted or played, the button shows a crossed bubble; the window can still be opened to
    turn it back on. Sending is allowed only unmuted.
  - `chatLineReceived(who, title, text, server)` for the window's sound and Recent messages: only lines that come
    while the window is closed.
- **A light poll after the end.** The stream is closed once the game is over, so a "good game" back would never
  arrive. While the game is over, `ChatAvailable` is true and the game page is up, a `QTimer` calls
  `fetchChat(_onlineGameId)` every **5 s**, every **20 s** after two quiet minutes; it stops with `endGame()`,
  `switchUser`, another profile, a new game or the page's leaving. A poll's lines go through `replace()`.
- Cleared when the game changes (`startOnlineGame`, `endGame`, `switchUser`, another profile), not kept after
  the game is left (Lichess games have no record: LI-14's keeps only the moves and players).
- A reconnect (`Reconnecting`) disables sending, as the move input is, and the window says "Reconnecting…".

## 3. The game page (step 2)

- **`ChatButton.qml`** (new): a round 48 px button (`IconButton` style, a new `chat.svg` bubble icon in the
  icon set, made by `scripts/make_icons.py`), objectName `chatButton`; the badge (`ChatUnread`, "9+" over 9); a
  short pulse when a line comes in (a `ScaleAnimator`, a still highlight with Reduce animations). It exists only
  while `ChessConnector.ChatAvailable`. Accessible name "Chat, 3 unread". Crossed when muted.
- **`ChatPopup.qml`** (new): a non-modal `Popup` anchored to the button (`closePolicy` Esc and press outside),
  objectName `chatPopup`:
  - header "Chat room" with the "Chat off" switch; the lines in a `ListView` as in "Familiar to Lichess users";
  - an input (`maximumLength: 140`, "Please be nice in the chat!", a counter near the limit), Enter sends and keeps
    the focus;
  - the phrase chips of `ChatPhraseGroup` under the input (`chat.js` holds the two groups): a click sends one at once;
  - a line under the input for "Reconnecting…" and a send's failure ("Chat failed: …"), not the window's InfoBar;
  - opening it sets `ChatOpen`, focuses the input, marks all read; closing clears `ChatOpen`.
- **Esc**: `GamePage` gets `dialogOpen` true while the popup is open, so the window's Esc closes the chat and does
  not start leaving the game. **The popup stays open through the game's end and the result card** (the end phrases
  appear in it) and closes when the page is left.
- **A click outside** closes it. Whether that click also reaches the board (so "the board stays playable") is
  Qt's behaviour for a non-modal popup; step 2 checks it with a UI test and, if the click is swallowed, closes the
  popup first and lets the next click move.
- **Shortcut `C`** (`ChessGame.qml`, enabled on the game page while `ChatAvailable`, no dialog open): opens the
  chat with the focus in the input.
- **A new line**, window closed: the badge, the pulse, **`GameSounds.play("chat")`** (a new soft, short
  `sounds/chat.wav` from `make_sounds.py`, so it isn't taken for `challenge.wav` or `lowtime.wav`) and one line in
  Recent messages (`MessageCenter.addRecent`, "Friend: Good luck", no short message over the command bar: the badge
  is the signal). Window open: nothing but the line.
- **Where the button sits.** The button must never cover a board square, a player card's clock, or a `MovesPanel`
  control. **`area` reserves a strip for it while chat is available:**
  - narrow window: the strip is above the sheet's handle, at the right (`bottomMargin` + 56 px), under the bottom
    card, so the board is up to 56 px smaller in a chat game only;
  - wide window: the strip is at the right of the moves panel when the window has that room already (the board is
    centred with the panel: the slack is `(area.width − boardSize − panelW) / 2`), else `area`'s `rightMargin`
    grows by 56 px;
  - a game without chat (robot, two players, replay, the AI, rookrelay) has no strip and no button: its layout
    and its screenshot baselines stay as they are.
- The popup opens **above the button**, at most 320 × 360, shrinking to the window in the smallest size (640 × 560).

## 4. Tests

- **ChessQtTests** (against `FakeLichess`, which learns the chat path, records the POST's body, and can push a
  `chatLine` into the game stream: `FakeLichess.chat(user, text, room)`):
  - `LichessStreamTest`: a `chatLine` of `player` gives `chatReceived`; `spectator` doesn't; a line without
    `text` doesn't; `lichess`'s line is the server's.
  - `LichessClientTest`: `sendChat` posts `room=player&text=…`, cuts to 140 characters, refuses empty text; a 429 and
    a closed connection give `chatFailed`; `fetchChat` after the `gameFull` of a rejoin gives `chatLoaded`, and
    again after a resync; **`sendChat` and `fetchChat` work after `stopStream()`**.
  - `ChatModelTest`: counts unread (not `mine`), the 200-row limit, the own line's echo is dropped, `replace`
    returns only new foreign lines.
  - `ChessConnector` (in a `ChessConnector…Test`): `ChatAvailable` only for an online game on a server with the
    trait, **not against the AI**, not for a replay, true after the game's end; the phrase group (start, end,
    none); the poll runs only while the game is over and stops with the game; cleared with the game; muted drops
    lines.
  - `RookrelayTest`: its `traits().chat()` is false.
- **ChessGuiTests** (`tst_lichess`, or a `tst_chat` file if that one is long; `FakeLichess` in
  `ChessGuiTests/fakelichessserver.*` gets the same chat support): the badge counts and clears when the window opens;
  a phrase chip sends the POST and its group goes; Enter sends the typed text; Esc closes the chat and the game
  stays; `C` focuses the input; after the game's end the end phrases show, sending works and the poll brings a
  line; no button in a robot game, against the AI, or with a rookrelay game.
- **Screenshot scenes** `chat-badge` (button with 3 unread), `chat-open` (the window with lines of both players,
  Lichess's own, and the chips), `chat-open-ended` (the end phrases, over the result card): light and dark, the
  default size and narrow (640×560), through `ScreenshotScene` and a `main.cpp` feed like `playOpponentLeftScene`.
  The game scenes of an online game without chat do not change.
- **Hand tests** (`docs/LI-08-ManualTests.md`, written in step 1) on lichess.org with two accounts.

## 5. Docs touched

`OnlineCore/CLAUDE.md` (an OnlineClient-by-area bullet, the trait, `CoreVersion` 5),
`LiChessConnector/CLAUDE.md` (`chatSystemUser`, the trait), `RookrelayConnector/CLAUDE.md` (no chat),
`.claude/rules/chessgui-cpp.md` (`ChatModel`, `ChessConnector`'s chat), `ChessGui/ChessGui/qml/CLAUDE.md`
(GamePage, `ChatButton`, `ChatPopup`), the `run-chess-app` skill's `scenes.md`. New ChessGui `.cpp` files
(`chatmodel.cpp`) go into `ChessGui.vcxproj`, `ChessGui.pro`, `ChessGuiTests.vcxproj` and
`ChessQtTests.vcxproj`; the QML files, `chat.svg` and `chat.wav` into `qml.qrc`, `ChessGui.vcxproj` and
`ChessGui.pro`.

## Steps (one PR each)

1. **The Board API, the client and the connector (C++ only), with its tests and the hand-test list.**
   Beforehand, **the owner records one real game** (needs two accounts, or a friend): a Rapid or Classical game
   between them, each side typing a few lines, the draw offered, a takeback asked, on lichess.org's page, while
   `curl -N -H "Authorization: Bearer <token>" https://lichess.org/api/board/game/stream/<id>` runs on the
   other side, then `GET /api/board/game/<id>/chat` and one `POST …/chat`, **and the same two after the game has
   ended**. The `chatLine` lines and the answers (no token!) go into `docs/lichess/` as the fake server's real lines,
   as rookrelay's doc did. They settle the unknowns above before code depends on them.
2. **The window**: `ChatButton`, `ChatPopup`, the strip in `GamePage`, the sound, Recent messages, the `C` key,
   the UI tests and the scenes with their baselines.
3. **A fix PR** only if the hand tests find something (the echo, a closed chat, the popup's click).

## Not in this ticket

- Spectator chat, reporting or muting a person, Lichess's chat while watching a game.
- Chat on a kept (replayed) game, or reading an old game's chat.
- A taskbar flash for a line while the window isn't active (LI-28's nudge does flash). Cheap to add later.
- Chat on rookrelay: its server has none; the `chat` trait is how it joins later.

## Decided (the owner, 2026-12-21)

- **A. The button's place:** a **strip `area` reserves** while chat is available (the board is up to 56 px smaller
  in a chat game; nothing is covered).
- **B. The sound:** a **new short, soft `chat.wav`**.
- **C. "Chat off":** **this game only**, not saved.
- **D. After the game's end:** the chat **stays usable**, as on lichess.org: the end phrases show, sending works, and
  the opponent's lines come by a light poll. If step 1's recording shows that lichess.org refuses chat after the end,
  D falls back to closing the chat with the game (the ticket's first wording).
- **Familiar to Lichess users:** wording, phrase groups, the `C` key, no chat against the AI (the first section).

## Built in step 1 (2026-12-21): where it differs from the text above

- **The phrases are in C++** (`ChessConnector.ChatPhrases`, the group still to offer), not in a `chat.js`: one place, tested.
- **`ChatAvailable` doesn't depend on "Chat off"** (`ChatMuted` is its own property), so the window can still be opened to
  turn chat back on.
- **The echo and the POST's answer come in either order**: `ChatModel` has `notePending` (at send), `addMine` (POST went),
  `addReceived` (the stream), and `dropPending` (refused); `chatFailed` carries the text that didn't go.
- **The poll** runs every 5 s, every 20 s after 24 polls with nothing new (`setChatPollTiming` for the tests).
- The old fakes of `LichessClientTest` took the new `GET …/chat` for a second stream: `FakeLichess` answers the chat paths itself.

## Built in step 2 (2026-12-21): the window

- `ChatButton.qml` and `ChatPopup.qml`, in `GamePage`: **a panel in the page** (like `MessagesFlyout`), above the button, with no scrim; a click on the board with it open plays the move. The page's `dialogOpen` is true while it is open, so Esc closes the chat and the game stays; its own Esc shortcut closes it.
- **The strip** (56 px) is at the right in a wide window, and in a narrow one when the board is height-limited anyway; else above the moves sheet's handle (the button follows the sheet). A game without chat has no strip: its layout is unchanged.
- Opponent's words while the chat is closed: the window's `chatLineReceived` → `chat.wav` and a Recent messages line (`FM Friend: Hello`), no short message. `C` opens the chat, the cursor in the input.
- Scenes `chat-badge`, `chat-open`, `chat-open-ended`; UI tests `tst_chatWindow`.
