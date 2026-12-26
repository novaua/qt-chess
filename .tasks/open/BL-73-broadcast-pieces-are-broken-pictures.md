---
id: BL-73
title: "Broadcast: the pieces are broken pictures"
type: bug
status: open
priority: high
---

# BL-73 Broadcast: the pieces are broken pictures

Reported by the owner on 2026-12-26: with a game broadcast over the local network (BL-22), the browser shows every piece as a broken
picture.

**To see it:** Settings, turn the broadcast on, start a game, open the address shown in a browser. By the cause below it is the same on
this computer only (127.0.0.1) and for every piece set.

**Cause** (from reading the code, not run): `BroadcastServer::answerFor` (`broadcastserver.cpp`) answers `/piece/wN.png` from
`:/pics/white/n.png` and `/piece/bN.png` from `:/pics/black/N.png`, but `qml.qrc` has these pictures under the prefix `/piece`:
`:/piece/pics/white/n.png`, `:/piece/pics/black/N.png` (as `Theme.piece` uses them). The file isn't found, so each piece is a 404. The
prefix was already there when BL-22 was built, so the pieces have never been shown.

**Why no test saw it:** `BroadcastServerTest` asks only for wrong piece names (404 expected), never for a right one; and `ChessQtTests`
builds in `broadcast.qrc` but not `qml.qrc`, so there a right one would be a 404 too.

**Fix:**
- `:/piece/pics/…` in both paths of `answerFor`.
- A test that all 12 `/piece/<w|b><KQRBNP>.png` answer 200 with `image/png`, where the app's pictures are built in: `ChessGuiTests`, or
  `ChessQtTests` with the pictures added.
- Look at the page in a browser, from another device too.

Not part of it: the page always asks for the Classic pieces, whichever set is chosen in Settings.
