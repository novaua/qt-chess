---
id: BL-51
title: "tst_rookrelay test 4c fails on GitHub: Lichess's list asked again while one is on its way"
type: bug
status: done
priority: low
---

# BL-51 tst_rookrelay test 4c fails on GitHub: Lichess's list asked again while one is on its way

Seen 2026-12-21 on GitHub (Debug build), twice: run 50881069195 (`develop` at `2fc80e7`, a docs-only commit) and run
50885160736 (PR #307); the same commit's other run passed. Locally (Release and Debug) it passes.

**What failed:** `test_4c_everyServersOnHome` (`tst_rookrelay.qml:211`): `Online.ongoingGames` had only rookrelay's
`rr21cont` after 3 s, not Lichess's `lc21cont`. Tests 4d and 5 then failed because 4c stopped half-way (a challenge
and a game left over).

**The cause (from the run's log):** the test links Lichess, which asks for its unfinished games
(`/api/account/playing`); then it adds a game on each fake server and calls `Online.refreshOngoingGames()`.
`OnlineHub::refreshOngoingGames` skips a client whose list is still loading (LI-21). On GitHub's slower Debug run,
Lichess's first request was still on its way, so the hub didn't ask again, and that request's answer had been made
before `lc21cont` was added: no Lichess request follows the refresh in the log, and its game comes only with test 5's
next refresh.

## Resolution

### 2026-12-21 — fixed (branch: bugs/rookrelayHomeRefresh_211226)

- **The fix (test only):** test 4c waits until no list is on its way (`Online.ongoingGamesLoading` false) before
  `Online.refreshOngoingGames()`. The other tests' refreshes call a client's own `refreshOngoingGames()`, which
  cancels the one on its way and asks again: not affected.
- **The app** is left as it is: a refresh asked while a list loads is dropped, and the next one (Home shown again,
  the Online page's refresh, a game's end) catches up. If a player ever sees a stale list for long, the hub could
  ask a loading client again instead of skipping it.
- **Tests:** `tst_rookrelay` locally: Release 4 runs, Debug 1 run, 11 of 11 each (it never failed locally; the fix is
  from the GitHub log). GitHub runs it on the PR.
