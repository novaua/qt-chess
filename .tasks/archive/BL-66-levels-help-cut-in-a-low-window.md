---
id: BL-66
title: "The levels help loses its last text in a low window"
type: bug
status: done
priority: low
---

# BL-66 The levels help loses its last text in a low window

Found 2026-12-24 in BL-64's review. At 640 x 560, the smallest window, "Computer levels" shows the five levels and Done, but
not the text under them ("Levels 1–2 pick at random…", and with another engine that its games aren't rated), nor any sign
that something is missing.

- Cause: `LevelsHelpDialog.qml` is a plain `ColumnLayout` with no scrolling, higher than the window.
- Fix: scroll as `ComputerGameDialog` does (`ScrollView` body, the height limited to the window's).
- To see it: `scripts\Take-Screenshot.ps1 -Scene 'levels@640x560'` (not among the sized scenes yet: add it).

## Resolution

### 2026-12-24 — fixed (branch: features/setupDialogs_241226)

- The levels help scrolls (`levelsHelpBody`) and stays inside the window, as the setup dialogs do. `levels@640x560` is in `-Scene all`.
- Checked: `tst_characters` `test_01c` (the last text can be scrolled into view at the smallest size, Esc goes back to the setup).
