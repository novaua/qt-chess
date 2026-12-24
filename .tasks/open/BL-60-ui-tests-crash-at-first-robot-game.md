---
id: BL-60
title: "ChessGuiTests crashed once as the first game started"
type: bug
status: in_progress
priority: medium
---

# BL-60 ChessGuiTests crashed once as the first game started

Seen once, 2026-12-24, on `features/robotCharacters_241226` (BL-54 step 2, Release): `ChessGuiTests.exe` crashed in
`tst_analysis`, `test_1_analyseFromTheResultCard`. The last line of its output is `Cpp Game restarted!`, so it was
during or just after the start of the first game. The cause is not known. (Corrected: a two-player game, not one
against the robot: no robot runs in this test.)

- How it ran: four `Run-UiTests.ps1` at once (each with its own `-OutDir`), the first run after a build.
- No crash dump was in `%LOCALAPPDATA%\CrashDumps` and no "Application Error" event was found, so there is no stack.
- Not seen again: `tst_analysis` 8 more times (two at once), its first test 5 times with an emptied QML cache (once
  alone, four at once), and once more in full after a rebuild with three other files beside it.
- Not known: whether BL-54 step 2 brought it (it changed how a robot game starts) or it was there before; `develop`
  was not run the same way.

Next: get a stack (dumps for `ChessGuiTests.exe`), or run the same start many times, on `develop` too.

## Resolution

### 2026-12-24 — a crash leaves its stack (branch: bugs/uiTestsCrash_241226)

The crash didn't come back and its cause is still not known. What is known now:
- **When:** the crashed run's log ends after `Cpp Game restarted!` and has no `[Timing] two players` line, which comes
  at the page's first frame, usually within 150 ms: so while the game page was made or first drawn. The engine check
  had already ended.
- **Why there was no stack:** Qt Test's own crash handler prints it to stderr and ends the process, so Windows makes no
  dump and no event. The background job that ran the tests kept only the first line of it.
- **Not brought back** by `test_1` alone, 259 starts with the build of BL-54 step 3: 119 (14 at once), 56 (8 at once,
  each round on one new empty QML cache), 84 (12 at once, on a QML cache made stale, as after a build).
- `ChessGui.exe`'s two dumps of 2026-12-23 are another crash: both at one same address, in a run where the scenes failed.

Done, so the next occurrence names the place:
- `Run-UiTests.ps1` keeps a failed file's stderr (`<file>.stderr.txt`) and prints it: the crashed thread's stack.
- `CrashDump` (ChessGuiTests) writes `<file>.dmp`, every thread's stack, before Qt's handler runs. On GitHub both are in the
  artifact `ui-test-results`.

Checked: a crash forced from outside (a thread started at a bad address), through the script in PowerShell 7 and 5.1:
the report printed, the dump there with the exception in it. All 21 UI test files, four runs at once: 0 failed.

Left: the next occurrence's `.stderr.txt` and `.dmp` (copy that build's exe and pdb before building again).
