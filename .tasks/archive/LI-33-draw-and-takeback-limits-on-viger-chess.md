---
id: LI-33
title: "Draw and takeback limits on Viger Chess (optional)"
type: task
status: done
priority: low
---

# LI-33 Draw and takeback limits on Viger Chess (optional)

The update doc's U7 (`docs/rookrelay/chesspp-update-211226.md`). Without it the server's refusal is shown, which is correct, only less smooth.

- **Draw:** a side may offer once both have moved, and again 20 half-moves after its last offer. Chess++ waits one
  more (`chessconnector.cpp:1375-1381`), but `_drawOfferPly` is forgotten on a rejoin, and then the server refuses
  ("You have already offered a draw. You can offer again in 7 moves."). A `gameState`'s `wdrawFrom` / `bdrawFrom`
  (there only while that side may not offer): the half-moves that must have been played first.
- **Takeback:** one request per own move; `wtakebackUsed` / `btakebackUsed` (`true`) say a second would be refused.

Both fields are Viger Chess's only; Lichess sends neither, so its behaviour stays.

## Resolution

### 2026-12-23 — done (branch: features/drawTakebackLimits_231226)
- `OnlineClient::offerLimits(drawFromPly, takebackUsed)`: our side's `wdrawFrom` / `bdrawFrom` and `wtakebackUsed` /
  `btakebackUsed`, from gameFull (a rejoin) and every state of a game going on.
- `ChessConnector.CanOfferDraw` also waits for the server's ply; the new `TakebackUsed` disables the takeback button, and
  Ctrl+Z sends nothing then. On Lichess, which sends neither field, nothing changes.
- Tests: 499 Qt tests (new: `OfferLimits_OurSidesFromTheStates`), 170 ChessCore tests and every UI test file pass (new:
  `tst_rookrelay` `test_4b2_drawAndTakebackLimits`). Against the fake server only, not the real Viger Chess one.
