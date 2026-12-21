---
id: LI-08
title: "Chat in Lichess games"
type: task
status: in_progress
priority: medium
---

# LI-08 Chat in Lichess games

<!-- migrated from TASKS.md:295 (Lichess Improvement Backlog) -->

- [ ] LI-08 Chat in Lichess games [Medium], **not started; planned, the owner decided its open points (2026-12-21): [`docs/LI-08-ChatPlan.md`](../../docs/LI-08-ChatPlan.md)**; the chat stays after the game ends, as on lichess.org (the owner, 2026-11-19; BL-07's chat). Chat with the opponent as lichess.org allows, not as a panel: a **round chat button in the game page's bottom right corner**, over the board area, with a count of unread messages, which opens a small chat window above it. It should look familiar to Lichess players.
  - **Board API** (to confirm in the plan): the game stream's `chatLine` lines (`room`: `player` or `spectator`, `username`, `text`); `POST /api/board/game/{id}/chat` (`room=player`, `text`); `GET /api/board/game/{id}/chat` for the chat so far when a game is rejoined (LI-04, BL-18). The `board:play` scope covers it. `gameFull` also has the chat's state; to check whether the opponent or Lichess has turned chat off (kid mode, a closed chat).
  - **The button:** shown only in a Lichess game (not robot, two players or replay) while the chat is on. A badge with the unread count, and a short pulse when a message comes in (still with Reduce animations). A new message plays a soft sound and goes to Recent messages (`MessagesFlyout`). It must not cover the board's squares or the moves panel's controls; in a narrow window it sits above the moves sheet's handle.
  - **The chat window:** a popup anchored to the button, not modal, so the game goes on behind it, and the board stays playable when it doesn't overlap. It holds:
    - the lines as on lichess.org: "name: text", the player's own lines marked, Lichess's own lines (draw offered, takeback…) in grey italics;
    - an input of up to 140 characters (Lichess's limit), sent with Enter;
    - the preset phrases as chips: Hello, Good luck, Have fun!, You too!, Good game, Well played, Thank you, I've got to go, Bye!;
    - a switch to turn chat off for the game, as on lichess.org.
  - Esc or a click outside closes it; opening it marks everything read. It stays open across moves, and closes when the game ends and the result card shows. Keyboard: a shortcut to open it, with focus in the input.
  - **C++:** `LichessClient` parses `chatLine` and posts chat (`chatReceived(username, text, room)`, `sendChat(text)`; spectator lines ignored); `ChessConnector` keeps the game's chat as a model (`Chat`, `ChatUnread`, `sendChat`), cleared when the game changes. Not kept after the game (Lichess games have no record).
  - **Tests (chat):** `LichessStreamTest` / `LichessClientTest` for `chatLine` and the POST; `FakeLichessServer` that chats back; `tst_lichess`: the badge counts, the window opens, a phrase is sent, Esc closes it. Scenes: `chat-badge`, `chat-open`, light and dark, narrow. A hand test on lichess.org with two accounts.

## Resolution

### 2026-12-21 — step 1: the Board API, the client and the connector (branch: features/chatClient_211226)

#### What was done
- `OnlineClient`: the stream's `chatLine` (room `player`), `sendChat(gameId, text)` (form POST, 140 characters, a 429 worded)
  and `fetchChat(gameId)` (GET, after a started game's `gameFull` and a resync, never against the AI); both take the
  game's id and survive `stopStream()`, so they work after the game's end. `OnlineChatLine`; signals `chatReceived`,
  `chatSent`, `chatLoaded`, `chatFailed(gameId, text, message)`.
- `OnlineTraits::chat` (Lichess yes, rookrelay no), `OnlineServer::chatSystemUser()` (Lichess `"lichess"`);
  `OnlineHub::CoreVersion` 4 → 5 (plugins' JSON too: build the solution again).
- `ChatModel` (new) and `ChessConnector`: `Chat`, `ChatAvailable`, `ChatMuted`, `ChatPhrases` (lichess.org's two groups, in
  C++, not a `chat.js`), `ChatUnread`, `ChatOpen`, `sendChat`, `setChatMuted`, `chatLineReceived`, `chatFailed`; the echo of
  our own line is dropped whichever comes first, the echo or the POST's answer; a light poll after the game's end.
- Tests: `ChatModelTest` (10), `LichessChatTest` (9), `RookrelayTest` (no chat), `tst_chat` (9, the connector through
  `FakeLichess`: `say`, `setChatEchoes`, `refuseChat`), `tst_rookrelay` (no chat). `FakeLichess` (ChessQtTests) answers the
  chat paths for every test: two old fakes took the new `GET …/chat` for a second game stream.
- ChessQtTests 424 pass, ChessTests 165, UI tests 17 files (Debug) all pass.

#### Left
- The owner's recording of one real game (`docs/LI-08-ManualTests.md`, part 1): whether the stream echoes our lines, a
  `gameFull` replays the chat, and above all whether POST and GET still work **after the game's end** (the plan's D; if
  not, the chat closes with the game).
- Step 2: the window (`ChatButton`, `ChatPopup`, the strip in `GamePage`, the sound, Recent messages, the `C` key), its UI
  tests and scenes. Then the hand tests (part 2) and the fixes.

### 2026-12-21 — step 2: the window (branch: features/chatWindow_211226)

#### What was done
- `ChatButton` and `ChatPopup`; `GamePage` reserves the 56 px strip while `ChessConnector.ChatAvailable` (right in a wide window and where the width allows, else above the sheet's handle), puts the button in it and the panel above it; `dialogOpen` while open (Esc closes the chat, not the game); the chat is closed when the page is left. `chat.svg`, `chat.wav` (`scripts/make_sounds.py`), the window's `C` shortcut and the `chatLineReceived` sound plus Recent messages line.
- Tests: `tst_chatWindow` (10: strip and button covering nothing at 1400x900 and 640x560, badge, sound, Recent messages, the panel's words, a phrase and a typed line sent, a refused line's reason, Esc, `C`, Chat off, the end phrases after the game, no chat on Home or against the computer), `tst_rookrelay` and `tst_chat` as before; all 18 UI test files pass (Debug). Scenes `chat-badge`, `chat-open`, `chat-open-ended` (also `640x560`, `1400x900`) looked at.

#### Left
- The owner's recording of one real game (`docs/LI-08-ManualTests.md`, part 1) and the hand tests, part 2; the fixes they bring. Ask before closing LI-08.

### 2026-12-21 — owner's first look on lichess.org (branch: docs/li08FirstHandCheck_211226)

- The owner played with the merged window on lichess.org: it works as expected, **and the chat keeps working after the game's end** (plan's D holds; the "close with the game" fallback is not needed).
- Not yet said: the echo of own lines, a rejoin's history, a closed chat, the 429 and the narrow window (`docs/LI-08-ManualTests.md` part 2). LI-08 stays `in_progress`; ask before closing.

### 2026-12-21 — the recording and what it found (branch: bugs/chatLineNormalise_211226)

- The part 1 recording was made with two test accounts (`docs/LI-08-Recorded.md`). It confirms the plan: the stream echoes our own lines, Lichess's own lines come in the stream (`lichess`), a rejoin's `gameFull` has no chat (the app asks with `GET`), and **POST and GET work after the game's end** (also 25 s later).
- Found: Lichess **drops emoji and symbols, tabs and line breaks** from a line, so our row (the typed text) did not match the stream's echo and showed twice; and a refused form's reason is in an `error` **object**. Fixed: `OnlineClient::chatText` (same cleaning before sending, ChessConnector uses it for its pending row), `errorMessage` reads the object. Tests: `LichessChatTest` 2 more (426 pass), `tst_chat` `test_06b_emojiLine` (all 18 UI files pass, Debug).
- Left: part 2's 2, 6, 7, 8, 11, 12 in the window (owner). A closed or kid-mode chat and a 429 can't be made with ordinary accounts. Ask before closing LI-08.

### 2026-12-21 — the window checked against the real lichess.org (branch: docs/li08LiveCheck_211226)

- A one-off harness (not committed; the tests' rule is that they never reach lichess.org): the app's test window linked to a test account by a token from the environment (never in QML), a script playing the other account on cues; 12 steps passed, results in `docs/LI-08-ManualTests.md`.
- Found, filed as BL-46 (low): the open panel covers part of the board in a 640x560 window and takes the clicks there.
- Left: part 2's 9, 11 and 12 (a rejoin from Home, the polling stopping, a closed chat), none reachable this way. The hand tests that were possible have passed; ask the owner whether to close LI-08 on that.
