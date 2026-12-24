# BL-54 Robot characters: the plan

Status: **approved by the owner** (2026-12-23), Q1-Q5 as proposed. Ticket: `.tasks/open/BL-54-robot-characters.md`. Comes from
`docs/BL-06-EnginesPlan.md` (A).

## Goal

Play against someone, not against a level: a character has a name, an avatar, a short bio and its own way of playing.
Some come with the app and play on the bundled Stockfish. Three more, the **Maia** ones, play like people of a given
rating; they need Lc0 and a network file.

The five plain levels stay as they are, and stay the only rated ones.

**Not in this plan:** the engine's other options (BL-55), downloading Lc0 or networks (BL-53), robot vs robot (BL-52),
characters the player makes, characters that chat.

## What a character can really vary

| | How | State |
|---|---|---|
| Strength | the picker's candidates, depth and temperature, or `UCI_Elo` | there (`EngineLevel`) |
| Time per move | the search's time | there |
| Openings | the first plies are picked among several good moves, so two games differ | new |
| Taste | a small bonus, in the picker only, for some kinds of moves: captures, checks and pawn advances, or quiet moves and castling | new |
| A human's choice | a Maia network | new, Lc0 only |

The bundled Stockfish has no style option (its list has no `Contempt`), so a Stockfish character's style is **our
picker's taste**, not the engine's. The bonus stays small beside the temperature, so that a character leans towards a
kind of move and doesn't throw pieces away for it. It works only where the picker does: a character on `UCI_Elo`
has its strength, time and openings, but no taste.

## The first characters

Names, avatars and texts are proposals. The avatars are ones the app has.

| Name | Avatar | Plays on | How | Bio |
|---|---|---|---|---|
| Pip | mouse | Stockfish | picker, about level 1 | Just learned how the pieces move. Leaves things lying around. |
| Ember | dragon | Stockfish | picker, about level 2; likes captures, checks, pawn storms | Attacks first and counts later. |
| Bruno | bear | Stockfish | picker, about level 2; likes quiet moves, castles early | In no hurry. Waits for your mistake. |
| Foxy | fox | Stockfish | picker, between levels 2 and 3; quick moves, varied openings | Never the same game twice. |
| Merlin | wizard | Stockfish | `UCI_Elo` about 2000, varied openings | Has seen it all before. |
| Maia 1100, 1500, 1900 | penguin, cat, ninja | Lc0 and its network | the network's own choice, no search | Learned from the games of Lichess players rated about 1100 (1500, 1900). |

The cards give the strength **in words** (Beginner, Casual, Club player, Strong), not as an Elo: nobody has measured
it. Maia's number is the rating of the players it learned from, and its card says so. Its authors say that the networks
are stronger than that rating, because they play the average move of a player at it.

## The player's view

- **Play vs computer** gets a choice at the top: **Levels** | **Characters**; the last one used is remembered.
  - Levels: the dialog as today (engine, level).
  - Characters: a list with avatar, name, strength in words and bio, in place of the Engine and Level rows. Side,
    variant and clock stay.
- **A character that can't play here isn't listed** (Maia without Lc0 and its network). Where Lc0 is in the engine list
  but no Maia network is, one line says so: "Lc0 can play like a human with a Maia network. Add one in Settings →
  Computer → Change…".
- **The game:** the robot's card shows the character's avatar and name; its tooltip the engine. The title, the result
  ("Ember wins by checkmate"), the game cards and the PGN's player tag ("Ember (Stockfish 17.1)") name it.
- **Rematch, New game and Play from here** keep the character.
- **Chess960:** the Stockfish characters play it; Maia doesn't (it learned from standard games).
- **Never rated**; the dialog says so.

## Maia, tried on 2026-12-23

With Lc0 v0.32.1 (CPU) and the authors' `maia-1100` and `maia-1900`:

- Both load and play. One file is 1.3 MB. The first move, loading included, took about 40 ms, the next 1 ms.
- The authors say to turn the search off: `go nodes 1`. We have no such request yet, only a time or a depth.
- **It plays the same move every time**, as its authors say too. The variety has to be ours.

What would have gone wrong with today's code:

1. **The picker would choose blindly.** With `MultiPV 5` and one node, every line has the same score (`cp 116` five
   times), so `PickWeakMove` would take any of the five equally. What Maia thinks a human would play is only in
   its **policy**: the `(P: 66.09%)` of the `info string` lines that `VerboseMoveStats` turns on.
2. **Those lines write castling as the king onto its rook** (`e1h1`), in standard chess too. Unconverted, it is an
   illegal move.
3. **Lc0's `PolicyTemperature` (1.359 by default) flattens the policy:** 1. e4 is 50% with it and 66% at 1.0. The
   characters set 1.0, the network's own numbers.
4. **A broken network file isn't noticed at the start.** Lc0 answers `readyok` and fails at the first `go`: "error The
   file is truncated.", and never a `bestmove`. So a network is checked by playing a move with it, and that `error`
   line ends the wait at once instead of after 10 s.

**How a Maia character moves:** for the first 10 plies (its own 5 moves) a move is drawn by the policy, among those
with 5% or more. After that it plays the policy's first choice, which is what the authors do. The two numbers are to be
tuned by playing.

**The licence:** the Maia repository is GPL-3.0 and says nothing separate about the networks. In this plan the player
downloads the file, and the app ships none.

## Design

- **`Chess::PlayStyle`** (new, ChessGui, no Qt, beside `EngineLevel.h`): how the robot picks its move: strength
  (`UCI_Elo`, picker, full strength, or the network's policy), time, opening plies and their temperature, taste.
  `EngineLevel` gives one for each level, **with today's numbers**, so the levels play as before. `ChessEnginePlayer` and
  `EngineWorker` take a `PlayStyle`.
- **The taste** needs to know what a move is (a capture, a check, castling): asked of `ChessCore`'s game, in
  `ChessEnginePlayer`, before the pick. `UciConnector` stays without chess rules.
- **`UciConnector`:** `GetPolicyMoves(request)` (`go nodes 1` with `VerboseMoveStats`: each move and its P, castling in the
  app's notation); an engine's `error` line during a search ends the wait and is the failure's text.
- **`RobotCharacter`, `CharacterList`** (new; QML singleton `Characters`): the built-in ones from a resource file,
  `characters.json`: id, name, avatar, bio, strength in words, the engine family (matched on `id name`), the network's name, the
  style, and the plain level that replaces it. Lists only those that can play now, from `Engines`.
- **The networks** belong to the engine: `engines.json` gets `networks: [{ name, path, check }]` for an engine with a
  `WeightsFile` option. The Engines dialog shows **Networks** under such an engine: Add network…, Check again,
  Remove. As with engines, no file is copied or deleted. A character finds its network by the file's name
  (`maia-1100.pb.gz`), which is how the authors name it.
- **Only that character's game uses the network.** The analysis and the plain levels on Lc0 keep its default one.
- **`ChessConnector`:** `startCharacterGame(characterId, …)` beside `startComputerGame` (step 2: a call of its own rather
  than an id beside a level and an engine it has no use for); one call per user action, as today.
- **The record:** `character: { id, name }`, no `level`, so `GameRecord::rateable()` is false by itself; the check is
  also explicit and tested. The engines' stretches stay as in BL-06.
- **Continue when the character can't play any more** (Lc0 or the network gone): asks, as BL-06 does, "Maia 1500
  can't play here any more. Continue against Stockfish?", at the character's replacing level.

## Steps (one PR each)

1. **The style, no UI.** `PlayStyle`, the openings' variety and the taste in the picker. The levels' numbers pinned by
   tests: they play as before.
2. **Characters on Stockfish.** `characters.json`, `Characters`, the dialog, the card, the record, the PGN, Rematch, Play
   from here, Continue. After this step every player has characters. Then the owner plays them, and their numbers are tuned.
3. **Maia.** `GetPolicyMoves`, the networks in the Engines dialog and their check, the three characters.

## Tests

- **ChessQtTests:** the levels' `PlayStyle` equals today's numbers; the picker with a fixed seed (the taste changes the
  choice between near-equal moves and never prefers a move that loses a piece); the policy lines read, castling both
  ways; a broken network ends at once with its text; `characters.json` valid (every avatar, family and level exists);
  a character listed only when its engine and network are there; the record written and read, never rated.
- **FakeUci:** `WeightsFile` and `VerboseMoveStats` modes with Lc0's lines, and a broken network.
- **UI tests:** a character's game from the dialog to the result; Rematch; Continue without its engine; Maia hidden, then
  listed once its network is added (its path given to the list, no file dialog).
- **Screenshots:** the dialog on Characters, a game against one, the Engines dialog with a network.
- **Hand tests** (`docs/BL-54-ManualTests.md`): each character with the real engines: does it feel like its bio, do two
  games open differently, is its strength in the right order.

## Decided (the owner, 2026-12-23): Q1-Q5 as proposed

- **Q1 The cast.** The five Stockfish characters above: names, avatars, how many? *Proposed: as in the table, tuned
  after step 2.*
- **Q2 Avatars.** The app's own ones now, drawn portraits later? *Proposed: yes; portraits as a ticket of their own.*
- **Q3 The Maia names.** "Maia 1100", or a person's name with Maia in the bio? *Proposed: "Maia 1100": it is what
  players know from Lichess, and it credits the authors.*
- **Q4 Maia without Lc0.** Hidden, or listed and greyed out with "needs Lc0"? *Proposed: hidden, with the one line
  when Lc0 is there.*
- **Q5 The rating.** Every character unrated, as decided on 2026-12-22. *Proposed: keep it.*
