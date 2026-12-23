---
id: BL-57
title: "About: an engine author's own full stop before a comma (\"The LCZero Authors., which\")"
type: bug
status: done
priority: low
---

# BL-57 About: an engine author's own full stop before a comma

Found in BL-06's live run (2026-12-23, scenario 1): Lc0 says `id author The LCZero Authors.`, and Settings' About
reads "The robot now plays Lc0 v0.32.1 by The LCZero Authors., which you added."

- Where: `ChessGui/ChessGui/qml/SettingsPage.qml` (About's engine line, `" by " + Engines.author + ", which you
  added."`); the Engines dialog's "· by The LCZero Authors." reads fine.
- Fix idea: drop a trailing full stop from the author where a sentence goes on after it (or in `EngineList` when
  the check reads it, for every place).

## Resolution

### 2026-12-23 — fixed (branch: bugs/enginesDialogAbout_231226)

- Cause: About's sentence put the engine's `id author` as it is before ", which you added."; Lc0's ends with a full stop.
- Fix: `SettingsPage`'s About line (`aboutEngines`) trims the author and drops its trailing full stops there only; the Engines dialog and the stored author (`EngineList`, the games' `RobotEngine`, which match engines by it) keep it as the engine sends it.
- Tests: FakeUci's new `FAKEUCI_AUTHOR`; `tst_engines` test 2 gives the Lc0 copy "The LCZero Authors." and checks About reads "… by The LCZero Authors, which you added."; it fails without the fix.
