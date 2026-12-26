---
id: BL-22
title: "Broadcast: watch the game in a browser, like a chess TV"
type: task
status: done
priority: medium
---

# BL-22 Broadcast: watch the game in a browser, like a chess TV

<!-- migrated from TASKS.md:112 (In Progress / Backlog) -->

- [ ] BL-22 Broadcast: watch the game in a browser, like a chess TV [Medium], **not started; needs a plan** (the owner, 2026-11-19).
  - **What it is:** the app hosts a small HTTP server. A browser that opens its address sees the game on the board live:
    - the board, with the last move and a check marked;
    - the players' names, and the clocks when the game has them;
    - the move list;
    - the result when the game ends;
    - the FEN of the current position on request.
  - **Off by default:** a Settings section "Broadcast" (or under Advanced) turns it on; until then no server runs and no port is open.
  - **What is shown:** the game on the board in every mode: vs the robot, two players, a Lichess game, maybe a replay. Between games the page says "No game on the board" and keeps the last result. Only one game, the one in the window: there's no channel list.
  - **Read only:** a viewer can't move, offer anything or change anything. No profile data beyond the shown names, never the Lichess token.
  - **Addresses** (to fix in the plan):
    - `/` the viewer page, from the app's resources (qrc): HTML, CSS and a little JS, the board drawn with the app's own piece images, light and dark, fitting a phone too;
    - `/fen` the current FEN as `text/plain`;
    - `/pgn` the game so far (`GamePgn`);
    - `/api/game` the state as JSON (players, side to move, moves in SAN and UCI, FEN, clocks, result);
    - `/events` the live updates as **Server-Sent Events** (`text/event-stream`, the browser's `EventSource`, which reconnects on its own). It is simpler than WebSockets, and one direction is all that is needed.
  - **The server, to choose in the plan:**
    - **Qt HTTP Server** (`QHttpServer`, a Qt add-on module, as Multimedia is): it would have to be installed, built in and deployed (the installer, `Deploy-Qt.ps1`);
    - **a small server of our own on `QTcpServer`**, as `FakeLichess` is in the tests: GET only, a few routes, no new dependency. Recommended, since the needs are small.
  - The server runs on the GUI thread or its own thread. It only reads a snapshot that `ChessConnector` publishes after each change, so viewers never touch the game.
  - **Settings:**
    - the switch;
    - the port (default e.g. 8765; "in use" reported, not a silent failure);
    - **who can watch**: this computer only (`127.0.0.1`, the default) or the local network (all addresses, Windows' firewall will ask; a warning);
    - for the network, perhaps a random access code in the URL;
    - the address shown with Copy and Open in browser, and how many are watching.
  - **Fair play, a question for the owner:** broadcasting a running Lichess game lets someone watching help the player, which breaks Lichess's rules. Options:
    - no broadcast of a running Lichess game;
    - a delay (e.g. N moves or seconds, as Lichess TV delays);
    - a warning only.
  - **C++:** a `BroadcastServer` class (ChessGui, its source also in `ChessGuiTests.vcxproj`), owned by `AppServices`, started and stopped by the setting; `ChessConnector` gives the snapshot and a change signal (moves, takebacks, result, a new game, the clock each second).
  - **Tests:**
    - `ChessQtTests` with `QNetworkAccessManager` against the server: `/fen` after moves, `/api/game`, an update on `/events` after a move, a takeback, an unknown route 404, the server off when the setting is off;
    - a UI test that turns it on and reads `/fen`;
    - the viewer page checked by hand in Edge and on a phone in the same network;
    - a screenshot of the Settings section.

## Resolution

### 2026-12-25 — built, with default decisions (branch: features/broadcast_251226)

- Plan, decisions and hand tests: `docs/BL-22-BroadcastPlan.md`. In short: a server of our own, off by default, this computer or the
  local network (with a random code); an online game under way isn't shown.
- `BroadcastServer`, `ChessConnector::broadcastState`, `BroadcastCard` in Settings, the page in `ChessGui/ChessGui/broadcast/`, the
  scene `broadcast`.
- Checked: ChessTests 180 of 180, ChessQtTests 573 of 573 (Debug), all 25 UI test files (Release); the scene `broadcast`; the page in
  headless Edge (dark), wide and narrow: from the app without a game, and with a position from a stand-in server.
- Code review (medium): three findings, fixed: a viewer who came while a move was settling took it from the others; the network's
  address that comes late or changes (looked up every 10 s; no test); the board cut off on an upright tablet.
- Left: the owner's hand tests (a phone on the network, Windows' firewall, a real Lichess game).

### 2026-12-26 — the end of a game shown (branch: bugs/broadcastGameEnd_261226)

- The owner's hand test: a two-player game ended by a resignation, and the page gave no sign of it: only a line of plain text beside the
  board said it.
- Now as in the app: a box ("Game over", "White won" / "Black won" / "Draw" / "Game aborted", how), and the red square and flag on the
  king that resigned or lost on time (`flaggedKing` in `broadcastState`). Both stay after the game is left, until the next one.
- Also: the tab's icon still asked for a `.png` piece, gone since BL-73.
- Checked: `tst_broadcast` (9 passed, Release; new: a resignation); the page in headless Edge, wide and at a phone's width.
- The owner's hand tests so far, OK: the pieces (BL-73), a promotion, the last move's highlight during a game; flipping the board in the
  app doesn't turn the page, which is fine (the page has its own Flip board).

### 2026-12-26 — closed (branch: bugs/broadcastGameEnd_261226)

- The owner's hand tests: a takeback, a rematch and the clocks OK; a game on Lichess and on Viger Chess is hidden, as it should be; "overall is good", so closed.
- Not tried from another device (the owner: fine for now). Not reported on: the broadcast off and on with the page open, a light browser.
