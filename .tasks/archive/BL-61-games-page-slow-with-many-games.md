---
id: BL-61
title: "The Games page freezes the window with many kept games"
type: bug
status: done
priority: medium
---

# BL-61 The Games page freezes the window with many kept games

The owner, 2026-12-24: with 40+ kept games the Games page hangs a Debug build for over 2 seconds as it opens.

## Resolution

### 2026-12-24 (branch: features/gamesPage_241226)

- **Cause:** a `Repeater` made every game's card at once, also those far below the window. A card was about 220 items: its
  `BoardPreview` had three for each of the 64 squares (square, last-move tint, image), and each card had a menu of its own.
  45 games: 10,048 items. Back to "All" from another filter made them all again.
- **Not the cause:** the files. They are read when the profile loads, not when the page opens (BL-30 is about that).
- **Fix:** the page is a `ListView` of rows of cards, so only those in and near the view are made; `BoardPreview` has an item
  for the light squares and one for each dark square, marked square and piece; one menu for all cards. The Continue list and
  the Online page use the lighter preview too.

| 45 games, offscreen, page opened | Before | After |
|---|---|---|
| Debug | 3540-4440 ms | 740-880 ms |
| Release | 240-300 ms | 50-75 ms |
| Debug, back to "All" | 3370-5200 ms | 44-52 ms |
| Items | 10,048 | 1,262 |

- **Checked:** all UI test files (Release), `tst_games` in Debug too: 0 failed. `tst_games` test 11 is new: few cards made with
  50+ games, the last one made when scrolled to, a deleted game leaves the page where it was, a narrow window opens at its top.
- **Left as it is:** changing the filter within the instant a row is made ahead logs Qt's `DelegateModel::cancel: index out range`:
  seen in a test, harmless.
