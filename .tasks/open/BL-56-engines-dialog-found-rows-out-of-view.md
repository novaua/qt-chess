---
id: BL-56
title: "Engines dialog: the Found rows can be out of view after a find"
type: bug
status: open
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
