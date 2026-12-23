---
id: BL-60
title: "ChessGuiTests crashed once as the first robot game started"
type: bug
status: open
priority: medium
---

# BL-60 ChessGuiTests crashed once as the first robot game started

Seen once, 2026-12-24, on `features/robotCharacters_241226` (BL-54 step 2, Release): `ChessGuiTests.exe` crashed in
`tst_analysis`, `test_1_analyseFromTheResultCard`. The last line of its output is `Cpp Game restarted!`, so it was
during or just after the start of the first game against the robot. The cause is not known.

- How it ran: four `Run-UiTests.ps1` at once (each with its own `-OutDir`), the first run after a build.
- No crash dump was in `%LOCALAPPDATA%\CrashDumps` and no "Application Error" event was found, so there is no stack.
- Not seen again: `tst_analysis` 8 more times (two at once), its first test 5 times with an emptied QML cache (once
  alone, four at once), and once more in full after a rebuild with three other files beside it.
- Not known: whether BL-54 step 2 brought it (it changed how a robot game starts) or it was there before; `develop`
  was not run the same way.

Next: get a stack (dumps for `ChessGuiTests.exe`), or run the same start many times, on `develop` too.
