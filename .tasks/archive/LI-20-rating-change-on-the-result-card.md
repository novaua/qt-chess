---
id: LI-20
title: "The rating change on a rated Lichess game's result card"
type: task
status: done
priority: high
---

# LI-20 The rating change on a rated Lichess game's result card

From the MVP spec (BL-41, [`docs/MVP-ReleasePlan.md`](../../docs/MVP-ReleasePlan.md) §1): the post-game summary
shows the rating change. Today a Lichess game's result card (`ResultCard.qml`) shows the result, Rematch, New
opponent and Review moves, but no rating change. `GameLibrary`'s `ratingChange` is the local robot rating only.

**Wanted:** after a **rated** Lichess game ends, the card shows the player's new rating and its change, as
lichess.org does: "1523 +8" (green), "1515 −8" (red), "1515 ±0". A casual game shows nothing. The change
appears when it is known; the card doesn't wait for it, and says nothing if it never comes.

**Where it comes from** (to confirm when starting): the Board API's game stream doesn't carry the change. After
the game ends, `GET /game/export/{id}` (JSON) gives `players.white|black.rating` and `ratingDiff`; Lichess may
need a moment to compute them, so retry once or twice. An `OnlineServer` member if rookrelay differs (LI-18).

**Also:** keep the change in the game's library record and its PGN (`WhiteRatingDiff` / `BlackRatingDiff`, as
Lichess exports), and refresh the profile's ratings (`accountFetched`) so the Online page's ratings are current.

**Tests:** `FakeLichess` answers the export with a `ratingDiff`; a UI test reads the card for a rated game and
finds nothing for a casual one; ChessQtTests for the parsing; a screenshot scene (`lichess-result` with a change).

## Resolution

### 2026-11-29 — done (branch: features/li20RatingChange_291126)

- **Where it comes from:** `OnlineClient` asks `GET /game/export/<id>` (JSON, no moves) 1 s after a rated game
  ends (not aborted, nor `noStart`), again after 2 and 4 s while the players' `ratingDiff` isn't there;
  `handleGameExport` emits `gameRatingChanged(gameId, whiteDiff, blackDiff)`. Kept in `OnlineCore` (the
  export is lichess.org's; a server without it just never tells a change). Not stopped by `stopStream()`.
- **Shown:** `ChessConnector.PlayerRatingChange` (`{ rating, diff }`), the result card's "Rating 1531 +8"
  under the result (green, red "−8", grey "±0"); nothing for a casual game or before the change comes.
- **Kept:** `OnlinePlayer` has the diff (`ratingDiff` in its JSON); `onOnlineRatingChanged` writes both into
  the kept record (also after the game was left); the PGN tags `WhiteRatingDiff` / `BlackRatingDiff` as
  Lichess ("+8", "-8", "+0"). `AppServices` fetches the account again on the change (the profile's ratings).
- **Tests:** ChessQtTests `LichessRatingChangeTests` (parsing, the player's JSON, the retry against
  FakeLichess, none for casual / aborted) and `GamePgnTest` (the tags); `tst_lichess` test 08 (casual:
  nothing) and new test 22 (rated, the first export without the change: the card, the PGN, the account
  fetched); FakeLichess `setRatingChange` and `/game/export/<id>`. Scene `lichess-result` (and
  `lichess-new-opponent`) shows "Rating 1531 +8".
- Not checked against lichess.org itself: a real rated game's export (the next Lichess hand-test pass, BL-42).
