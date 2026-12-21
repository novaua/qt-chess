---
id: BL-48
title: "Claim victory is offered a few seconds before Lichess takes it"
type: bug
status: open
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
