# BL-64: every page reviewed, usability and look

2026-12-24, branch `docs/bl64UiReview_241226`. **The owner agreed to all of it as proposed (2026-12-24)**; one PR per group.

**Looked at:** 42 scenes (every page and most dialogs), light, at the usual window (768 x 1054); 18 of them dark, 20 at the smallest
window (640 x 560), 19 at 1400 x 900; Online and Settings also in one very tall window, to see all of them at once. Pixel
sizes are measured in those pictures; sizes of something proposed are estimates. Not looked at: a real game being
played, high contrast, Windows at 150 %.

**In short:** the look is even and dark mode is fine. The trouble is amount: the pages that grew by ticket (the setup, Online,
Settings, the profile) show every choice all the time, also those made once and never again.

## The findings, ranked

| # | Where | What | Size | Proposed |
|---|---|---|---|---|
| **A1** | vs-computer setup | the characters take the space; the clock takes as much again | M | yes, first |
| **A2** | Online page | the player's own games are last, below 1480 px of forms | M | yes |
| **A3** | Online page | the first two rows of Quick pairing can't be played here | S | yes |
| **A4** | Settings | 2300 px and more of one page | M | yes |
| **B1** | Game page, wide | long names cut on the player card | S | yes |
| **B2** | Welcome | a newcomer sees two main buttons and a server address | S | yes |
| **B3** | Profile | a server not used takes more room than the one linked | S | yes |
| **B4** | Games | the cards' names and dates are cut | S | yes |
| **B5** | Home | the cards don't say what is new behind them | S | yes |
| **B6** | Game page | the result card covers the final position | M | the owner's taste |
| **B7** | Engines dialog | buttons that look like text, long lines | S | yes |
| **C** | everywhere | words and orders that differ between pages | S | yes |
| BL-66 | Levels help | a bug: at 640 x 560 its last text isn't shown at all | S | yes |

## A. What is worth most

### A1. The vs-computer setup (`ComputerGameDialog`)

- With Characters it is about 840 px high (Levels: 675). The five characters are 250 px of it, the 12 clock tiles 150 px.
  With all three Maia there are eight rows, some 420 px: then it scrolls even in a 900 px window.
- At 640 x 560 the clock is out of sight, on Levels too, and nothing but a cut edge says there is more.
- "You play" stands between Levels | Characters and what that switch changes, so the switch's effect is far from it.
- The app remembers every choice here. Most games start with the same ones, yet all are shown in full each time.

Proposed: **the opponent first, as tiles; the rare choices folded into one line.**

```
 Play vs computer
 [ Levels | Characters ]
 (Pip) (Ember) (Bruno) (Foxy) (Merlin)      avatar and name, five in a row;
 (Maia 1100) (Maia 1500) (Maia 1900)        the second row only with Maia
 Ember · Casual                             the chosen one's strength and words
 Attacks first and counts later. Not rated.

 You play   [ White | Black | Random ]
 Standard · No clock              Change v   opens Variant and Clock in place

 [ Start game ]        [ Cancel ]
```

- The characters go from 250 to some 120 px (eight: from 420 to 200); the dialog to some 450 px, so it fits the smallest
  window without scrolling. The tiles are the ones "Two players" has for its opponents already.
- The line says what will be played, so nothing is hidden, only its buttons. "Two players" gets the same line.
- What is lost: one click more to change the clock, and the other characters' words are seen only when picked.
- BL-52 step 4 needs two robots in one dialog: with today's rows that can't fit, with the tiles it does. So A1 goes first.

### A2. The Online page: the player's games first

- The order now: Challenges to you, Quick pairing (550 px), Challenge a friend (660 px), Join a game, **Your games**. The games start
  about 1480 px down, though a game waiting for a move is the likeliest reason to come here.
- "Challenge a friend" has seven choices open at once, for something done now and then.

Proposed: Challenges to you, **Your games** (only when there are any; at most one row, then "Show all"), Quick pairing, Join a game,
**Challenge a friend** folded to its title until it is opened. Inside it the username comes first, as Blitz depends on it.

### A3. Quick pairing: what can't be played here

Lichess lets the app seek only Rapid and Classical, so the six Bullet and Blitz tiles are greyed: 160 px at the top of the card. They look
switched off, yet a click opens lichess.org. Proposed: on such a server only the playable tiles, and one link under them, "Bullet and
Blitz on lichess.org". **This changes the owner's decision D1 of LI-09** (all twelve tiles, as on lichess.org). In "Challenge a friend" the
Blitz tiles stay: a username makes them playable.

### A4. Settings

- One page of seven cards, more than two windows long. About, with the licences and the shortcuts, is a quarter of it and is read once.
- "Nudge before my first move" is under Appearance; it is about playing.
- The engine's row is headed "Stockfish 19" with a path: nothing says "chess engine", and the characters' networks are behind its
  "Change…", where nobody would look.
- "Sound effects" lists moves, check, checkmate and a win, not the low clock, challenges and chat it also switches.

Proposed: **About** and **Keyboard shortcuts** each become one row that opens a page or dialog of its own; Nudge goes to Gameplay; the row
is "Chess engines", its line "Stockfish 19 · in use", its button "Manage…"; "Show levels" goes (the setup and F1 have it); Advanced's two rows
move to Computer and Data; the texts to one line where one is enough. That leaves about 1300 px. Tabs or a side list: not needed then.

## B. Smaller, each on its own

- **B1. Player card, wide window.** Name and detail share one line, so "Stockfish 17.1 level 3" is cut while the column is empty below. Proposed:
  in the column, the detail goes under the name, and the name may take two lines. In the smallest window the detail is cut as well
  ("Teste…" beside a clock): there it goes when it doesn't fit.
- **B2. Welcome.** "Continue with Lichess" and "Play on Viger Chess as a guest" are both main buttons, the second with
  `http://127.0.0.1:3000` under it; "Create local profile", what someone who just wants to play needs, looks least important. Proposed: Lichess and
  the local profile as the two buttons, other servers behind "Other servers…". Depends on whether the release has Viger Chess at all.
- **B3. Profile.** Not linked, Viger Chess shows its text, address, the plain-HTTP warning, a guest button and a token field, always. Proposed: a server
  that isn't linked is one row with "Connect…", which opens the rest. The 20 avatars likewise: shown after a click on the avatar.
- **B4. Games.** "Robot · Level 2 · N…" and "you play White · from move 3 · 14 N…": the date and the number of moves are cut on nearly every card.
  Proposed: the title "Robot · Level 2" without the level's name, the details on two lines (how it was played; date and moves), and
  Export and Delete into the card's menu with a visible "…" button, so an online card and a local one work alike.
- **B5. Home.** "5 levels, from beginner to grandmaster" doesn't mention the characters; "Challenge a friend on Lichess" not Quick pairing; without an
  account the Online card leads to a page whose only button leads to the profile. Proposed: "Levels or characters", "Find an opponent
  or challenge a friend", and "Link Lichess account" on the Online page itself. BL-52's robots card makes five: Games then takes the whole last row.
- **B6. The result card.** It lies over the middle of the board, at 640 x 560 over nearly all of it: the mate can't be seen until it is closed. In a
  wide window the moves panel shows the result, Rematch, New game and Analyse too. Proposed: in a wide window no card over the board, but
  the result in the panel, made more prominent; in a narrow one the card stays, lower, over the bottom player card and the sheet's handle.
  Also: the same trophy for a win and a loss; "You won" / "You lost" when only one player is at the board.
- **B7. Engines dialog.** "Check again", "Remove" and "Add network…" have no border and look like labels. "Add engine…" is beside Done, its sisters
  "Find engines" and "Look in a folder…" are in the list. Proposed: real buttons, the three ways to add together, the path and the author only
  as a tooltip, the opening text in one sentence.

## C. The same thing said two ways (one small PR)

- The coordinates around the board are capitals (A-H); the move list, and the Settings text about them, use a-h. Proposed: small letters.
- "Correspondence" (Custom seek, the games) and "Days per move" (Challenge a friend); "No clock" and "Unlimited". Proposed: the first of each.
- The side: White, Black, Random in the setup, Random, White, Black online. Proposed: the setup's order.
- Rated | Casual has no label, and stands above Variant in Quick pairing but below it in the challenge. Proposed: one order.
- The info button beside the level is hard to see: a "?" as large as the other icons.
- "Refresh" on the Continue page looks like plain text: an icon in the command bar.
- The pages' widths: 600, 640, 680, 960. Proposed: 640 for forms, 960 for games.

## Looked at, nothing proposed

The profile picker, Create profile, the Continue list, More and the recent messages, Leave the game?, Restore, the import, Custom seek, the replay with its
analysis. The chat over the board in a narrow window is as decided in LI-08.

## The PRs, in this order

1. **The setup** (A1, both dialogs) and **BL-66**.
2. **BL-52 step 4** can go here: it needs A1 only.
3. **Online** (A2, A3).
4. **Settings and engines** (A4, B7).
5. **Cards and texts** (B1, B4, B5, C).
6. **First run and profile** (B2, B3).
7. **The result** (B6), if chosen.

Each with new screenshots, the UI tests of its page, and the owner's look before the merge.

## Questions for the owner

**Answered (2026-12-24): yes to every proposal below, nothing left out.** So LI-09's D1 no longer holds (Q2).

- **Q1** The setup's clock and variant folded into one line? *Proposed: yes.* The other way: only the characters become tiles, the clock stays open
  (some 700 px, still scrolling at 640 x 560).
- **Q2** Quick pairing without the six tiles that only open lichess.org (it changes LI-09's D1)? *Proposed: yes.*
- **Q3** The result beside the board instead of over it, in a wide window? *Proposed: yes*, but it is a matter of taste.
- **Q4** Small letters for the coordinates? *Proposed: yes.*
- **Q5** BL-52 step 4 right after the setup, or after the whole review? *Proposed: right after the setup.*
- **Q6** Anything in the list to leave out?
