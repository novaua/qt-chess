---
id: BL-46
title: "The open chat covers board squares in a narrow window and takes their clicks"
type: bug
status: done
priority: low
---

# BL-46 The open chat covers board squares in a narrow window and takes their clicks

Found on the way in LI-08's live check (2026-12-21, real lichess.org, window 640x560): with the chat open the panel
(340x420) lies over the board's lower right; a click on g1 selected nothing (the panel took it, `SelectedSquare` -1),
a click on a2 selected the pawn. In a wide window the panel is clear of the board. The chat's button never covers a
square (its strip is reserved); only the open panel does.

Options for the owner: leave it (Esc or the close button first, as lichess.org's mobile layout does); make the panel
narrower or shorter in a narrow window; or put it over the moves sheet instead of the board. See `GamePage.qml`
(`chatPopup`), `tst_chatWindow` (it checks the button only).

## Resolution

### 2026-12-21 — closed (branch: bugs/chatCoversBoard_211226)
The open panel is a panel in the page, not a Popup, so that the board stays playable; in a narrow window it lay over squares and took a click on one without a word. Fix, `GamePage.qml`: `chatCoversBoard` (the open panel meets the squares) shows `chatDismiss`, a `MouseArea` under the panel, so a click anywhere else closes the chat, as the moves sheet's scrim does; clear of the squares (a wide window) nothing is caught. The owner's other options (a narrower panel, over the moves sheet) not taken. Test: `tst_chatWindow` `test_07b` (640x560: the panel over the squares, a click on g1 closes it; 1400x900: clear, no catcher). All 19 UI test files pass (Release).
