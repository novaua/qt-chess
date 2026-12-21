---
id: LI-30
title: "Chat on rookrelay: the server has it, the app's traits say no"
type: task
status: in_progress
priority: medium
---

# LI-30 Chat on rookrelay: the server has it, the app's traits say no

Found 2026-12-21 in LI-18 step 6's live run (`docs/LI-18-RookrelayRun.md`): the owner's rookrelay server already serves
the Board API's chat, although `docs/rookrelay/chesspp-connection.md` says nothing of it and `RookrelayServer`'s traits have
`chat` false (so the app shows no chat button there, LI-08).

- `POST /api/board/game/<id>/chat` (`room=player&text=…`) answers `200 {"ok":true}`.
- The game stream sends the line as `{"type":"chatLine","room":…,"username":"B","text":"…"}` (the sender's own line too),
  as lichess.org does; seen: the sender's own line.
- `GET /api/board/game/<id>/chat` answers `[{"user":"B","text":"…","color":"black"}]`: **an extra `color` field**, no
  system lines seen (a draw offer was not tried).
- Not yet known: the limits (length, rate), a line after the game's end, `room` `spectator`, how a refusal reads.

**The owner (2026-12-21):** yes, chat is meant to be there; it is part of the server's release 1.0. The server's
side, with every change Chess++ needs: `docs/rookrelay/chesspp-update-211226.md` (#305); the site is now called
**Viger Chess** (the id `rookrelay` stays).

**Plan:** [`docs/LI-30-VigerChatPlan.md`](../../docs/LI-30-VigerChatPlan.md): the update doc's U1–U4 (chat on; whose
line by its `color`; the text cleaned as the server does; a game with a guest: the nine phrases only), in two PRs,
then hand tests. The owner chose the recommended Q1–Q4 (2026-12-21). U5–U8 and a finding are LI-31 to LI-35.

Related: [LI-08](LI-08-chat-in-lichess-games.md) (the chat), LI-18 (the plugin).

## Resolution

### 2026-12-21 — step 1: whose line by its side; the text cleaned as Viger Chess does (branch: features/vigerChatSide_211226)

- `OnlineChatLine::color()` from `color` (the stream's `chatLine` and the GET; only "white" / "black", else ""), part
  of `operator==`. `ChatModel::setPeople(…, myColor)` (`ChessConnector` gives the game's side); `kindOf(line)` /
  `titleOf(line)`: a line with a side is ours when it is our side, else the opponent's (with their title); without a
  side (Lichess), by the name as before. `ChessConnector`'s sound and message go by them.
- `OnlineClient::chatText`: zero-width and direction marks dropped, NFC, `simplified()`, then cut to 140, on every
  server (Q1): on lichess.org a run of spaces now goes as one (`tst_chat` test 6b's "nice  move" is "nice move").
- Tests: `ChatModelTest` (two "Player"s told apart by side, from the stream and the GET; without a side the name
  decides), `LichessChatTest` (`ChatText_AsVigerChessKeepsIt`, `ChatLine_ItsSide`; the emoji test's spaces);
  ChessQtTests (Debug) without `LichessNetworkTests`: 429 of 429. `scripts\Run-UiTests.ps1 -Build`: 18 of 19 files,
  then `tst_chat` (the spaces) fixed and `tst_chat`, `tst_chatWindow`, `tst_rookrelay`, `tst_lichess` again: all OK.
- Left: step 2 (U1 chat on, U4 phrases only with a guest), then the hand tests.

### 2026-12-21 — step 2: chat on; a guest's game the nine phrases only (branch: features/vigerChatOn_211226)

- `RookrelayServer::traits()`: `chat` true (`CoreVersion` stays 5). `OnlinePlayer::hasProfile()` from gameFull's
  `profile` (kept by `toJson`). `ChessConnector::chatPhrasesOnly()` / `ChatPhrasesOnly` (decided here, beside
  `chatAvailable`, not in `OnlineClient` as the plan said: the players are here): the server has `guestSignIn` and
  either player has no `profile`. Then `ChatPhrases` is all nine, kept once said, and `sendChat` sends nothing else;
  `ChatPopup`'s input is off, "With a guest, only these phrases can be sent".
- `FakeRookrelay` as Viger Chess: `profile` on every player but the guest "Player" (`setProfile`), `color` on its chat
  lines. `tst_rookrelay` test 4 (a guest's game: the phrases, input off, the echo once, the opponent's line unread)
  and 4a (two accounts: lichess.org's groups); `RookrelayTest` (`chat` true, `Player_Profile`).
- Tests: ChessQtTests (Debug) without `LichessNetworkTests`: 430 of 430; `scripts\Run-UiTests.ps1 -Build`: 19 files,
  0 failed. No screenshot scene shows a rookrelay game. A picture of the guest's chat window was looked at: nine
  phrases in three rows, the input off.
- Hand tests written: `docs/LI-30-ManualTests.md` (the owner's server). Left: run them, then close.

### 2026-12-21 — hand tests 1-7 run live (branch: features/vigerChatOn_211226)

- On the owner's server, chat on, with the test accounts: Chess++ (step 2, offscreen) as one side through a
  temporary `TestSetup` hook (removed after), the other side a script on the API. All of 1-7 passed: the guests'
  phrases only (the server refuses a guest's typed line), the same name told apart by side, each line once,
  "good  game" sent as "good game", "You have just sent that.", an emoji shown, Leave and Continue keep the lines,
  a line after the end in 5.0 s.
- Not run: the website's view, sound and colours on a real screen, 8 live. Left: the owner's look, then close.
- Seen on the way: the leave dialog's Leave button has no `objectName` (a test would need one).
