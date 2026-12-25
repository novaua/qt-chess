# LI-15 — My recent Lichess games, from the server: plan and hand tests

Built with the default decisions below (the owner reviews them with the PR).

## Decisions

| Question (the ticket) | Decision | Why |
|---|---|---|
| Where | A **Recent games** card on the Online page, folded at each opening, above "Challenge a friend" | The page has the account and the server switch already; the Games page stays what is kept on this computer |
| When the server is asked | Once the card is unfolded; then the pages stay until a game ends there, the account changes, or Refresh | Lichess limits the export |
| Does Open keep the game | **No**: it is only replayed | Keeping it could push the oldest kept game out ("Games kept") by a mere look |
| Analyse | Keeps it, as `lichess-<id>`; from then on the card opens the kept one | An analysis is stored on a record |
| A game older than every kept one | Analyse says that it can't be kept, and where to keep more | It would be trimmed at once |
| Variants Chess++ doesn't play | Listed, "Open on lichess.org" | |
| Aborted games, games without a move | Not listed | |
| Offline, an error | The card says so; the list loaded before stays | |
| Not linked | The page shows its account card, as before | |
| rookrelay | No card (`OnlineTraits::recentGames` false): its connection document has no such list | |

## The request

`GET /api/games/user/<name>?max=10&finished=true&moves=true&tags=false&lastFen=true`, `Accept: application/x-ndjson`; More adds
`until=<the last one's createdAt - 1>`. Unlike `gameFull`: the clock is in seconds, a player's name is in `user`, the moves are
SAN (`Chess::SanReader` reads them, only when a game is opened).

**Not run against lichess.org yet** (hand test 1). On 2026-12-25 a call with `curl` and no token answered 404 for two accounts that
exist. Lichess's source says why: this export refuses crawlers and http tools by their name (`curl` among them, `HttpFilter`), but
never a call with a token (`CtrlFilters.NoCrawlers`). The app always sends the player's.

## Hand tests (a real Lichess account)

1. Online page, unfold Recent games: the last ten finished games, the same as on the account's page on lichess.org, newest first,
   with the right results, clocks and final positions.
2. More: the next ten, none twice or missing.
3. Open one: the moves are the game's; Home; the Games page doesn't have it.
4. Open one, Analyse: it is on the Games page then, with its analysis.
5. Play a game to its end, open the Online page and unfold the card: the game is the first one.
6. A Chess960 game opens from its own start position.
