---
id: LI-25
title: "The board changes size when a takeback question shows"
type: bug
status: done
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

## Resolution

### 2026-12-02 — fixed (branch: bugs/offerKeepsBoardSize_021226)

- **Cause:** an offer shows over the command bar (`CommandBarMessage`, taking no room) only when its whole text
  and Accept / Decline fit there; else it fell back to the window's InfoBar, and with the cards above and below
  the board the game page makes room for the InfoBars (`GamePage.infoBarsHeight` → `area.topInset`), so a
  height-bound board shrank. "<opponent> asks to take back a move" is about 80 px longer than the draw's text:
  it fell back at ordinary window widths, the draw only near the smallest window (the `draw-offer@640x560`
  scene showed it).
- **Fix:** `CommandBarMessage.shortText`: with buttons, a text that doesn't fit gives way to it ("Takeback?",
  "Draw?", "Rematch?"; the opponent left with Claim victory: "Opponent left"), the full text on hover, for
  screen readers and in Recent messages. Measured with `TextMetrics`, so the choice doesn't loop through the
  label. They fit the smallest window (640×560): the InfoBar is left for pages without a command bar.
- **Tests:** `FakeLichess.offerTakeback()` (the opponent's `wtakeback` / `btakeback`; yes takes back to its
  turn). `tst_lichess` `test_05b_offersKeepTheBoardSize`: in the smallest window a takeback and a draw offer
  show their short text over the command bar, the full one in Recent messages, the board's size unchanged.
  Every UI test file passed (16, Release). The offscreen scenes against develop's taken just before: 134 of 141
  identical, the 3 meant to change (`draw-offer`, `opponent-left-claim`, `messages` at 640×560: the short text
  over the command bar, the board at its full size).

### 2026-12-02 — review fixes (branch: bugs/reviewFixesLi24to26_021226)

- The opponent left: the narrow bar's short text keeps the countdown ("Opponent left · 12 s", "· your move"), and a
  short text that fits whole now also takes the place of a message without buttons that would be cut short.
- `FakeLichess`: a takeback's yes with no move removes nothing. `tst_lichess` puts the window's size back in
  `cleanup()` (a failed test_05b left later tests in the smallest window) and waits for the layout before comparing.
