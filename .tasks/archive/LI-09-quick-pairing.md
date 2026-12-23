---
id: LI-09
title: "Quick pairing"
type: task
status: done
priority: medium
---

# LI-09 Quick pairing

Plan: [`docs/LI-09-QuickPairingPlan.md`](../../docs/LI-09-QuickPairingPlan.md) (the owner's decisions of 2026-11-20: greyed Bullet/Blitz tiles, Custom as on lichess.org, rated by default, the seek goes on across pages with an icon in the command bar to cancel it). Five steps, one PR each. Hand tests: [`docs/LI-09-ManualTests.md`](../../docs/LI-09-ManualTests.md) (two Lichess accounts).

<!-- migrated from TASKS.md:306 (Lichess Improvement Backlog) -->

- [ ] LI-09 Quick pairing [Medium], **not started; needs a plan** (the owner, 2026-11-19). Play a random opponent of about the player's rating, as lichess.org's **Quick pairing** tiles do, without a link to share or a name to type. Today a Lichess game starts only from a challenge: to a friend by link, to a named player, or one received (BL-10).
  - **Board API** (to confirm in the plan): `POST /api/board/seek` makes a public seek, with `time` + `increment` (minutes + seconds), or `days` for correspondence. Its parameters:
    - `rated`;
    - `variant` (`standard`, `chess960`: LI-01A);
    - `ratingRange` (e.g. `1300-1700`).
    - A real-time seek lasts as long as its HTTP connection stays open: closing it cancels the seek.
    - When someone takes it, the game comes as a `gameStart` on the event stream, which the app already handles (challenges, BL-10) and which opens the game as today.
    - A correspondence seek returns at once with the seek's id.
  - **The Board API's limit:** like challenges (LI-02), seeks may only be **Rapid, Classical or Correspondence**; Bullet and Blitz are for the browser and bots. So of lichess.org's tiles only these work here: 10+0, 10+5, 15+10, 30+0, 30+20, plus Correspondence (days per move). In the plan:
    - Bullet and Blitz tiles either aren't shown, or are shown greyed with "Open on lichess.org" (recommended: the familiar grid, honest about what this app can do);
    - a **Custom** tile: the challenge card's `TimeControlPicker` limited to what is allowed.
  - **The UI:**
    - a **Quick pairing** section at the top of the Online page (after the challenges to the player): the tiles as on lichess.org, "10+0 Rapid", with the player's rating in that pool;
    - a Rated / Casual switch;
    - the Variant row (`AppSettings.onlineChess960`);
    - optionally a rating range around the player's rating;
    - perhaps also a Home card or the "Play online" card's menu.
  - **While it waits:** clicking a tile starts the seek. The tile shows a ring and "Looking for an opponent… 0:12" (`BusyButton`, BL-16); a Cancel closes the seek. Only one seek at a time.
  - **What ends the wait:**
    - leaving the page keeps the wait, shown on Home's bar, with Cancel; closing the app or signing out cancels it;
    - an incoming challenge accepted meanwhile cancels the seek first;
    - not during a running real-time Lichess game (as `CanAcceptChallenge`).
  - **Errors:** Lichess's refusal (a 400 for a speed the Board API doesn't allow, a rate limit 429, a provisional account's rating range) as a message, not a silent stop.
  - **C++:** `LichessClient::seek(…)` / `cancelSeek()`, `Seeking`, `seekFailed`; the seek's connection held open and closed on cancel (a `QNetworkReply` kept, aborted to cancel); `ChessConnector` only through the existing `gameStart` → game start.
  - **Tests:**
    - `FakeLichess` takes a seek, holds the connection, and starts a game after a while (a `gameStart` on its event stream), or is cancelled;
    - `LichessClientTest`: cancel closes the connection, a 400 / 429 is reported;
    - `tst_lichess`: a tile starts a game, Cancel stops the wait;
    - scenes `quick-pairing`, `quick-pairing-waiting`, narrow;
    - a hand test on lichess.org (a real opponent; a second account seeking the same tile makes it quick).

## Resolution

### 2026-11-20 — step 1: LichessClient's seek (branch: features/li09QuickPairing_201126)
- `LichessClient::startSeek(limitSec, incrementSec, days, rated, variant)` / `cancelSeek()`, the `seek` property (`seekState()`, `seekChanged`), `seekFailed`, `seekSent` (correspondence), `speedOf`. The method is `startSeek`, not the plan's `seek`: QML can't have a method and a property of one name.
- The real-time seek's POST held open (`_seekReply`, aborted to cancel); its game: the first `gameStart` of source `lobby` / `pool`, of the seek's speed, not a game known when it began; the fallback when Lichess closes the request: Your games polled for a new real-time game of that speed, else after 5 s "No opponent was found: Lichess ended the seek." Ended by `cancelSeek`, any game starting (`streamGame`), `acceptChallenge` / `acceptRematch`, a new token, the destructor; not by `stopStream`.
- Tests: `ChessQtTests/LichessSeekTest.cpp` (17) against `FakeSeekLichess` (`FakeLichess.h`; `FakeLichess::dropped`: the connections the client closed). All 327 ChessQtTests pass (Debug); ChessGui builds.
- Left: steps 2–5 (the Online page, the wait beyond the page, Custom, docs and hand tests).

### 2026-11-20 — step 2: the Online page's Quick pairing card (branch: features/li09QuickPairingCard_201126)
- `QuickPairingGrid.qml`: lichess.org's 3 × 4 tiles; Rapid and Classical seek (`LichessClient.startSeek`), Bullet and Blitz greyed and open lichess.org (D1), Custom opens lichess.org's "Create a game" until step 4; the player's rating per pool (Chess960: its pool); the waiting tile shows a ring and the time waited, a click on it cancels. `timecontrols.js`: the presets, shared with `TimeControlPicker`.
- `OnlinePage.qml`: the **Quick pairing** card after "Challenges to you": Rated / Casual (`AppSettings.quickRated`, rated by default), its own Variant row (`AppSettings.quickChess960`, `VariantPicker.quick`), the grid, "Looking for an opponent… 0:12" with Cancel; refusals in the page's error bar. Leaving the page cancels the seek for now (step 3: it goes on, with the command bar's icon).
- Tests: `fakelichessserver` holds a seek (`seekOpen`, `pairSeek`, `refuseSeeks`, `closedByApp`); `tst_lichess` `test_13_quickPairing` (greyed tiles, ratings, the request body, Cancel, a refusal, Casual, paired → the game page); `tst_lichess960`: a Chess960 seek. All 13 UI test files pass (Release). Scenes `quick-pairing`, `quick-pairing-waiting` (also `@640x560`).
- Not done: `GameStartTiming` "quick pairing" (ChessConnector can't tell a seek's game from one accepted on Lichess: both are "Lichess game").

### 2026-11-20 — step 3: the seek goes on beyond the Online page (branch: features/li09SeekIndicator_201126)
- `SeekIndicator.qml` in `CommandBar`, at the right end of every page's bar while `LichessClient.seek` waits: a ring (a still clock with Reduce animations), the time waited beside it when the bar is at least 720 px wide; its menu: "Looking for an opponent · 10+0 Rapid · Rated · 0:42" and **Cancel seeking** (D5).
- Back from the Online page no longer cancels the seek: `ChessGame._closePage` says "Still looking for an opponent. Cancel it from the icon at the top." once a seek; a seek that fails while the page isn't open: `ChessGame.notify` ("Quick pairing: …"). The game opens from any page when paired. Switch user ends the seek (`ChessGame._doSwitchUser`: the profile picker keeps the profile's token, so `setToken` alone wouldn't; another profile's token or none still ends it there).
- Tests: `tst_lichess` `test_14_seekBeyondThePage` (Back keeps the seek and says so once, the icon on Home and the Online page, its menu's Cancel seeking closes the request, a seek paired on Home opens the game, Switch user ends it). Scene `quick-pairing-indicator` (Home, its menu open; also `@640x560`: the ring only).
- Left: steps 4 (Custom: `SeekDialog`, correspondence) and 5 (docs, hand tests).

### 2026-11-20 — the code review of steps 1–3 (branch: features/li09SeekIndicator_201126)
- The seek's game: one rule for a `gameStart` and the fallback's Your games (`seekMatches`): source lobby or pool, of the seek's speed, variant and rating, not known before, not one being accepted or waited for, and no move of ours yet (`hasMoved`; a game going on is refused even when Your games hadn't loaded when the seek began). The fallback used to take any new game of the right speed.
- The fallback asks Your games quietly (`pollSeekGame`, every 1.5 s): the Online page's list no longer flickers to loading, and a refresh the player started isn't aborted.
- The seek's request dropped by the network (an error after the 200): still looked for in Your games, then "The connection to Lichess was lost, and the seek with it. Try again." instead of "No opponent was found".
- One real-time game at a time: a real-time challenge of ours (link or to a player) cancels the seek; a seek isn't started while one waits ("A challenge of yours is waiting: cancel it first").
- A rejoin (Continue) ends the seek only once its game is there: a rejoin that fails leaves the seek waiting.
- Switch user cancels the seek in `ChessConnector::switchUser` (one call per user action), not in QML.
- The time waited is counted once, in C++ (`LichessClient.seekWaitedSec`, once a second; `seeking`), for the grid and every page's `SeekIndicator`: no QML timer per view; `fixSeekWaited` for the scenes.
- Tests: `LichessSeekTest` +5 (the fallback's kind of game and its quiet poll, the lost connection, a challenge cancels and blocks a seek, a rejoin ends it only when its game starts, the waited count), `OtherGamesStart_NotTaken` with a casual, a Chess960 and a moved game; `FakeSeekLichess`'s seek is chunked (a clean end vs a dropped connection). The UI tests' `pairSeek` makes the game from the seek's own clock, variant and rating.

### 2026-11-20 — step 4: Custom, the Seek dialog (branch: features/li09SeekDialog_201126)
- The grid's Custom tile opens `SeekDialog` (D2; in `ChessGame.qml`, asked by the Online page's `customSeekRequested`) instead of lichess.org: Real time (minutes ¼ … 180 and increment 0 … 180 s on lichess.org's slider steps) or Correspondence (days per move 1 … 14); the clock and its speed as it changes ("½+12 · Rapid"); below Rapid Seek is off (button and Enter) and says why. Rated / Casual and the variant come from the card; the last choice is remembered (`AppSettings.seekCorrespondence`, `seekLimitSec`, `seekIncSec`, `seekDays`; 20+0 to start: 20+10 is Classical by Lichess's rule, so the plan's example was wrong).
- A real-time custom seek waits on the Custom tile (the ring, the time and its clock, "½+12"; a click cancels); a correspondence one says `seekSent`'s message in the Online page's `seekSentBar` with **Open on lichess.org** (D6), or `ChessGame.notify` off the page.
- Tests: `tst_lichess` test_15 (Blitz refused with the reason and nothing sent, ½+12's request `time=0.5&increment=12`, the Custom tile waiting and cancelling, a casual Chess960 correspondence request `days=3` and its message). Scenes `seek-dialog` (also `640x560`), `seek-dialog-blitz`, `seek-dialog-days`. All UI test files pass.
- Left: step 5 (docs, the hand tests with two Lichess accounts).

### 2026-11-20 — the code review of step 4 (branch: features/li09SeekDialog_201126)
- A real-time seek from the dialog waits on the Custom tile even with a tile's clock (10+0), and Custom cancels it (`ChessGame._customSeekSince`: the seek's `since`, passed to the grid's `customSince`).
- The dialog checks again that a seek may start (`available`: no seek waiting, no game starting or running in real time; Seek off with the reason, `onAccepted` checks too) and closes when a Lichess game starts (`onGameStarted`).
- The Online page's bars go only when a seek is sent: Cancel in the dialog keeps the correspondence seek's message.
- Accessibility: the sliders' names carry their minutes and seconds (their value is a step's index); the waiting Custom tile's name has its clock.
- The reason in seconds ("the clock's seconds plus 40 × the increment must reach 480"); one speed name (`lichess.js` `speedName`, now also in `timecontrols.js` `seekText`).
- `tst_lichess` test_15: + a tile's clock from the dialog on Custom, no second seek while one waits, Cancel keeps the message. All 13 UI test files pass.

### 2026-11-20 — step 5: docs and hand tests (branch: docs/li09ManualTests_201126)
- `docs/LI-09-ManualTests.md`: ten scenarios with two Lichess accounts:
  - a pool tile on lichess.org against the app's seek (Risk 1: does Lichess pair them; a rated seek, aborted before a move);
  - B joins from the lobby list, Cancel takes the seek off Lichess (the tile, the icon, closing the app), paired while on another page;
  - a rated seek seen in the lobby, Chess960, a custom clock (20+0, the Blitz refusal, ½+12);
  - a correspondence seek (joined later; cancelled on lichess.org);
  - Lichess's refusal while A plays on lichess.org;
  - a real opponent. Each notes the `gameStart` line's `source` (Risk 2).
- CLAUDE.md: LichessClient's seek API.
- Left: the owner runs the hand tests; then LI-09 is closed (`status: done`, moved to `archive/`).

### 2026-11-22 — the owner's first hand tests; no rating on the tiles (branch: features/quickPairingNoRating_221126)
- The owner played Quick pairing against real Lichess players: every Rapid tile paired, the games played to the end, Cancel stopped a search. Written into `docs/LI-09-ManualTests.md` ("Results so far"): scenario 10 OK, 2 and 3 partly, 1 and 4–9 not run yet.
- The tiles no longer show the player's rating in that pool ("1500?" read as a setting; lichess.org's tiles show none): `QuickPairingGrid` without `ratingText` / `chess960`; `tst_lichess` test_13 checks there is none; the plan's QML section and D4 say so.
- A service of our own for Bullet and Blitz (which the Board API refuses): noted in TSK-13.
- Left: scenarios 1 and 3–9 of the hand tests; then LI-09 is closed.

### 2026-12-21 — live run on lichess.org with two test accounts (branch: docs/liveRunsLi16Li09Tsk04_211226)
- Results in `docs/LI-09-ManualTests.md` ("Live run, 2026-12-21"): a seek pairs with B's matching seek in under 2 s,
  `source` `lobby`; Chess960 OK; Custom 20+0, 13+7 and ½+12 OK (Lichess takes ½+12); Cancel from the icon and
  Back → Home's icon OK; paired while on Home OK; the 429 refusal reads "Quick pairing: Lichess asks to wait a minute
  before seeking again".
- Learned: seeks are rate-limited per address (about 6, then ~50 s of 429); real players take a public seek in seconds
  (a rare clock keeps two test accounts together); a correspondence seek is joined, not paired by a second seek.
- **Not run** (need lichess.org's own pages or a stranger-safe probe): 1 (pool tile), 5 (rated, B's view), the Lobby
  list in 2 and 3, closing the app in 3, the Games page in 4, Your games in 8, a seek while A plays in a browser in 9.
- Left: the scenarios above are now a checklist, `docs/LI-09-ManualTests.md` ("Still to do by hand") with each scenario's remaining steps; LI-09 closes once the owner has run them or decides not to.

### 2026-12-23 — live run: the app closed, the Games page, a game elsewhere (branch: docs/liveRunsLi09Tsk04_231226)
- `docs/LI-09-ManualTests.md` 3 (step 5), 4 and 9: OK. 9: Lichess refuses the seek, "Quick pairing: You are already playing …".
- Left, need B signed in on lichess.org in a browser: 1 (a pool tile), the Lobby rows of 2 and 5, 8 (a correspondence seek joined).

### 2026-12-23 — closed by the owner (branch: bugs/withdrawChallengeOnClose_231226)
- Closed with these hand tests not run (they need B signed in on lichess.org in a browser): 1 (a pool tile), the Lobby
  rows of 2 and 5, 8 (a correspondence seek joined). They stay in `docs/LI-09-ManualTests.md` and in BL-42's list.
