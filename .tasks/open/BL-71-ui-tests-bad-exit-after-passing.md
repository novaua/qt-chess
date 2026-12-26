---
id: BL-71
title: "ChessGuiTests ended badly once after its tests had passed"
type: bug
status: open
priority: low
---

# BL-71 ChessGuiTests ended badly once after its tests had passed

Seen once, on GitHub, 2026-12-25: the "Build Installer" run of #364 (run 51862576671, Debug) failed on `tst_restart-run1`,
"4 passed, 0 failed". The Tests runs of the same commit passed, so it is not that PR's change alone, if at all.

- The log is whole, up to "Finished testing": so it was on the way out, after the window had closed on a game against the
  robot (its last line is the engine trace "board not settled", in `UnknownTestFunc`).
- The exit code wasn't 0 (no QML error is in the log), but `Run-UiTests.ps1` didn't print it. `tst_restart-run1.stderr.txt` is
  empty and there is no `.dmp`: so perhaps not a crash that `CrashDump` sees (an `abort`, a fast-fail), or its filter was gone.
- Not brought back on the owner's PC (Debug, the same first run of the file): 264 runs, 6 and 16 at once, all ended with 0.
- Maybe the same as BL-60 (a crash as a game started, also once), maybe not: nothing links them so far.

Done (2026-12-26, branch bugs/snowTestOnGitHub_261226): the script now prints the code, "exit code … after its tests".

Next: at the next occurrence read that code, then look for it in the teardown (`AppServices`, `RobotSeat`, `EngineWorker`).
