---
id: BL-49
title: "tst_analysis failed once in a full UI test run, passes alone"
type: bug
status: open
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
