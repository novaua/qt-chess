---
id: BL-64
title: "Review every page: usability, look and feel"
type: task
status: in_progress
priority: medium
---

# BL-64 Review every page: usability, look and feel

The owner, 2026-12-24: the app has grown (the characters, for example, may take a lot of space); time to go through all of its
pages, check their usability and look, and improve them. Before BL-52 step 4 (agreed 2026-12-24).

- **First a review, no code:** every page and dialog from its screenshots (`run-chess-app` skill, `scenes.md`), light and dark,
  at the usual window size and a small one. What is written down for each: what takes more space than it is worth, what is hard to find,
  too many choices at once, text that is too long, what differs from the other pages.
- **To look at first:** the vs-computer setup (levels, characters, engine, side, clock, Chess960 in one dialog); then Home,
  the game page, Settings (the Engines and Computer parts), Games, Online.
- The findings, ranked, with a proposal each, go into `docs/BL-64-UiReviewPlan.md` for the owner to choose from; then one PR
  per page or per group of small ones.
- Related: BL-02 (app modernisation), BL-13 (the game page on wide screens). BL-52 step 4 adds a setup with two robots: it
  uses the vs-computer dialog's choice, so what is found there matters to it too.

## Where to start (2026-12-24, not started yet)

- A `docs/…` branch from `origin/develop`; the review and its plan are one PR of docs only.
- Screenshots: the `run-chess-app` skill (`scripts\Take-Screenshot.ps1 -Scene all`, `-Dark`, `-Offscreen` while the screen is off).
  The local baselines are stale: look at the pictures, not at the comparison.
- The owner's own example: the characters take a lot of space in the vs-computer setup. Begin there.
- Seen while doing BL-52 step 3, on the game page at 1400 x 900: a long name ("FakeUci (Chess++ tests) level 3"; so also
  "Stockfish 17.1 level 3") is cut on the player card, though the column has room below it.
- Decided already for BL-52 step 4, so the review can count on it: a card on Home for robot vs robot games, shown while its
  setting is on; its setup chooses two robots with the vs-computer dialog's parts; Pause and Speed (7, 3, 1 s) on the board; a
  "Robots" filter on the Games page.


## Resolution

### 2026-12-24 — the review and its plan (branch: docs/bl64UiReview_241226)

- Done: every page and most dialogs looked at, light, dark, small and wide: `docs/BL-64-UiReviewPlan.md`, the findings ranked, each
  with a proposal, the PRs in order and six questions. No code changed. Found on the way: BL-66.
- The owner agreed to all of it as proposed (2026-12-24). Left: the plan's PRs, in its order.

### 2026-12-24 — PR 1, the setup dialogs (branch: features/setupDialogs_241226)

- Done (A1): the opponent first; the characters and the profiles as tiles, five in a row (`OpponentTiles`), the chosen character's strength
  and words under them, the others' as tooltips; the variant and the clock folded into one line, "Standard · No clock  Change"
  (`GameRules`), folded again at each opening. With Chess960 at a level the line says "Not rated". Both dialogs fit 640 x 560 without
  scrolling; unfolded there, they scroll to the clock. A double click on a character starts the game, as on a profile. BL-66 too.
- Checked (Release): all 23 UI test runs, the setup's tests changed for the folded line, `test_01b` (all of it fits the smallest window)
  and `test_01c` new; every screenshot, light and dark.
- Left: BL-52 step 4 next (Q5), then the plan's PRs 3 to 7.

### 2026-12-24 — PR 3, the Online page (branch: features/onlinePage_241226)

- Done (A2, A3): the order is now Challenges to you, Your games, Quick pairing, Join a game, Challenge a friend. Your games only when there
  are any (or they couldn't be loaded): one row, the most urgent first, then "Show all N". Quick pairing on Lichess: Rapid, Classical
  and Custom, and one link "Bullet and Blitz on lichess.org" (LI-09's D1 replaced); Viger Chess keeps all twelve tiles. Challenge a friend
  is folded to its title at each opening (`SectionCard.foldable`), scrolls to its title when unfolded, the username first.
- Checked (Release): all 23 UI test runs, `test_12b_gamesFirst` new; every screenshot made without an error, the Online page looked at light, dark and small.
- Left: the plan's PRs 4 to 7.

### 2026-12-24 — PR 4, Settings and engines (branch: features/settingsEngines_241226)

- Done (A4): About and Keyboard shortcuts are one row each, opening `AboutDialog` and `ShortcutsDialog`; the row "Chess engines", "Stockfish 19 · in
  use", Manage…; Nudge in Gameplay; "Show levels" and the Advanced card gone, its two rows in Computer and Data; the texts one line each. The page is
  about 1600 px now (it was over 2300; the plan guessed 1300).
- Done (B7): real buttons, Add engine…, Find engines and Look in a folder… together under the list, the path and the author as the name's tooltip,
  one opening sentence; the dialog fits the smallest window. The found engines too show their path only as a tooltip.
- Checked (Release): all 23 UI test runs, `tst_engines` changed (five found engines to overflow the shorter list; About and the shortcuts opened); the 15 scenes of
  Settings, its dialogs and their neighbours, 4 of them dark too, looked at. Not every screenshot: the full run was stopped, the PC was low on memory.
- Code review (medium): five findings, all fixed: `C` was missing from the shortcuts; engines of one name show their paths (a failed one too); the page's
  dialog functions are its buttons' as well; hand tests that named Advanced or the old rows.
- Left: the plan's PRs 5 to 7.

### 2026-12-25 — PR 5, cards and texts (branch: features/cardsAndTexts_251226)

- Done (B1): in the player column the name takes up to two lines, the detail is under it; in a row the detail shows whole or not at all.
- Done (B4): "Robot · Level 2" without the level's name; two lines of details, the day and the moves on their own; Export PGN and Delete in the
  card's menu, "…" on every card, the online ones too.
- Done (B5): Home says "or a character with a style of its own" and "Find an opponent or challenge a friend"; the Online page links or reconnects the
  account itself (`OnlineAccount`).
- Done (C): small letters around the board; "Correspondence" and "No clock" everywhere; White, Black, Random; Variant, then "Rating" (Rated, Casual)
  on both cards; a "?" as large as the other icons beside the level; Refresh in the Continue page's command bar; 640 and 960 the only widths.
- Checked (Release): all 23 UI test files, `ChessQtTests`' 38 challenge tests; 20 affected scenes taken, 5 of them dark too, the changed views looked at.
- Left: the plan's PRs 6 and 7.

### 2026-12-25 — PR 6, first run and profile (branch: features/firstRunProfile_251226)

- Done (B2): Welcome has two main buttons, "Continue with Lichess" and "Create local profile"; the servers that only take guests, with their address,
  are behind "Other servers…" (there only with such a plugin); the page scrolls when it is taller than the window.
- Done (B3): in the profile a server that isn't linked is one line with "Connect…"; the avatars show after a click on the player's own.
- Checked (Release): all 23 UI test files (`tst_firstRun`, `tst_profiles`, `tst_rookrelay` changed); the Welcome, profile and Online account scenes
  taken, three dark too; new scene `welcome-servers`.
- Code review (medium) of PRs 5 and 6: seven findings, all fixed: a failed sign-in's message hidden on the folded row; what is typed in the Online
  page's account card lost on another account's news; a name cut beside its detail; Welcome in a small window scrolls to what a click shows, and to an
  error; a card's side said twice to a screen reader; two comments.
- Left: the plan's PR 7.

### 2026-12-25 — PR 7, the result (branch: features/gameResult_251226)

- Done (B6): nothing lies over the final position any more. Wide window: the result is the top of the moves panel, with Rematch and New game (New
  opponent); it stays while the game is reviewed or analysed. Narrow: a low card over the bottom player card and the sheet's handle, clear of
  the whole board at 640 x 560 too, beside the chat button; one line for the result, the reason and the rating, one row of buttons ("Review", "Seeking…").
- "You won" / "You lost" with the reason under it when one player is at the board; two players or two robots keep "Bob wins by checkmate". A flag for
  a loss, the draw's and an info icon for a draw and an aborted game; the trophy only for a win.
- Checked (Release): all 23 UI test files, `test_1b_resultInANarrowWindow` new; the result scenes looked at at 1400 x 900, 1000 x 700, 800 x 1000 and
  640 x 560 (dark; one light).
- Left: the owner's look at all of it, then BL-64 is closed.
