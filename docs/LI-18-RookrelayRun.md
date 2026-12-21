# LI-18 step 6 — the rookrelay half, run 2026-12-21

Against the owner's rookrelay server (`http://u-mac-10.local`) with two test accounts (one-time tokens, kept in a file
outside the repo and never printed), the Lichess test accounts linked too. A one-off harness, not in the repo (the tests'
rule is that they never reach a real server): the app's UI-test window signed in as A through the plugins'
`saveAccount` with the tokens from the environment (never in QML), B played by a script on cues. The checklist is
part 2 of `docs/LI-18-ManualTests.md` (PR #291); its numbers are used here.

| # | Scenario | Result |
|---|---|---|
| 1 | The server by API: `/x/health`, both accounts (kind `account`, ratings, a flair on one), a game from an open challenge, the stream's `gameFull` (`myColor`), moves, resign | OK. Every POST `{"ok":true}` |
| 2 | Link: the account linked at its address (made through `saveAccount`, **not through the Profile page's address field and Link button: not run**); its ratings come from `/api/account`; the Lichess account linked beside it | OK |
| 3 | "Play on" switch with both servers; rookrelay current (remembered); Bullet and Blitz tiles usable; the quick-pairing card has the Rated choice for an account | OK |
| 4 | A game from a challenge accepted on Home's bar: the title "rookrelay · vs B", the game's page at rookrelay's address, moves both ways, a draw offer declined, B resigns: result card, the game kept (`rookrelay-<id>`, kind online), More has "Open on" and no analysis page | OK. The bar said "offers a rematch" for a challenge from the previous game's opponent, "challenges you" for the first |
| 5 | Quick pairing, casual 10+0: B seeks the same, the game opens with B | OK |
| 6 | A challenge by name from B (accepted) and from the app to B (B accepts, the game opens) | OK |
| 7 | Rejoin by id / Continue | Not run (the Online list showed the account's one older game) |
| 8 | `clockPaused`, `opponentLeft`, Claim victory | Not run |
| 9 | No chat button on rookrelay | OK as built (`ChatAvailable` false), **but the server serves chat: [LI-30](../.tasks/open/LI-30-chat-on-rookrelay.md)** |
| 10 | Both signed in, the Online page on rookrelay: Home's bar shows Lichess's challenge ("challenges you on Lichess"), and it goes when B withdraws it | OK. Home's Continue list across both: not run |
| 11 | A revoked token | Not run |

**Found:**
- [BL-47](../.tasks/open/BL-47-rookrelay-refuses-leave-resign-before-a-move.md): Leave -> Resign before a move is refused by rookrelay ("Nobody has moved yet. Abort the game instead."); the app has no Abort and stays on the game page.
- [LI-30](../.tasks/open/LI-30-chat-on-rookrelay.md): rookrelay serves chat (POST, GET with an extra `color`, `chatLine` on the stream).

**A slip of mine, for the record:** my script first took a game that was already in progress for account B (a game with
an account outside these tests; the event stream repeats every running game on connect) for its own, played one move
in it, offered a draw and resigned it at cleanup. That game is gone from B's list. Account A's older correspondence-style
game was never touched. Two test games the script left open were aborted by hand. The script now ignores games that
existed before it connected.
