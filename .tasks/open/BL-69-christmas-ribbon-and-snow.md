---
id: BL-69
title: "Christmas: a ribbon along the top edge, and snow"
type: task
status: in_progress
priority: medium
---

# BL-69 Christmas: a ribbon along the top edge, and snow

Only in the Christmas look. The spec, with the sizes, colours and times: [`docs/design/SeasonThemes.md`](../../docs/design/SeasonThemes.md), **T3 and T4**. Needs BL-67; may follow the release's
first two (BL-67, BL-68). Two PRs, the ribbon first.

1. **The ribbon (T3):** 3 px along the top edge of the window's content, over every page; it takes no room and no clicks.
2. **Snow (T4):** 32 flakes behind the page, never over cards, buttons or the board. The pages that paint `Theme.windowBg` as their
   background (Continue, Game, Games, Online, Profile, Settings) take a new token, `Theme.pageBg`.

**Done when:** buttons under the ribbon can be clicked up to the edge; with Reduce animations there is no snow at all (not still
snow), with high contrast neither ribbon nor snow; a minimised or hidden window uses no processor time for it; none in scenes.

**Check:** the page transitions once with the see-through pages; the processor's load once, in a game against the computer.

## Resolution

### 2026-12-26 — the ribbon (branch: features/christmasRibbon_261226)

- `Ribbon.qml`, one in the window over the pages and the messages: red, gold, the accent, gold, every 77 px; the red and the gold
  are `Theme.ribbonRed` and `ribbonGold`. Not in high contrast (the look is Classic then). It is also in the Christmas scenes: it
  stands still ("none in scenes" is the snow's).
- Checked: `tst_looks` test 5a (only at Christmas, 3 px over the full width, clicks at y 0 and 2 reach what lies under it, the
  colours on Settings, high contrast); every UI test file (Release); the scenes `home`, `game`, `settings` light and `game` dark.
- Left: the snow (T4), with `Theme.pageBg`.
