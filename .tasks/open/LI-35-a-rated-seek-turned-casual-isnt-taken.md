---
id: LI-35
title: "Quick pairing on Viger Chess: a rated game turned casual isn't taken as the seek's"
type: bug
status: open
priority: medium
---

# LI-35 Quick pairing on Viger Chess: a rated game turned casual isn't taken as the seek's

Found 2026-12-21 while checking the update doc (`docs/rookrelay/chesspp-update-211226.md`, section 4, "Rated turned casual") against the code; not
seen yet.

**What the server does:** after 10 rated games between the same two players in 24 hours (a setting), the next one is
casual: `gameFull` has `"rated":false` and `"casualReason":"pairLimit"`. Lichess never does this.

**Where it breaks:** `OnlineClient::seekMatches` (`OnlineCore/OnlineClient.cpp:1108-1122`) takes a starting game
for our seek's only when its `rated`, when the event has one, equals the seek's (`isSeekGame`, and the ongoing
list at `:1080`). A rated quick pairing that the server turned casual would not be taken as ours: likely the seek
keeps waiting while the game has started (not tried).

**To do:** see what the event stream's `gameStart` and the ongoing list carry for such a game (`rated`,
`casualReason`); take a casual game for a rated seek when the server says why (`casualReason`), or drop the
`rated` check if nothing else needs it. A `FakeRookrelay` case in `tst_rookrelay` or `RookrelayTest`.

Related: LI-09 (quick pairing), LI-18.
