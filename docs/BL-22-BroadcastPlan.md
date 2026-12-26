# BL-22 — Broadcast: the game in a browser: plan and hand tests

Built with the default decisions below (the owner reviews them with the PR).

## Decisions

| Question (the ticket) | Decision | Why |
|---|---|---|
| The server | Our own, on `QTcpServer` (`BroadcastServer`), on the GUI thread | A few read-only routes; no new Qt module to install and ship |
| On or off | Settings → Broadcast, off by default; remembered | |
| Who can watch | This computer (`127.0.0.1`); "Local network" is a second choice | |
| Access on the network | A random code of 10 letters and digits begins every address, new at each start of the server | Someone else on the network can't find it by trying the port |
| **Fair play** | An online game under way is never shown, only "An online game is being played"; the whole game once it is over | A viewer could help the player, which Lichess forbids. A delay would help in long games all the same |
| Replays | Shown, at the move the player looks at | |
| Looking back in a running game | The viewers keep the live position | |
| After the game is left | Its last position and moves stay until the next one, or until the broadcast is off | |
| The end of a game | A box: "Game over", who won, how; a red square and a flag on the king that resigned or lost on time | As the app shows it |
| Pieces | Always the Chessnut set (BL-73) | The chosen set is QML's; can follow |
| Port | 8064; one in use is told in Settings | |

## Addresses (GET and HEAD only)

`/` the page; `/fen`, `/pgn` text; `/api/game` JSON (`ChessConnector::broadcastState`); `/events` the same JSON without the PGN,
as Server-Sent Events, at once and after each change; `/piece/wK.svg`. The clocks are sent when one starts, stops or changes sides: the
page counts in between.

## What protects it

- Only what the board shows: names, moves, clocks, the result. No profile, no token, no file but the page's own three and the pieces.
- `Host` must be an address or `localhost`: another web site can't read it through a name of its own (DNS rebinding). No CORS headers.
- At most 100 connections and 30 viewers; a request of at most 8 KB within 10 s.
- The page writes names only as text, under a `Content-Security-Policy` of its own files.
- Not encrypted (plain HTTP): on the local network whoever can read its traffic can read the code and the game. The code never goes into the log.

## Hand tests

1. Settings → Broadcast on, Open: the browser shows the board. Play vs the robot with a clock: moves, clocks, check and the result follow.
2. Two-player game as Black below, a takeback, a promotion, a rematch: the page follows; Flip board turns it. Resign: the box says who won, the loser's king has the flag.
3. Local network: Windows' firewall asks, allow it for private networks; open the address on a phone in the same Wi-Fi. If it
   can't connect, compare the address with `ipconfig` (a VPN or virtual adapter can be taken for the network).
4. Turn the broadcast off with the page open: it says that it isn't connected; on again (this computer): it goes on by itself.
5. A Lichess game: nothing but the notice until it is over, then the whole game.
6. The page in a light and a dark browser.
