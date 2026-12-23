---
id: LI-36
title: "Withdraw a direct challenge when the app closes"
type: bug
status: open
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
