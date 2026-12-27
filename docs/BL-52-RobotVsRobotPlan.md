# BL-52 Robot vs robot games: the plan

Status: **go-ahead given** (2026-12-24); all four steps built; the owner's hand tests (`docs/BL-52-ManualTests.md`) are left. Ticket: `.tasks/open/BL-52-robot-vs-robot-games.md`. Comes from
`docs/BL-06-EnginesPlan.md` (point 6, B: the owner's "bot battles").

## Goal

Watch two robots play on one board: each is a level on an engine, or a character (BL-54). Ember against Merlin, Maia 1500
against Stockfish at level 3. The game is kept like any other: replay, analysis, PGN.

**Not in this plan:** a match of many games with a score, tournaments, a rating for engines or characters, playing on from the
robots' position while they play (Play from here does it once the game is over).

## The player's view

- **Settings → Computer → "Robot vs robot games"**, off by default (the owner, 2026-12-22); on by default since 2026-12-27. On: Home gets a card "Robot vs
  robot". Off: the card goes; kept games stay in Games.
- **The setup:** White and Black, each with the choice of the vs-computer dialog (Levels with the engine, or
  Characters), a swap button, Standard or Chess960 (only when both can play it), and the clock, "No clock" by default. The last
  choice is remembered.
- **The board:** watch only: no moves, dots or premoves. Both cards show their robot and which one is thinking.
  - **Pause / Go on.** A paused game waits before the next move; the clock stops too.
  - **Speed:** Slow, Normal, Fast: the pause between moves. Bullet has its own, Fast at first (2026-12-27). A robot that thinks longer than that is not hurried.
  - Reviewing earlier moves works as today; new moves wait until the review is left.
  - No Resign, takeback or draw offer. Home leaves the game and keeps it; **Continue** goes on, paused.
- **The end:** the result card says "Ember wins by checkmate", never "You won". Rematch swaps the colours.
- **Games:** a filter "Robots"; the card is "Ember vs Merlin", with "White won" or "Black won". Never rated, and not in the
  profile's statistics: nobody played.

## What today's code lacks

1. **A game that can end.** Local games end only by mate, stalemate, resignation or the clock. There is no draw by repetition, by
   the 50-move rule or with bare kings, so two robots could go on for ever. A person against the robot misses it as well, so it
   is a ticket of its own: **CE-02**, first (done 2026-12-24).
2. **One robot only.** `ChessConnector` has one `_engineWorker`, one `_character`, one `_robotEngineId`, one `_robotEngines`, and
   the level is a setting (`_config.lastLevel`), not the game's.
3. **"The player".** `playerPlaysWhite` and `_wasVsComputer` decide whose turn it is, who won, the takeback, the premove, the
   statistics. In this mode nobody is the player.
4. **The record** has one `level`, `character` and `engines`: Black's or White's, whichever the robot is.

## Design

- **`RobotSeat`** (new, ChessGui): one robot at the board: its level or character, its engine and engine stretches, its worker and
  thread, start, ask, stop. It takes over what `startEngineThread`, `stopEngineThread` and `askEngineMove` do now.
  `ChessConnector` has one for a game vs the robot, two here. The stop rules stay as they are: never wait for the
  thread, never `terminate()` it (BL-15, BL-16).
- **Whose turn:** `robotToMove()` returns the seat to move or none, in place of the comparisons with `playerPlaysWhite`.
- **The mode** is `GameMode` `"robots"`. `startRobotsGame(white, black, clock, chess960)`, `pauseRobots(on)`, `setRobotsSpeed(n)`: one
  call per user action.
- **The pace** is `MoveGate`'s: its shortest wait for a robot's answer (0.4 s today) becomes the speed. Pause: the gate
  holds the answer, the next question isn't asked.
- **The record:** `kind: "robots"` with `white` and `black`, each `{ level, character, engines }`. The old fields stay for the other
  kinds, so kept games don't change. An older version of the app must not lose such a record: checked in step 3.
- **Two processes at once:** only one thinks at a time, but both hold memory: two Stockfish with today's settings, or Lc0
  twice for Maia against Maia. Measured in step 2.
- **An engine that fails** pauses the game and says which robot it was; Go on asks it again.

## Steps (one PR each)

1. **CE-02:** the draws of local games: the rules in `ChessCore`, the result in the app.
2. **`RobotSeat`, no change to see:** the game vs the robot runs on one seat. Every existing test stays green.
3. **The game itself:** two seats, the mode, the record, PGN, Continue, tests with two FakeUci. No UI yet.
4. **The UI:** the setting, Home's card, the setup, the watch-only board with Pause and Speed, the Games page; the owner's hand
   tests (`docs/BL-52-ManualTests.md`).

**Risk:** step 2 touches the code of BL-15, BL-16 and BL-28 (an engine that hangs or stops late). That is why it is alone in its PR.

## Questions for the owner

Q2-Q5: the owner said "let's make it" (2026-12-24) without answering them one by one. Q4 (left out) and Q5 (a limit
of their own, the last 20) agreed the same day, then Q2 (the card)
and Q3 (other speeds: 7 s, 3 s, 1 s).

- **Q1** Draws (CE-02): at the third repetition and after 50 moves without a capture or a pawn move, should the game end **by
  itself**? **Answered (2026-12-24): yes**, in every local game.
- **Q2** Where it starts: a card of its own on Home while the setting is on? **Answered: yes.**
- **Q3** Speeds: a move at least every 2 s, 1 s, 0.4 s? **Answered: 1, 3 and 7 s**; Normal (3 s) at first.
- **Q4** Left out of the profile's statistics? Proposed: yes.
- **Q5** Do these games count among the last 100 kept games? Proposed: yes, as all finished games. Many bot battles would push the
  player's own games out; the other choice is a limit of their own, e.g. the last 20.
