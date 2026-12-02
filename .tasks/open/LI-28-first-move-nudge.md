---
id: LI-28
title: "A nudge when the first move doesn't come"
type: task
status: open
priority: low
---

# LI-28 A nudge when the first move doesn't come

Split from LI-26 (the owner's optional idea there). LI-26 shows the time left for a game's first move on the side
to move's card ("17 s to play the first move", yellow from 20 s, red from 10 s; `ChessConnector.FirstMoveSeconds`).

**Wanted:** after 20 to 30 s of silence before the player's first move, something that draws the eye to the board:
the board shakes a little, or a faint "ghost" move shows. Only for the player's own first move (not the opponent's),
once per game, and not with Reduce animations (`Theme.reduceMotion`).

**Open questions for the owner:** shake or ghost move; at a fixed number of seconds left (e.g. 10 s) or after a
fixed silence; a sound with it.
