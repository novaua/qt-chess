---
id: BL-56
title: "Engines dialog: the Found rows can be out of view after a find"
type: bug
status: done
priority: low
---

# BL-56 Engines dialog: the Found rows can be out of view after a find

Found in BL-06's live run (2026-12-23, scenario 10): with two engines listed and three found, the dialog's list
was 470 px in a 420 px scroll area, and the found Lc0 row was below it. Only "Found 3 engines." beside the buttons
says that anything was found; the rows themselves need a scroll that nothing points to.

- Where: `ChessGui/ChessGui/qml/EnginesDialog.qml` (the `ScrollView` of the engines and the Found section, at most
  420 px high).
- How to see it: add an engine, then Look in a folder that holds two or three known engines.
- Fix idea: when a find ends with engines found, scroll the list to the Found title (or show Found above the
  engines while it has rows).

## Resolution

### 2026-12-23 — fixed (branch: bugs/enginesDialogAbout_231226)

- Cause: the Found section comes after the engines in the list's `ScrollView` (at most 420 px high), and nothing scrolled it when a find ended, so found rows could lie below the view.
- Fix: `EnginesDialog` handles `Engines.findFinished`: with engines found, a `Binding` holds the list's `contentY` at the Found title (or as far as the list goes) for a second, then lets go; a scroll of the player's ends it sooner. One assignment wasn't enough: the new rows are placed over the next polishes (`ensurePolished()` passed alone, failed in the full run).
- Tests: `tst_engines` test 2c: two engines listed, three found (FakeUci copies `berserk`, `ethereal`, `igel`): the list overflows, is scrolled and the Found title is in view; it fails without the fix. `tst_engines` passes five runs in a row, and in the full `-Screens` run.
