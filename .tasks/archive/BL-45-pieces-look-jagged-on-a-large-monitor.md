---
id: BL-45
title: "Pieces look jagged on a large monitor"
type: bug
status: done
priority: medium
---

# BL-45 Pieces look jagged on a large monitor

The owner (2026-11-30): on a large monitor the pieces on the board look angular, not smooth.

**Cause:** the board's piece `Image` (`ChessFigures.qml`), the dragged piece (`ChessBoard.qml`) and the
promotion choices (`PawnPromotionOptions.qml`) have no `sourceSize` and no `mipmap`. Each piece is decoded once at
a fixed size: the Classic PNGs at about 300 px, the SVG sets at their `width`/`height`, 320 px. The GPU then scales
that texture to the square every frame with bilinear filtering (2×2 samples). A piece of 100–150 px is that texture
shrunk 2–3×, and without mipmaps most of its pixels are skipped: the outlines alias into steps. A piece over about
320 physical px is stretched instead (soft, and the SVG sets lose their sharpness). `BoardPreview`,
`CapturedStrip` and `PieceSetPicker` already load their pieces at their size.

**How to see it:** a large window on a monitor at 100% scaling; compare the board's pieces with the Settings
page's piece-set tiles.

## Resolution

### 2026-11-30 — fixed (branch: bugs/smoothPieces_301126)
- **Cause:** as above. A 1920×1080 board (squares of 119 px, pieces shrunk ~2.8×) showed hard pixel steps along
  every outline, in all three sets.
- **Fix:** `sourceSize: Qt.size(width, height)` on the board's piece (`ChessFigures.qml`), the promotion choices
  (`PawnPromotionOptions.qml`) and the dragged piece (`ChessBoard.qml`, times its 1.1 lift); the no-op `smooth`
  and `antialiasing` dropped there. An SVG set is now drawn at the drawn size (times the screen's scaling), the
  Classic PNGs are shrunk smoothly when loaded. `mipmap: true` was tried as well: no visible gain once the
  picture is at its size (a little blur on Classic), so it isn't used. The rule is in `qml/CLAUDE.md`.
- **Checked:** before/after crops of the 1920×1080 board, Classic, Chessnut and Obsidian: the steps are gone.
  UI tests (Release): 14 of 15 files pass; `tst_lichess` test 22 fails as on `develop` (BL-44). Screenshots vs
  `develop`'s, `-Offscreen` and light: only the board scenes changed (85 and 82), only the pieces' outlines; every
  other scene the same.
- Left (not measured): a piece sits at fractional pixels (a square is the board's width / 8), which likely makes
  its edges a little softer than a pixel-aligned one's. Not done: snapping the squares changes the board's layout.
