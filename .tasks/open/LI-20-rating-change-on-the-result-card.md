---
id: LI-20
title: "The rating change on a rated Lichess game's result card"
type: task
status: open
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
