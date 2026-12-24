---
id: BL-54
title: "Robot characters"
type: task
status: in_progress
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

**Plan:** `docs/BL-54-CharactersPlan.md` (three steps; approved 2026-12-23). Context: `docs/BL-06-EnginesPlan.md` (A).

## Resolution

### 2026-12-23 — step 1, the playing style, no UI (branch: features/robotStyle_231226)

- Done: `PlayStyle` (strength, time, `OpeningVariety`, `MoveTaste`), taken by `ChessEnginePlayer` and `EngineWorker`;
  `EngineLevel::Style()` gives each level's, with the same numbers as before, no opening and no taste. In the opening
  the move is picked among the engine's best at full strength, also for a `UCI_Elo` style; after it MultiPV goes back
  to 1, or the engine would share its time among the lines. The taste's bonus is never above the temperature or
  100 cp, and doesn't touch mates. "Pawn advance": a pawn reaching its side's fourth rank or further.
- Checked: ChessQtTests (509 in Debug; then `Opening_Stockfish_GamesDiffer` was added, and the engine classes ran in
  Release, 37), ChessTests (170), all 20 UI test files in Release. No screenshots: nothing visible changed.
- Left: step 2 (characters on Stockfish), step 3 (Maia: the network's policy as a fourth strength).

### 2026-12-24 — step 2, characters on Stockfish (branch: features/robotCharacters_241226)

- Done: `characters.json` (Pip, Ember, Bruno, Foxy, Merlin), `RobotCharacter`, `CharacterList` (QML `Characters`); the
  setup dialog's Levels | Characters, which now scrolls in a low window;
  `startCharacterGame`, `startCharacterGameFrom`; the card, the title, the PGN, the Games page; Rematch, Continue
  and Play from here keep the character; Continue without it asks, then its replacing level goes on. Never rated.
  Not in the plan: the statistics have a row per character (`character:<id>`), so the levels' rows stay the levels'.
- Checked (Release): ChessTests 170, ChessQtTests 517 (each character also finds legal moves on the real Stockfish),
  all 21 UI test files, `tst_characters` new; screenshots of the dialog (also at 640x560) and of a character's game.
  One crash of `tst_analysis` in the first full run, not seen again in the reruns, cause unknown: BL-60.
- Left: the owner's hand tests (`docs/BL-54-ManualTests.md`) and the tuning of the numbers in `characters.json`;
  step 3 (Maia).
