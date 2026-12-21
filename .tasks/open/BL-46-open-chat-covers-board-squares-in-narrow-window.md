---
id: BL-46
title: "The open chat covers board squares in a narrow window and takes their clicks"
type: bug
status: open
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
