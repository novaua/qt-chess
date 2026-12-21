---
id: BL-49
title: "tst_analysis failed once in a full UI test run, passes alone"
type: bug
status: done
priority: low
---

# BL-49 tst_analysis failed once in a full UI test run, passes alone

Found on the way in BL-48 (2026-12-21, `scripts\Run-UiTests.ps1 -Build`, Release, the owner's PC): `tst_analysis`
failed 6 of 8 (43 s instead of the usual 15 s); every other file passed. Run again alone
(`-Name tst_analysis`) it passed 8 of 8. BL-48 touched only `ClaimWin` (an online game's claim), nothing the
analysis uses.

**What failed first:** `test_1_analyseFromTheResultCard`: `'analyseResultButton visible and enabled' returned
FALSE` (`AppDriver.qml(113)`). The picture (`test-results\ui\Analysis-test_1_analyseFromTheResultCard.png`, local)
shows the result card after the checkmate with Rematch, New game and Review moves only, and the moves panel's
**Analyse game** greyed out. The other five failed after it, each at its first `page home` / `page library` wait
(the window was left on the game page).

**Where to look:** `GamePage.qml`'s `canAnalyse: ChessConnector.CanAnalyse && AppInfo.engineFound`: either the
game wasn't kept yet when the test looked (`CanAnalyse`: a kept game), or the engine check (FakeUci) hadn't
answered: a slow machine at that moment (the run took three times as long). The test's wait may need to be longer,
or to wait for what the button waits for.

**To see it:** not seen again; run the whole suite a few times, or `tst_analysis` with the machine busy.

## Resolution

### 2026-12-21 — fixed (branch: bugs/analysisTestWait_211226)

- **The cause, as far as can be told:** the test had checked `ChessConnector.CanAnalyse` just before (true), so the
  greyed buttons were `AppInfo.engineFound` false: the engine check started with the app hadn't found FakeUci by
  the time of the click. `tst_analysis` is the first file of a full run (names in order), so it meets the machine at
  its busiest; the check waited 5 s for `uciok` counted from *before* `QProcess::start()`, so the time Windows took
  to start the process counted as the engine's silence, and a check that gave up said "missing" until the next game
  page. Not seen again: a fresh FakeUci build (its first start) passed 8 of 8 in 16 s.
- **The fix:** `AppInfo::probeNext` counts the 5 s from `QProcess::started` (for a user too: a slow first start of Stockfish,
  e.g. scanned by an antivirus after the install, no longer counts against it). `tst_analysis` test 1 waits up
  to 15 s for the check to be over before Analyse, then compares `engineState` with `"ok"`: a failure now says
  whether the check was slow or found nothing.
- **Tests:** `scripts\Run-UiTests.ps1 -Build` (Release): 19 files, 0 failed (`tst_noEngine` too: a missing engine
  is still "missing").
