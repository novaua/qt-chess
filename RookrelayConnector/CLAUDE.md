# RookrelayConnector/

Viger Chess (ex. rookrelay, the working name), our own online server, as a plugin (LI-18 step 5b, plan `docs/LI-18-OnlineServersPlan.md`; the
server's side: `docs/rookrelay/chesspp-connection.md`): `x64\<config>\online\RookrelayOnline.dll`, Qt Core +
Network, on `OnlineCore` (`OnlineCore/CLAUDE.md`: `OnlineClient` does all the playing; rookrelay answers Lichess's
Board API with the same paths and JSON). Here only what rookrelay does its own way. Its tests:
`ChessQtTests/RookrelayTest.cpp` (against `FakeLichess`), the UI tests' `tst_rookrelay` (`FakeRookrelay`).

## Files
- `RookrelayServer` — rookrelay's `OnlineServer`: id `rookrelay` (accounts, kept games and settings are stored under it),
  name "Viger Chess" (LI-31: what the player reads, in messages and titles); its address is the account's (made
  for one by `createServer(address)`, `OnlineServer::normalAddress`; the default `http://127.0.0.1:3000`, a server
  on this PC), the same for the API, the flairs and the game pages; its links `<address>/<id>[/white|/black]`
  (`gameIdFromUrl` / `colorFromUrl` take that shape on any host: the server writes its links with its own web
  address, which may not be the one it is called by); `profileUrl`: `<address>/@/<name, escaped>` (LI-32; an
  account's: a guest has no page, which the caller checks); `isUsername`: letters and marks of any alphabet too
  (LI-34); `traits()`: a token (`<address>/me`) or a guest, no
  browser sign-in, the address the player's, every clock of `clocks()` (Bullet and Blitz too), standard chess
  only, no correspondence, guests casual only, game pages without analysis, no rematch offers, chat (LI-30: the players' only, no lines of its own; with a guest in the game the nine
  phrases only, `ChessConnector::chatPhrasesOnly`), `retryAfter` (LI-38: its database restarts for a few seconds), `bots` (LI-39), `seekWishes` (LI-40), `tv` and `siteTheme` (LI-41); `canPlay`: any
  speed (its "correspondence" is a game without a clock, as Lichess names one: no days per move there, LI-23);
  its 429 wording ("Viger Chess allows 120 searches an hour…").
- `RookrelayAuth` — its `OnlineAuth`: `GET /x/health` first ("No Viger Chess server at <address> (…)"), then a guest
  (`POST /x/guest`: token, name "Player", kind "guest") or a pasted token (`GET /api/account`, kind "user" unless
  it says otherwise); `startLogin` fails at once.
- `RookrelayPlugin` (`rookrelay.json`: id `rookrelay`, order 20) — the plugin `OnlineHub` loads: `createServer`.

## Invariants
- Nothing here plays: a Board API behaviour goes into `OnlineClient`; only what rookrelay does otherwise here.
- Nothing includes this folder's headers or links the plugin: `ChessGui` and `ChessGuiTests` only build it
  (`LinkLibraryDependencies` false); `ChessQtTests` compiles `RookrelayServer` and `RookrelayAuth`.
  `scripts\Check-OnlineIsolation.ps1` checks it.
- A token is checked only at the address it will be used at: `RookrelayAuth` asks its own server's address only.
