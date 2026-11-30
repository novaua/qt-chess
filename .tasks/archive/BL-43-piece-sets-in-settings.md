---
id: BL-43
title: "Piece sets: choose the pieces in Settings"
type: task
status: done
priority: medium
---

# BL-43 Piece sets: choose the pieces in Settings

The owner (2026-11-29): the player picks the look of the pieces in Settings, with a visual preview of each set.

- **Classic** (the default): today's 12 PNGs in `pics/white/` and `pics/black/`.
- **Solstice** and **Obsidian**: two SVG sets, placeholders for now (may be redrawn later). Their sources were
  in `docs/temp/` (not committed): the Obsidian files had no pieces drawn in them at all (an empty group with a
  stray `<`, invalid XML), redrawn from their lineup picture; the Solstice ones float above their base, fill
  open lines in gold (the knight's mane), are clipped at the bottom edge and colour through CSS and
  `currentColor`, which Qt's SVG renderer supports only in part.

Wanted:
- `scripts/make_pieces.py` writes both SVG sets (fixed) as `pics/pieces/<set>/{w,b}{K,Q,R,B,N,P}.svg`.
- `Theme.piece(key, set)` picks the set (`AppSettings.pieceSet`, "classic" by default); every place a piece is
  drawn follows it at once (the board, the promotion choices, previews, the captured strip, the move list).
- Settings → Appearance: "Pieces" with a tile per set (its black and white pieces on squares, its name).
- Screenshot scenes and a UI test.

## Resolution

### 2026-11-29 — done (branch: features/pieceSets_291126)
- `scripts/make_pieces.py` writes both SVG sets, FEN-named, colours as attributes (no CSS, no `currentColor`),
  320 px: Obsidian redrawn from its lineup picture; Solstice from its drawings with the faults fixed (bodies down
  to the base, the knight's mane and the king's bars gold lines, not filled shapes, the cross on the crown, the
  queen's gems on her crown's points, the rook's lowest line inside it, the base lifted off the edge).
- `Theme.pieceSets` and `Theme.piece(key, set)` (an unknown id draws Classic); `AppSettings.pieceSet`;
  `PawnPromotionOptions` uses `Theme.piece`; `PieceSetPicker` (tiles: Black's and White's six pieces on the
  board's squares, the name; one Tab stop, arrow keys) under Settings → Appearance → Pieces.
- Scenes `pieces` (also `@640x560`), `game-solstice`, `game-obsidian`; every other scene sets Classic.
- Checked: the 24 files rendered by Qt's own SVG renderer; new `tst_pieceSets` (6 passed: every tile's 12 pieces
  load, Obsidian on the board and in the promotion choices, back to Classic); all UI test files pass but
  `tst_lichess` test 22, which fails on `develop` too (BL-44); 15 piece scenes offscreen identical to `develop`'s
  but `settings` (the new row).

### 2026-11-29 — Solstice replaced by Chessnut (branch: features/pieceSets_291126)
- The owner: Solstice doesn't look good; Chessnut instead (from `docs/temp/chessnut`, not committed): Alexis
  Luengas's set as lichess.org has it, Apache 2.0 (lichess's COPYING.md). Files as they were, only
  `width`/`height` 320 added (without them Qt decodes the 800 px viewBox: 2.5 MB each); its `LICENSE.txt` beside
  them, copied into the installer's `licenses\` by `release.yml` and `Build-Installer.ps1`; About credits it.
- `make_pieces.py` draws only Obsidian now; scene `game-solstice` is `game-chessnut`.
- Checked: `tst_pieceSets` (6 passed), the `pieces`, `game-chessnut` (also `@1400x900`, `-dark`) and `about` scenes.
- The owner: `scripts/make_pieces.py` deleted (only the placeholder Obsidian used it); its SVGs stay as files.
