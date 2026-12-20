# LI-08 — Chat in online games: plan

The ticket: [LI-08](../.tasks/open/LI-08-chat-in-lichess-games.md). While a Lichess game is going on, the player can
chat with the opponent as lichess.org allows, but not in a panel: a round **chat button** in the game page's
bottom right corner, with a count of unread lines, opens a small chat window above it. Line numbers are from
`develop` at 3e1d29e. **Nothing is built yet; the points marked "Decide" wait for the owner.**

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
  `_onlineClient`, only for an online game that isn't over) → a `ChessConnector` signal → a `Connections` in
  `ChessGame.qml` (`onOpponentLeft`, `ChessGame.qml:727`) → `MessageCenter`.
- **The game page** (`GamePage.qml`): `area` (the board, the two cards, and in a wide window the moves panel);
  in a narrow window the moves are in a bottom sheet whose handle sits under `area` (`bottomMargin:
  Theme.sheetHandleHeight + Theme.s2`). The result card is over the board. `MovesPanel` has its own buttons at its
  bottom (Rematch, New game…) once the card is closed.
- **Messages:** `MessageCenter.addRecent()` puts a line in "Recent messages" (`MessagesFlyout`, Ctrl+M);
  `GameSounds` plays every sound (`sounds/*.wav`: `challenge`, `check`, `lowtime`, …).

## The Board API (to confirm, step 1)

What I expect, from the Lichess docs and the ticket; **step 1 checks each line against a real game** (see "Step 1")
before any code relies on it:

| | Expected |
|---|---|
| In the game stream | `{"type":"chatLine","room":"player"\|"spectator","username":"…","text":"…"}` |
| Send | `POST /api/board/game/{id}/chat`, form body `room=player&text=…`; `{"ok":true}`; text up to 140 characters; rate-limited (429) |
| History | `GET /api/board/game/{id}/chat` → a JSON array of `{ "text", "user" }` (no room: the player chat) |
| Lichess's own lines | (draw offered, takeback…) `username: "lichess"` |
| Scope | `board:play`, which the app already asks for |

Unknown, to look for in the recorded game: does the stream **echo our own lines**; does a `gameFull` after a
reconnect **replay** the chat; how a **closed chat** or a kid-mode account answers a POST; whether `gameFull` says
the chat is off. The design below holds whatever the answers are.

## 1. `OnlineCore`: the client (step 1)

- **`OnlineChatLine`** (a small value class in `OnlineClient.h`, like `OnlinePlayer`): `user()`, `text()`.
- `handleGameStreamLine`: a `chatLine` of `room == "player"` → `chatReceived(OnlineChatLine)`. Spectator lines are
  dropped (the app has no spectator mode). A line of an unknown shape is ignored, as every unknown `type` is.
- **`sendChat(text)`** → `POST /api/board/game/<current id>/chat` (`room=player`). Text cut to 140 characters,
  empty text refused. Failure: `chatFailed(gameId, "Chat failed: <reason>")`, worded as `gameActionFailed`
  ("Chat failed: Lichess didn't answer"; a 429: "Chat failed: you are sending too fast").
- **`fetchChat()`** → `GET …/chat` once, after the started game's `gameFull` (a rejoin, BL-18), and again after a
  stream **resync** (LI-06); `chatLoaded(QList<OnlineChatLine>)`. A failed GET is silent: a chat that can't be read is
  not an error to show.
- `stopStream()` drops a pending chat request with the game: the chat is only for a game going on (Decide D).
- `OnlineServer` gets `chatSystemUser()` (default `""`; Lichess: `"lichess"`): the name whose lines are the
  server's own. `OnlineTraits` gets **`chat`** (a new trait allows none, as the others: Lichess true, rookrelay
  false until its server has it). QML and `ChessConnector` decide by the trait, never by the server's id.
- **`OnlineHub::CoreVersion` 4 → 5** (a changed `OnlineTraits` and `OnlineServer`): every plugin is rebuilt (the
  gotcha in `PROGRESS.md`: "build the solution again"). `scripts\Check-OnlineIsolation.ps1` stays green: the
  only Lichess-specific piece, the name `"lichess"`, is in `LichessServer`.

## 2. `ChessConnector` and `ChatModel` (step 1)

One state for one online game, in C++; QML only shows it and asks for one call per action (root rule 1).

- **`ChatModel`** (new class, `chatmodel.h/cpp`, a `QAbstractListModel`): rows `{ who, text, kind }`, `kind` one of
  `mine`, `opponent`, `server`. At most 200 rows (the oldest go). Methods: `addOpponent`, `addMine`, `addServer`,
  `replace(lines)` (history), `clear()`; `unread()` counted for lines not `mine`.
- **Own lines.** A line we send is added **when its POST succeeds** (`{"ok":true}`), as `mine`. If the stream
  echoes it, the echo is **dropped**: a line from our own username with the text of an unmatched own line is its
  echo (the model keeps a short list of the unmatched ones). This holds whether Lichess echoes or not. After a
  `chatLoaded` the model is `replace`d by the server's copy, so a line that never arrived is not shown as sent.
- **`ChessConnector`** (the properties capitalised as its others):
  - `Chat` — the `ChatModel`.
  - `ChatAvailable` — an online game that is going on (not over, not a replay), whose `GameServer` has the
    `chat` trait and which we have not turned chat off for. Notified with the game's changes.
  - `ChatUnread`, `ChatOpen` (read/write: QML sets it while the window is open; unread stays 0 while it is).
  - `Q_INVOKABLE void sendChat(text)`, `Q_INVOKABLE void setChatMuted(bool)` / `ChatMuted`: **the switch "turn chat
    off"**: local to the game and not saved. Muted: new lines are dropped, nothing is counted or played, the
    button shows a crossed bubble; the window can still be opened to turn it back on. Sending is allowed only
    unmuted. (Decide C.)
  - `chatLineReceived(who, text)` signal for the window's sound and Recent messages. Only for opponent lines (and
    the server's) that come while the window is closed.
- Cleared when the game changes (`startOnlineGame`, `endGame`, `switchUser`, another profile), not kept after
  the game (Lichess games have no record: LI-14's keeps only the moves and players).
- A reconnect (`Reconnecting`) disables sending, as the move input is, and the window says "Reconnecting…".

## 3. The game page (step 2)

- **`ChatButton.qml`** (new): a round 48 px button (`IconButton` style, a new `chat.svg` bubble icon in the
  icon set), objectName `chatButton`; the badge (`ChatUnread`, "9+" over 9); a short pulse when a line comes in
  (an `ScaleAnimator`, a still highlight with Reduce animations). It exists only while `ChessConnector.ChatAvailable`.
  Accessible name "Chat, 3 unread".
- **`ChatPopup.qml`** (new): a non-modal `Popup` anchored to the button (`closePolicy` Esc and press outside),
  objectName `chatPopup`:
  - the lines in a `ListView`, newest at the bottom, scrolled to the end on a new line; "name: text", our own
    lines marked (the accent colour, "You"), `server` lines in grey italics, as on lichess.org; long words wrap;
  - an input (`maximumLength: 140`, a counter near the limit), Enter sends and keeps the focus;
  - the preset phrases as chips under the input (Hello, Good luck, Have fun!, You too!, Good game, Well played,
    Thank you, I've got to go, Bye!): a click sends it at once;
  - the "Chat off" switch in its header; `Reconnecting…` and a send's failure ("Chat failed: …") in a line under
    the input, not the window's InfoBar;
  - opening it sets `ChatOpen`, focuses the input, marks all read; closing clears `ChatOpen`.
- **Esc**: `GamePage` gets `dialogOpen` true while the popup is open (the qml `CLAUDE.md` rule), so the window's
  Esc closes the chat and does not start leaving the game. The popup also closes when the game ends (the result
  card shows) or the page is left.
- **A click outside** closes it. Whether that click also reaches the board (so "the board stays playable") is
  Qt's behaviour for a non-modal popup; step 2 checks it with a UI test and, if the click is swallowed, closes the
  popup first and lets the next click move.
- **Shortcut**: Ctrl+T opens it with the focus in the input (to check against the window's shortcuts: Ctrl+M,
  Ctrl+N, Ctrl+O are taken).
- **A new line**, window closed: the badge, the pulse, **`GameSounds.play("chat")`** and one line in Recent
  messages (`MessageCenter.addRecent`, "Friend: Good luck", no short message over the command bar: the badge is the
  signal). Window open: nothing but the line.
- **Where the button sits** (Decide A). The button must never cover a board square, a player card's clock, or a
  `MovesPanel` control. In `GamePage` the board, the cards and the panel fill `area`, so a floating button in
  the page's corner would sit on one of them. Recommended: **`area` reserves a strip for it while chat is available**:
  - narrow window: the strip is above the sheet's handle, at the right (`bottomMargin` + 56 px), under the
    bottom card, so the board is up to 56 px smaller in a chat game only;
  - wide window: the strip is at the right of the moves panel when the window has that room already (the board is
    centred with the panel: the slack is `(area.width − boardSize − panelW) / 2`), else `area`'s `rightMargin`
    grows by 56 px;
  - a game without chat (robot, two players, replay, rookrelay) has no strip and no button: its layout and its
    screenshot baselines stay as they are.
  The alternative, a button overlapping the corner of the bottom card or the panel, is shorter but covers
  something in some window sizes.
- The popup opens **above the button**, at most 320 × 360, shrinking to the window in the smallest size (640 × 560).

## 4. Tests

- **ChessQtTests** (against `FakeLichess`, which learns the chat path, records the POST's body, and can push a
  `chatLine` into the game stream: `FakeLichess.chat(user, text, room)`):
  - `LichessStreamTest`: a `chatLine` of `player` gives `chatReceived`; `spectator` doesn't; a line without
    `text` doesn't; `lichess`'s line is the server's.
  - `LichessClientTest`: `sendChat` posts `room=player&text=…`, cuts to 140 characters, refuses empty text; a 429 and
    a closed connection give `chatFailed`; `fetchChat` after the `gameFull` of a rejoin gives `chatLoaded`, and
    again after a resync.
  - `ChatModelTest`: counts unread (not `mine`), the 200-row limit, the own line's echo is dropped, `replace`.
  - `ChessConnector` (in a `ChessConnector…Test`): `ChatAvailable` only for an online game that is going on, on a
    server with the trait; cleared with the game; muted drops lines.
  - `RookrelayTest`: its `traits().chat()` is false.
- **ChessGuiTests** (`tst_lichess`, or a `tst_chat` file if that one is long; `FakeLichess` in
  `ChessGuiTests/fakelichessserver.*` gets the same chat support): the badge counts and clears when the window opens;
  a phrase chip sends the POST; Enter sends the typed text; Esc closes the chat and the game stays; no button in a
  robot game; no button with a rookrelay game.
- **Screenshot scenes** `chat-badge` (button with 3 unread), `chat-open` (the window with lines of both players,
  Lichess's own, and the chips): light and dark, the default size and narrow (640×560), through
  `ScreenshotScene` and a `main.cpp` feed like `playOpponentLeftScene`. The game scenes of an online game without
  chat do not change.
- **Hand tests** (`docs/LI-08-ManualTests.md`, written in step 1) on lichess.org with two accounts.

## 5. Docs touched

`OnlineCore/CLAUDE.md` (an OnlineClient-by-area bullet, the trait, `CoreVersion` 5),
`LiChessConnector/CLAUDE.md` (`chatSystemUser`, the trait), `RookrelayConnector/CLAUDE.md` (no chat),
`.claude/rules/chessgui-cpp.md` (`ChatModel`, `ChessConnector`'s chat), `ChessGui/ChessGui/qml/CLAUDE.md`
(GamePage, `ChatButton`, `ChatPopup`), the `run-chess-app` skill's `scenes.md`. New ChessGui `.cpp` files
(`chatmodel.cpp`) go into `ChessGui.vcxproj`, `ChessGui.pro`, `ChessGuiTests.vcxproj` and
`ChessQtTests.vcxproj`; the QML files and `chat.svg` into `qml.qrc`, `ChessGui.vcxproj` and `ChessGui.pro`.

## Steps (one PR each)

1. **The Board API, the client and the connector (C++ only), with its tests and the hand-test list.**
   Beforehand, **the owner records one real game** (needs two accounts, or a friend): a Rapid or Classical game
   between them, each side typing a few lines, the draw offered, a takeback asked, on lichess.org's page, while
   `curl -N -H "Authorization: Bearer <token>" https://lichess.org/api/board/game/stream/<id>` runs on the
   other side, then `GET /api/board/game/<id>/chat` and one `POST …/chat`. The `chatLine` lines and the answers
   (no token!) go into `docs/lichess/` as the fake server's real lines, as rookrelay's doc did. They settle the
   unknowns above before code depends on them.
2. **The window**: `ChatButton`, `ChatPopup`, the strip in `GamePage`, the sound, Recent messages, the shortcut,
   the UI tests and the scenes with their baselines.
3. **A fix PR** only if the hand tests find something (the echo, a closed chat, the popup's click).

## Not in this ticket

- Spectator chat, reporting or muting a person, Lichess's chat while watching a game.
- Chat after the game ends: the stream is closed then, so the window closes with the result card (the ticket's
  rule). Lichess does allow it; a later ticket can read `GET …/chat` and post again after the end.
- A taskbar flash for a line while the window isn't active (LI-28's nudge does flash). Cheap to add later.
- Chat on rookrelay: its server has none; the `chat` trait is how it joins later.

## Decide (the owner)

- **A. Where the button sits.** Recommended: **a strip `area` reserves** while chat is available (the board is up
  to 56 px smaller in a chat game, nothing is covered). The other: overlap the corner, which keeps the board's
  size and covers a card's clock or a panel's button in some sizes.
- **B. The sound.** Recommended: **a new short, soft `chat.wav`**, so a line isn't taken for a challenge
  (`challenge.wav`) or a low clock (`lowtime.wav`). The other: reuse `challenge.wav` and add no asset.
- **C. "Turn chat off".** Recommended: **local to the game and not saved** (hides and mutes it, as the switch on
  lichess.org's page does). The other: remember it across games in `AppSettings`.
- **D. After the game's end:** the window closes with the game (the ticket), or stays readable on the result
  card. Recommended: closes, as the ticket says.
