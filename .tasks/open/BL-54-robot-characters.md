---
id: BL-54
title: "Robot characters"
type: task
status: open
priority: low
---

# BL-54 Robot characters

The robot as characters, each depending on its engine (the owner, 2026-12-22): an engine, a level and a style,
with a name, an avatar and a short bio (a sharp Stockfish tactician, a calm positional Lc0, …).

- The style: how it picks its move (the picker's candidates and temperature, or `UCI_Elo`), its time per move, the
  variety of its openings (new: the first plies picked among the best moves at a higher temperature); in the picker, a taste
  for some kinds of moves (new).
- The built-in characters are in a resource file. Each names the engine family it needs (matched on `id name`)
  and is offered only when such an engine passed its check.
- Picked in the computer-game dialog in place of BL-06's Engine box. A character brings its engine.
- Lc0 with the Maia networks (human-like play, trained on players rated 1100-1900, one node a move). The network file
  (`WeightsFile`: added in the Engines dialog, checked by playing a move) is part of this ticket since 2026-12-23,
  not of BL-55.
- Rating: the five plain levels on the bundled Stockfish stay rated; every character is unrated.

**Plan:** `docs/BL-54-CharactersPlan.md` (three steps; waits for the owner's approval). Context: `docs/BL-06-EnginesPlan.md` (A).
