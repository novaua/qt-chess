# LI-18 — Online servers as plugins: hand tests

The plan: [LI-18-OnlineServersPlan.md](LI-18-OnlineServersPlan.md) (section 6); rookrelay's connection doc:
[rookrelay/chesspp-connection.md](rookrelay/chesspp-connection.md). Step 6 checks that **Lichess plays as before** and
that **rookrelay plays** (and the two don't mix).

## Part 1 — Lichess, through the plugin (nothing should have changed)

Run 2026-12-21 against the real lichess.org, with two test accounts: the app's test window signed in as A with a token
from the environment (never in QML), B played by a script on cues (a one-off harness, not in the repo: the tests'
rule is that they never reach lichess.org). A casual Rapid game, then two more.

| # | Scenario | Result |
|---|---|---|
| 1 | Signed in with a token: the account is linked, its Rapid rating comes from `/api/account`, the event stream is open | OK |
| 2 | B challenges A: the bar says who, "10+0 · Casual · You play White"; Decline: the bar goes, B's side sees `challengeDeclined` | OK |
| 3 | B challenges again, Accept: the game page, "Lichess · vs B", both cards, the board not turned for White, B's rating shown (provisional with a `?`) | OK |
| 4 | Moves both ways (1. e4 e5 2. Nf3 Nc6) through lichess.org: ours posted, B's seen over the stream | OK |
| 5 | B offers a draw: the offer shows over the command bar, Decline, the game goes on | OK |
| 6 | B resigns: the result card; the game kept (kind online, 4 plies, White won), its PGN has Lichess's Site tag, Analyse is on the card | OK |
| 7 | Quick pairing 15+10 Casual: "Looking for an opponent…", B seeks the same, the game opens with B; Leave the game? → Resign (no move played: aborted, not kept) | OK |
| 8 | A challenge from the app to B by name: B accepts, the game opens; Resign | OK |
| 9 | Back on Home: no challenge left, no game in progress | OK |

Not run here: Continue from Home with an unfinished game and a rematch (LI-21, LI-16, TSK-04: their own hand tests),
Chess960, a correspondence seek.

## Part 2 — rookrelay (the owner's server, `http://u-mac-10.local`)

Tokens: one-time login links give API tokens (never write one into a file of the repo). A rookrelay token must never
reach lichess.org and the other way round: the profile can hold both accounts.

1. **The server, with `curl`** (connection doc, section 4): `/x/health`, two guests, a game without a clock, a move each,
   resign. Every POST answers `{"ok":true}`.
2. **Link:** a new profile, Profile page → rookrelay's "Connect…" → the address field (`http://u-mac-10.local`), "Advanced: use an API token",
   paste, Link; or "Play as a guest". The account row names the server.
3. **The Online page's "Play on" switch** shows both servers when both accounts are linked, and remembers the choice after
   a restart. Quick pairing's tiles, the clock picker and the challenge card show only what rookrelay allows (no
   Chess960, no days per move; every clock of its list, Bullet and Blitz too).
4. **A link game:** "Challenge a friend" gives a link on the server's address; a second player (a browser, `curl`, or
   the second profile) joins; moves both ways; each colour.
5. **Quick pairing:** a casual tile (a guest cannot play rated: the card says why) paired with a second player.
6. **A named challenge** to a player of the server (an account's name; a guest by id), accepted, declined.
7. **Rejoin:** a pasted game id or link opens the game; Continue lists it; the moves are there.
8. **The extra lines:** `clockPaused` stops the clock; `opponentLeft` gives the message with the time left, and 60 s later
   Claim victory.
9. **No chat** on rookrelay (the button is not shown).
10. **Both signed in (LI-21):** Home's challenge bar and Continue list show the games and challenges of **both** servers;
    a token goes only to its own server (watch the server's log: no Lichess token; lichess.org never sees the other).
11. A revoked token: "sign-in expired" for that server only.

Write the result under each line: **OK**, or what happened, with the time (the app's log: *Settings → About → Open log
folder*).
