---
id: BL-44
title: "tst_lichess test 22 (rating change) fails in a local Release run"
type: bug
status: done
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

## Resolution

### 2026-12-01 — fixed in the test (branch: features/li18ServerTraits_301126, PR #272)

- **Seen again** on GitHub (Debug), in the push run of PR #272; its pull-request run of the same commit passed.
- **Cause:** test 21 (`resignRefused`) ends with the second "Leave the game?" → Resign and waits only for Home,
  not for the dialog: `LeaveOnlineDialog`, a modal popup, was still fading out (visible, opacity 0.12) when test
  22 clicked Accept on the challenge bar, and its modal overlay took the click. No `/accept` was sent, so the
  game page never came. Found by logging what lay under the click: the bar and its button were on top of the
  window's items, the button never `pressed`, and the overlay held the closing dialog. Not the app's: a player
  can't click within the fade of the dialog they just answered.
- **Fix:** test 21 ends with `app.waitClosed(dialog)`, as it does after its first resign.
- **Checked:** `tst_lichess` in Release three times and in Debug once: 25/25 each (it failed every Release run before).
