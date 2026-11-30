---
id: BL-44
title: "tst_lichess test 22 (rating change) fails in a local Release run"
type: bug
status: open
priority: medium
---

# BL-44 tst_lichess test 22 (rating change) fails in a local Release run

Found on the way (BL-43, 2026-11-29): `scripts\Run-UiTests.ps1 -Build -Name tst_lichess` fails
`test_22_ratingChange` every time on the owner's PC, also on `develop` as of `83948f8` (LI-20, #269), with
nothing of BL-43 in it; GitHub's run of the same commit (Debug) passed.

- **Where:** `ChessGuiTests/qml/tst_lichess.qml` `test_22_ratingChange`, at `app.waitForPage("game", 10000)` after
  `app.click("challengeAcceptButton")`: "page game (on home)".
- **Seen:** the failure picture (`test-results\ui\Lichess-test_22_ratingChange.png`) shows Home with the challenge
  bar still up ("Ranked (1700) challenges you · 10+5 · **Casual** · You play Black", Accept / Decline / Hide) and a
  red "Resign failed: This game can't be resigned" message left over from an earlier test. The click on Accept
  did nothing. The bar says Casual, though the test makes the game rated (`FakeLichess.setRatingChange` after
  `challenge`).
- **Guess (not checked):** the click comes while the bar is still being replaced or moved (the earlier test's
  message, the transition), as in #269's `waitForPage` fix; or the earlier test leaves state behind (the
  refused resign). Start by running the test alone (`-Function test_22_ratingChange` needs the earlier ones) and
  in Debug.
