---
id: BL-72
title: "OnlyADownloadsFolderIsRemoved fails sometimes"
type: bug
status: open
priority: low
---

# BL-72 OnlyADownloadsFolderIsRemoved fails sometimes

Found on 2026-12-26 while testing LI-29, which touches none of this code (`engineinstaller`, `EngineDownloadTest.cpp`, FakeUci).

- `ChessQtTests`' `EngineInstallerTest::OnlyADownloadsFolderIsRemoved` (Release) passed in one full run and failed in the next; run
  alone 12 times it failed 5 times. A failed run takes 1 to 2 s, a passed one 0.2 to 0.7 s.
- It says only "Assert failed", at `EngineDownloadTest.cpp` line 572: the check, with the engine running, that
  `removeDownload(folder)` was refused and its files are still there. The line of a Release build may be one off, so which of the two
  asserts (571 or 572) it is isn't known.
- The cause isn't known. If `removeDownload` did take the folder of a running engine, the app has the bug too, not only the test; if the
  test's engine had ended by itself before the call, only the test has.

Next: give both asserts a message, log `running.state()` before the call, and run it some 20 times.
