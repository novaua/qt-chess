# BL-54 Robot characters: hand tests

For the owner, with the real Stockfish (a Release build). The automatic tests check that a character plays, is kept
and is never rated; only a person can tell whether it feels like its bio. The numbers are in
`ChessGui/ChessGui/characters.json`: say what feels wrong and they are changed there.

## Step 2: the characters on Stockfish

**Play vs computer → Characters**, two games or more each.

| # | Character | Look for | Result |
|---|---|---|---|
| 1 | Pip | A beginner can win. It leaves pieces hanging, but doesn't look random. | |
| 2 | Ember | Takes, checks and pushes pawns when it can; doesn't give a piece away for nothing. | |
| 3 | Bruno | Quiet moves, castles early; about as strong as Ember. | |
| 4 | Foxy | Answers quickly. Two games with the same first moves of yours go different ways. | |
| 5 | Merlin | Strong, and its openings differ from game to game. | |
| 6 | All | The order feels right: Pip, then Ember and Bruno, then Foxy, then Merlin. | |

7. Leave a game with Home, close the app, start it again, Continue: the same character, name and avatar.
8. Finish a game: the result names the character, the rating on Home doesn't change, the profile has a row for it.
9. Chess960 against one of them.

## Step 3: Maia

Needs Lc0 in the engine list and the authors' networks `maia-1100.pb.gz`, `maia-1500.pb.gz`, `maia-1900.pb.gz`
(Settings → Computer → Manage… downloads both, BL-53; or github.com/CSSLab/maia-chess, folder `maia_weights`). An Lc0 added before this step: **Check again** first
(Settings → Computer → Manage…), or its Networks don't show.

| # | Do | Look for | Result |
|---|---|---|---|
| 10 | Play vs computer → Characters, before adding a network | The line "Lc0 … can play like a human with a Maia network…" | |
| 11 | Settings → Computer → Manage… → Add network…, one Maia file | "was added", its row says Checked; the character is offered, the line is gone | |
| 12 | Add a file that isn't a network | Refused, with Lc0's reason | |
| 13 | Two games or more against each Maia | It plays like a person of about that strength, mistakes too; the games open differently; 1100, 1500, 1900 in the right order | |
| 14 | The speed | It answers at once: is that all right, or should it take its time as a person does? | |
| 15 | Restart the app; Continue a game against Maia | The same character goes on | |
| 16 | Move the network's file away, restart, Continue | It asks, then Stockfish goes on at a level | |
