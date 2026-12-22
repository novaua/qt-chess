---
id: BL-57
title: "About: an engine author's own full stop before a comma (\"The LCZero Authors., which\")"
type: bug
status: open
priority: low
---

# BL-57 About: an engine author's own full stop before a comma

Found in BL-06's live run (2026-12-23, scenario 1): Lc0 says `id author The LCZero Authors.`, and Settings' About
reads "The robot now plays Lc0 v0.32.1 by The LCZero Authors., which you added."

- Where: `ChessGui/ChessGui/qml/SettingsPage.qml` (About's engine line, `" by " + Engines.author + ", which you
  added."`); the Engines dialog's "· by The LCZero Authors." reads fine.
- Fix idea: drop a trailing full stop from the author where a sentence goes on after it (or in `EngineList` when
  the check reads it, for every place).
