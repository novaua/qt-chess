---
id: BL-69
title: "Christmas: a ribbon along the top edge, and snow"
type: task
status: open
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
