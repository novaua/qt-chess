---
id: LI-36
title: "Withdraw a direct challenge when the app closes"
type: bug
status: done
priority: low
---

# LI-36 Withdraw a direct challenge when the app closes

Found in TSK-04's live run (2026-12-23). A direct challenge or rematch waiting for a named player is held by its
`keepAliveStream` request (`OnlineClient::challengeUser`). Closing the app only drops the connection, and Lichess keeps
the challenge for about 20 s more (21 s measured with a script, about the same with the app), without a
`challengeCanceled` to the other player. If they accept in that time, a game starts with nobody at the board.

- **See it:** Rematch against a named player, close the window, and ask `GET /api/challenge` with that account: the
  challenge is still under `out`.
- **Cause:** `LeaveFlow.windowClosing` lets the window close; only `cancelChallenge` (Cancel, Esc) tells Lichess.
- **Fix idea:** on close with a direct challenge waiting, send the cancel and give it a short time (about 1 s) before the app
  goes. Not for an open link: that one is kept for the next start on purpose.
- Viger Chess: how long it keeps one after a dropped connection isn't checked.

## Resolution

### 2026-12-23 — done (branch: bugs/withdrawChallengeOnClose_231226)
- **Cause:** closing the app only dropped the challenge's `keepAliveStream` request; Lichess notices that about 20 s later.
- **Fix:** `OnlineClient::withdrawChallengeOnQuit(waitMs = 2000)`, called for each client on `aboutToQuit`
  (`AppServices::start`): sends `POST /api/challenge/<id>/cancel` and waits for the answer, 2 s at most, in an event loop
  of its own. The window has closed by then, so the wait isn't seen; no change in `LeaveFlow`.
- Left on the server as before: a challenge without a clock (LI-37: its game is then under Your games) and an open link.
  A challenge whose id Lichess hasn't sent yet (the app closed within the first moments) isn't cancelled.
- **Tests:** `LichessChallengeTest`: `Quit_WithdrawsTheWaitingChallenge` (a real `aboutToQuit`; the cancel answered, or
  never), `Quit_LeavesTheOthersOnLichess`. The call in `AppServices` has no test of its own.
- **Live run on lichess.org, 2026-12-23** (two test accounts; the real `ChessGui.exe`, a temporary hook sending a casual
  10+0 challenge and closing the window): B's event stream got `challengeCanceled` before the app had exited, and the
  challenge was off Lichess at the exit (before the fix: about 20 s later, B not told). Lichess answered the cancel within
  0.1 s.
- Viger Chess gets the same cancel; how long it keeps a challenge after a dropped connection is still not checked.
