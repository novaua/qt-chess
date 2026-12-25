---
id: BL-68
title: "The Christmas look comes by itself in the season"
type: task
status: done
priority: high
---

# BL-68 The Christmas look comes by itself in the season

Without it nobody sees Christmas without looking for it. The spec: [`docs/design/SeasonThemes.md`](../../docs/design/SeasonThemes.md), **T5**. Needs BL-67.

Decided by the owner (2026-12-25): a fourth choice in "Look", **Automatic, the default**: Christmas from 1 December to 14 January,
both days included, by the computer's own date; Classic otherwise. No server is needed.

- The default is for existing players too: in the season they see Christmas until they choose Classic (the owner, 2026-12-25).
- The date is taken at the start and when the day changes. Scenes and tests can set it.
- Tests and screenshots must not change with the calendar: they fix the look or the date.

**Done when:** a fresh profile is on Automatic; 30 November is Classic, 1 December and 14 January are Christmas, 15 January is
Classic; a look chosen by hand is never changed.

## Resolution

### 2026-12-26 — done (branch: features/christmasBySeason_261226)

- "Automatic" is the first choice of the row "Look" and the default. `Theme.christmasSeason`: 1 December to 14 January by the
  computer's date, read at the start and each minute while Automatic is chosen, so also after midnight or a sleep.
- The date comes from `Theme.clock`. The UI tests' driver sets it to 1 June; scenes set the look, as before.
- Checked: `tst_looks` test 6 (30 November, 1 and 31 December, 1, 14 and 15 January, July; midnight while the app runs; a look
  chosen by hand; high contrast); every UI test file (Release); the app on a fresh profile with the real date, 26 December: Christmas.
