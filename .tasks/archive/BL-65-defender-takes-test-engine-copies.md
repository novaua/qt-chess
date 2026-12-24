---
id: BL-65
title: "Windows Defender takes the tests' engine copies for a trojan"
type: bug
status: done
priority: medium
---

# BL-65 Windows Defender takes the tests' engine copies for a trojan

Found with BL-52 step 3 (2026-12-24): Defender quarantined the Debug `FakeUci.exe`, then a copy of it that a UI test had made in
`%TEMP%` as `other.exe` (`Trojan:Win32/Bearfoos.A!ml`: a guess by its machine learning, not a known virus). Tests with such an
engine then failed: "failed to start stockfish", "It didn't start".

## Resolution

### 2026-12-24 — copies keep their name and stay beside the tests (branch: bugs/testEngineCopies_241226)
- A copy is always `FakeUci.exe` (the owner: don't rename it), in a folder of its own under `x64\<Configuration>\test-data`, deleted
  after the run: `TestSetup`, `Run-UiTests.ps1`, `FakeUciRun`. An engine added from one has the id `fakeuci-<n>`.
- Tests of the search by file name use empty files; those that then run what was found add `fakeuci*` to the known names
  (`EngineSearch::setExtraNames`, the tests' only).
- The owner excluded `E:\projects\qt-chess\x64` in Defender. Another PC needs its own exclusion if Defender does the same there.
- Tests, Release and Debug: ChessTests 180/180, ChessQtTests 541/541, all 23 UI test files. Defender reported nothing. Whether the
  change alone, without the exclusion, would do wasn't tried.
