---
id: BL-48
title: "Claim victory is offered a few seconds before Lichess takes it"
type: bug
status: done
priority: low
---

# BL-48 Claim victory is offered a few seconds before Lichess takes it

Found in the live run of TSK-04 (2026-12-21, two test accounts on the real lichess.org, the same in every run).

**What happens:** the opponent's game stream is closed with the opponent to move. `opponentGone` reaches the app
13–18 s later with `claimWinInSeconds` ~112, repeated every 5 s counting down (…, 11, 6, 1, 0, 0, …). The app counts
down by its own timer (`ClaimWin`) and enables **Claim victory** when it reaches 0 (~127 s after the opponent left).
A claim sent at once got `You cannot claim victory in this game` ("Claim victory failed: …" on the page); the same
claim 5 s later ended the game ("<opponent> left the game", a win).

**Where:** `ChessGui/ChessGui/claimwin.cpp` (the local countdown, `canClaim()`), `OnlineClient::claimVictory`.
The opponent was to move, so lila's "not the opponent's turn" refusal (`ClaimWin`'s comment) isn't the cause.

**To decide:** keep the button off until the stream's own `claimWinInSeconds` says 0 (not the local count), or
send the claim again once after a refusal like this, or tell the player to try again in a few seconds.

**To see it:** a Lichess game, both sides moved, the opponent to move and its game stream closed (a script with the
Board API), wait until the bar's countdown ends, click Claim victory at once.

## Resolution

### 2026-12-21 — done (branch: bugs/claimWinStreamCountdown_211226)

- **Cause:** `ClaimWin` counted Lichess's `claimWinInSeconds` down by its own timer and enabled the claim at its
  own 0; lichess.org's own count ends a few seconds later (its stream repeats the number only every ~5 s), and a
  claim before that is refused ("You cannot claim victory in this game").
- **Fix:** the first option. The count here stops at 1 until the stream itself says 0, so **Claim victory** comes
  on when Lichess will take it. A server that says nothing more is not waited for: after 10 s at 1 the count
  goes to 0 anyway (`ClaimWin::kSilentHold`).
- **Tests:** `ClaimWinTest` (`CountdownThenClaim` changed; `WaitsForTheServersZero`, `QuietServerEndsTheCountAnyway`
  new); ChessQtTests' ClaimWin, Lichess, rookrelay and OnlineHub tests (208) and the UI tests pass (`tst_analysis` failed
  once in the full run and passed alone: BL-49, filed). Not seen
  again on the real lichess.org (it needs the live harness).

### 2026-12-21 — the live run on lichess.org (branch: docs/bl48LiveRun_211226)

- The live harness (two test accounts, the app's UI-test window against the real lichess.org, B played by a
  script): B's challenge, both sides moved, B's game stream closed with B to move. `opponentGone` came 16 s later
  (`claimWinInSeconds` 110); the count stood at 1 at 124 s and **Claim victory** came on at 127 s, after 2.7 s at 1:
  the stream's own 0, not the 10 s fallback. The claim sent at once ended the game ("… left the game", a win), the
  first try. No game left open on either account.
