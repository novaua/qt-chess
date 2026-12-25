---
id: BL-70
title: "Dialogs, menus and lists stay grey in the Icy and Christmas looks"
type: bug
status: done
priority: high
---

# BL-70 Dialogs, menus and lists stay grey in the Icy and Christmas looks

Found by the owner in BL-67's look (2026-12-25): the dialogs, as "Play vs computer", stay grey while the rest of the app is green.
The menus and the open drop-down lists do too.

## Resolution

### 2026-12-26 — fixed (branch: bugs/dialogsFollowLook_251226)

- Cause: the FluentWinUI3 style paints a dialog from `palette.window`, which didn't follow the look, and a menu's and a list's
  surface with a picture, which no palette changes.
- Fix: `AppDialog` sets `palette.window` to `Theme.windowBg`. `AppMenu` and `AppComboBox`, used everywhere now, lay `PopupTint`
  (the look's card colour and stroke) over the picture. In Classic and high contrast the style's own surfaces show.
- Checked: 16 scenes with dialogs and menus, light and dark: Classic as `develop` taken just before (but for rounding, one step of
  255, and the day in one title); Christmas and Icy by eye, the open list in Christmas. every UI test file passes (Release;
  `tst_looks` test 5 is new).
- Left neutral: the tooltips and the text fields' right-click menu (Cut, Copy, Paste), which are the style's own.
