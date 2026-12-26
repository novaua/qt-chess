# BL-52 Robot vs robot: hand tests

For the owner, with the real Stockfish (a Release build). The automatic tests play such games with a stand-in engine; only a person
can tell whether they are good to watch. **Settings → Computer → Robot vs robot games** is on by default.

| # | Do | Look for | Result |
|---|---|---|---|
| 1 | Home → Robot vs robot, Ember against Merlin, Start game | They play on their own; it is clear who is thinking | |
| 2 | The speed (the clock in the command bar): Slow, Normal, Fast | 7, 3 and 1 second from move to move feel right; changing it works at once; a Bullet game starts at Fast | OK, 2026-12-27 (before Bullet had its own) |
| 3 | Pause, wait, Go on; the same with P | Nothing moves while paused | |
| 4 | Step back through the moves while they play, then Back to live | No new move comes meanwhile; the game goes on after | |
| 5 | Watch one game to its end | The result names the winner, never "You won"; Rematch swaps the colours | |
| 6 | Home during a game, close the app, start it, Continue | The same game, paused, until Go on | |
| 7 | Two levels of Stockfish against each other, with a 3+2 clock | Both clocks run only while their side thinks; the names fit on the cards | |
| 8 | Chess960 between two characters | Offered only when both can play it | |
| 9 | With Lc0 and a Maia network: Maia against Stockfish, then Maia against Maia | Both play; the PC stays usable | Partly, 2026-12-27: Lc0 beat Stockfish level 3 (UCI_Elo 1320). Maia not reported |
| 10 | Games → Robots; open a finished one, Analyse, Export PGN | The names and the result are right | |
| 11 | The profile's statistics and the rating on Home | Unchanged by these games | |
| 12 | Turn the setting off | The card goes; the games are still in Games | |
