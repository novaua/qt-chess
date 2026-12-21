---
id: LI-35
title: "Quick pairing on Viger Chess: a rated game turned casual isn't taken as the seek's"
type: bug
status: done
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

## Resolution

### 2026-12-22 — fixed (branch: bugs/ratedTurnedCasual_221226)
- **Cause:** `OnlineClient::seekMatches` wanted the game's `rated` equal to the seek's, so a rated seek's game that
  Viger Chess made casual (`"rated":false`, `"casualReason":"pairLimit"`) was not taken: from the `gameStart` nor
  from Your games, and the seek would have ended "No opponent was found" while the game had started.
- **Fix:** a rated seek takes a casual game too; a casual seek still never takes a rated one (no server makes a
  casual seek's game rated). It doesn't rely on `casualReason` being in the `gameStart` or Your games (not known:
  the logs cut Viger Chess's lines short). `parseRematchInfo` keeps gameFull's `casualReason`
  (`RematchInfo::casualReason`), and `seekAgain()` after such a game is rated again, as the player asked.
- **Tests:** `LichessSeekTest.cpp`: new `RatedSeek_GameMadeCasual_TakenAndSeekAgainRated` (the gameStart, Your
  games, the seek again rated) and `CasualSeek_RatedGame_NotTaken`; `OtherGamesStart_NotTaken` and
  `Fallback_OnlyTheSeeksKindOfGame_Quietly` no longer expect a rated seek to refuse a casual game. ChessQtTests'
  Lichess, Rookrelay and OnlineHub tests: 203 of 203 passed; UI tests (Debug): 19 files, 0 failed.
- Not tried on the real server (it takes 10 rated games between the same two players).
