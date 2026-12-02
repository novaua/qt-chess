---
id: LI-25
title: "The board changes size when a takeback question shows"
type: bug
status: open
priority: medium
---

# LI-25 The board changes size when a takeback question shows

Found 2026-12-01, in the rookrelay acceptance test (ChessPpServer M2-06, scenario 8), game `gylZUmQa` on
`http://u-mac-10.local`, Release build at `ae37e92`.

**What happens:** in an online game, when the opponent asks for a takeback, the board changes size while the
question (Accept / Decline) is shown, and again when it goes. The takeback itself works (the log shows
`move list replaced; ours: "e2e4 e7e5 b1c3" | Lichess: "e2e4 e7e5"`).

**Cause (guess):** the question bar takes its height from the board's column instead of a place reserved for it
(or an overlay). Probably the same for a draw offer: check both, on Lichess too.

**Wanted:** the board keeps its size; the question takes a fixed place or lies over something that can be covered.

**How to see it:** play a rookrelay game against the web site, make two moves, press Takeback on the web page.
