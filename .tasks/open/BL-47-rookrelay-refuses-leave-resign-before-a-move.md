---
id: BL-47
title: "Leave the game -> Resign before any move: rookrelay refuses, the player is stuck on the game page"
type: bug
status: open
priority: medium
---

# BL-47 Leave the game -> Resign before any move: rookrelay refuses, the player is stuck on the game page

Found 2026-12-21 in LI-18 step 6's live run against the owner's rookrelay server (`docs/LI-18-RookrelayRun.md`).

- **See it:** on rookrelay start a game (Quick pairing, or a challenge accepted) and, before the first move, press Home →
  "Leave the game?" → Resign. The server answers `400 {"error":"Nobody has moved yet. Abort the game instead."}`; the app
  shows "Resign failed: Nobody has moved yet. Abort the game instead." and stays on the game page. There is no Abort
  button in the UI, so the player waits for the opponent or the server's 30-second first-move abort. (After the
  game was aborted, Home leaves it as for any finished game.)
- **Cause:** `ChessConnector::resignAndLeave()` always posts `resign` (`OnlineClient::resign`); `abortGame` exists in
  `OnlineClient` but nothing calls it. lichess.org accepts a resign before the first moves and ends the game as
  aborted (seen in the same run: quick pairing and a challenge by name, left at once, both "aborted"), so only
  rookrelay shows it.
- **Fix to consider:** with fewer than two plies played post `abort` instead of `resign` (the Board API's own rule: a game
  can be aborted until both have moved), for any server; `tst_lichess` tests 10 and 13, `tst_rookrelay` and the fakes
  expect `resign` today. Also the leave dialog's wording for that case ("Abort the game?").
