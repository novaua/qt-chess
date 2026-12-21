---
id: LI-18
title: "Online servers as plugins: Lichess and rookrelay"
type: task
status: in_progress
priority: high
---

# LI-18 Online servers as plugins: Lichess and rookrelay

The owner (2026-11-27): play online on **rookrelay**, our own server, as on Lichess: challenge a friend, quick
pairing, the game itself. rookrelay answers Lichess's Board API with the same paths and JSON
(`docs/rookrelay/chesspp-connection.md`). Most of the code is shared; what differs is kept apart; "a
plugin-like solution, so the Lichess or the rookrelay connector could be removed without breaking the others."

**Plan:** [`docs/LI-18-OnlineServersPlan.md`](../../docs/LI-18-OnlineServersPlan.md): an `OnlineCore` DLL (the
Board API client, shared), one Qt plugin per server (`LichessOnline`, `RookrelayOnline`) for what differs (addresses,
sign-in, links, clocks, variants, pages, wording, as *traits*), an `OnlineHub` that loads them, accounts per server
in a profile with the token bound to its server's address. Six steps, one PR each; steps 2 and 3 change no
behaviour. Its "To decide" list waits for the owner.

Replaces the connection doc's C1 (`--server`, one server per data folder); its C2–C4 are parts of step 5.

Related: TSK-13 (fast games on a service of our own), LI-15, LI-01B.

## Resolution

### 2026-11-27 — step 2: OnlineCore extracted (branch: features/li18OnlineCore_271126)

- New DLL `OnlineCore`: `LichessClient` → `OnlineClient`, `LichessStream` → `OnlineStream`, `LichessPlayer` →
  `OnlinePlayer` (moved with `git mv`), and the interfaces `OnlineServer` and `OnlineAuth`. The client asks its
  server for the addresses, the links, `canPlay` / `playsVariant`, the seek's 429 wording and its name in the
  messages ("Lichess didn't answer" and the rest read as before).
- `LiChessConnector` keeps Lichess's own: `LichessServer`, `LichessAuth` (now an `OnlineAuth`), and `LichessClient`
  (an `OnlineClient` with a `LichessServer`: the app's and the tests'). `UserManager` signs in through the
  server's `createAuth` (`setOnlineServer`).
- ChessGui's C++ uses the `Online…` types; QML, `ChessConnector`'s `Lichess…` members and the singleton's name
  are step 3's (the plan's table says so now). `OnlineCore.dll` in `release.yml`, `Build-Installer.ps1`,
  `Test-Installer.ps1`.
- Checked: the solution builds in Debug and Release without warnings; ChessQtTests 359/359 (Debug); UI tests
  (Debug) 13 files, 0 failed. Screenshots not compared: no QML changed, and the messages read as before.

### 2026-11-27 — step 3: the servers as plugins (branch: features/li18OnlinePlugins_271126)

- `OnlineHub` (OnlineCore, QML singleton `Online`) loads the server plugins (`OnlineProviderPlugin`, metadata
  `{ id, name, order, coreVersion }`) from the folder "online" beside the app; one `OnlineClient` each,
  `current` the first by order. Lichess is the plugin `online\LichessOnline.dll` (`LichessPlugin`,
  `lichess.json`): ChessGui and ChessGuiTests build it but link nothing of it; ChessQtTests compiles the classes
  it tests.
- QML: `LichessClient` → `Online.current`, null without a plugin: the window, Home, the command bars and the game
  page read it null-safe; Play online, Welcome's Continue with Lichess and the profile's Lichess section hide
  by `Online.available`. `ChessConnector`: `setOnlineClient`, `onOnline*`, `OnlineGameUrl`. The profile's
  Lichess token goes only to the `lichess` client (`AppServices::lichessAccountClient`) until step 4.
- Without the plugin: the app plays locally, the profile's Lichess account and kept Lichess games stay
  (`tst_noOnline`, `// ui-test-online: none`). Screenshot mode needs it (exit code 5).
- `scripts\Check-OnlineIsolation.ps1` (run by `Run-UiTests.ps1`, so by GitHub): no plugin header outside its
  folder (but ChessQtTests), no plugin on another project's include path or link. Checked that it catches both.
- Deployed as `deploy\online\*.dll` (`release.yml`, `Build-Installer.ps1`; `Test-Installer.ps1` checks it).
- Checked: Debug and Release build without warnings; ChessQtTests 359/359, then the new `OnlineHubTest` 7/7; UI tests
  (Debug) 14 files: all passed; `tst_games` test 10 (Copy link) failed once while the tests DLL was being
  compiled beside it, then passed twice alone. Screenshots: all 137 scenes of `-Scene all`, offscreen, identical
  to `develop`'s taken just before (one 0.004 % antialiasing speck on `online-challenge`).

### 2026-11-29 — step 4: accounts per server (branch: features/li18Accounts_281126)

- `UserManager`: a profile has online accounts, at most one per server (`users.json` `accounts`: server, address,
  encrypted token, username, kind, expired, ratings); each token is bound to the address it was linked at
  (`accountToken(server, address)`: "" for any other). The old `lichess…` fields are read as Lichess's account at
  lichess.org and still written for one release. QML: `accounts`, `currentAccount`, `linkAccount`,
  `createUserWithAccount`, `unlinkAccount`, `linkFailed(server, error)`; never a token.
- `AppServices::updateTokens`: each account's token goes to its own server's client only.
- `OnlineServer`: `profileUrl`, `tokenHint`; `OnlineHub::CoreVersion` 2 (`lichess.json` too).
- `GameLibrary`: a kept online game is kind `"online"` with `OnlineGameInfo` (server id and name, page, id), so it
  lists, replays and links without its plugin; old `"lichess"` records are read as Lichess's. `GamePgn` writes
  its server's Site.
- QML: the Profile page's "Online accounts" (`OnlineAccount.qml`, one per loaded server); Welcome, Home, Online,
  the games pages and the profile picker read `currentAccount`.
- `LiChessConnector.vcxproj`: `lichess.json` is now an input of the plugin's moc. Before, a changed JSON left an
  incremental build's plugin with the old metadata (a Release plugin still at coreVersion 1, skipped by the hub).
- Checked: Debug and Release build without warnings; ChessTests 165/165, ChessQtTests 371/371 (5 new: the old
  fields migrated and still written, a token only for its server and address, `currentAccount` following the
  server, linking without the server, an old `"lichess"` record); UI tests (Debug) 14 files: all passed (`tst_profiles`:
  the accounts section). Screenshots: 140 offscreen `-dark` scenes against `develop`'s of 2026-11-27: only the
  three `profile*` scenes changed (the new section: linked, expired, none); 0.003–0.015 % specks on
  `continue-list*`, `play-from-here*` and `replay*` are today's date.

### 2026-11-29 — review fixes for steps 2–4 (branch: bugs/li18ReviewFixes_291126)

- From `/code-review` of LI-18's PRs: `OnlineHub` skips a plugin whose server's `id()` isn't its JSON's id, and an
  id that isn't lowercase letters and digits or is a local statistics kind (`guest`, `user`, `computer`,
  `online`, `earlier`); an import clears any token written into the file (the account asks to reconnect);
  another account linked on the current server, or unlinking it, drops the waiting challenge (it was the old
  account's).
- The owner (2026-11-29): no old formats are written for an older Chess++ before the first public release.
  `users.json` and exports no longer write the `lichess…` fields (still read: a `users.json` from before step 4
  becomes `accounts`); kept online games stay kind `"online"` only.
- Checked: Debug and Release build without warnings; ChessQtTests 375/375 (4 new: a server id not the JSON's,
  ids not a word or reserved, the waiting challenge dropped, a token in an imported file; the migration and
  export tests now check that the old fields aren't written); UI tests (Debug) 14 files: all passed.
- Left for step 5: the "lichess.org" / "Lichess" wording that is now any server's (More's Open on / Analysis
  items, Home's online card, `OngoingGamesRefresh`, `ChessConnector::onOnlineGameStarted`). Then step 6.

### 2026-11-30 — step 5a: the servers' traits, wording and C4 (branch: features/li18ServerTraits_301126)

- Step 5 is split in two PRs (the owner, 2026-11-30): 5a here, Lichess users see no change; 5b the rookrelay
  plugin, its sign-in and address, the Online page's server switch, two clients in `ChessConnector`,
  `FakeBoardApi`'s rookrelay mode, the Welcome page's and Settings' sign-in wording.
- `OnlineTraits` (OnlineCore, a `Q_GADGET`): what a server allows (sign-in kinds, fast speeds, clocks, variants,
  correspondence, guests rated, game and analysis pages, rematch offers); `OnlineServer::traits()`,
  `playsVariant` now from its variants; `webUrl` and `gameUrl` for QML. `CoreVersion` 3 (`lichess.json` too).
- QML decides by the traits and says the server's `name` / `webHost` instead of a fixed "Lichess" /
  "lichess.org": the Online page, Quick pairing's tiles, the Seek dialog, the clock and variant pickers (Days per
  move and Chess960 only where the server has them), the challenge bar and dialog, Home, the Continue list, the
  leave dialogs, the connection messages, the game page's and the library's Open on / analysis items.
  `ChessConnector`: `GameServer`, `OnlineGameHost`; a refused game's "Open it on <host>".
- The connection doc's C4 in `OnlineClient`: `clockPaused` stops the clock; `opponentLeft` → a short message
  with the time the game ends for the player ("… can play again" when taken back).
- Checked: Debug builds without warnings; ChessQtTests 382/382 (3 new: Lichess's traits, a paused clock,
  `opponentLeft`); UI tests (Debug) 15 files: all passed (`tst_lichess` test 07b new: `opponentLeft` through
  `FakeLichess.sendGameLine`). Screenshots: all 141 scenes of `-Scene all` (Debug, offscreen) against
  `develop`'s taken just before: the same, but for today's date in 12 (the clock passed midnight between the
  runs: `continue-list*`, `play-from-here*`, `replay*`, `profile*`) and `leave-online`, whose dialog said "goes
  on at  and" without an online game: the leave texts now take the game's server, else the current one (fixed,
  equal again).

### 2026-12-01 — step 5b: rookrelay (branch: features/li18Rookrelay_011226)

- New plugin `RookrelayConnector` → `online\RookrelayOnline.dll` (`RookrelayServer`, `RookrelayAuth`,
  `rookrelay.json`, order 20): its address is the account's (default `http://127.0.0.1:3000`), a guest
  (`/x/health`, then `/x/guest`) or a token, links `<address>/<id>[/white|/black]` (pasted ones of any host), every
  clock of its list, standard chess, no correspondence, guests casual, game pages without analysis.
- OnlineCore (`CoreVersion` 4): `OnlineAuth::startGuest`, `loginSucceeded(token, username, kind)`;
  `OnlineServer::normalAddress`, `apiUrl` for QML; `OnlineClient::setServer` (the same client at another
  address); `OnlineHub`: `setCurrent` (the Online page's switch), `createServer(id, address)`,
  `setAddress(id, address)`, one seek across the servers.
- ChessGui: `UserManager::linkAccount(server, "browser" | "token" | "guest", token, address)`,
  `createUserWithAccount(server, method, address)`, `setServerSource` (the hub's); a first run's guest is always a
  new profile. `AppServices::updateTokens` puts a client at its account's address first. `ChessConnector::
  setOnlineHub`: every client connected, heard only from the current one; a game starting on another makes it
  current.
- QML: the Online page's "Play on" switch (`AppSettings.onlineServer`, restored at start); Welcome: a button per
  server (browser or guest, with the address); the profile's account row by its traits (address field and plain
  HTTP warning, Play as a guest, the token without Advanced where there's no browser sign-in); a guest has no
  Rated choice; the Custom seek takes only a server's clocks; the library names the servers the profile uses;
  Settings' wording.
- Build and ship: the solution, ChessGui and ChessGuiTests build the plugin (not linked); `release.yml`,
  `Build-Installer.ps1`, `Test-Installer.ps1`, `Run-UiTests.ps1`, `Check-OnlineIsolation.ps1` know it.
- Not done here, filed: LI-21 (Home's challenges and Continue list from both servers at once; today the current
  server's only). `FakeLichess` keeps its name (its rookrelay mode is `FakeRookrelay` in the UI tests). The web
  address is the API's: a server on this PC that serves its pages elsewhere (`localhost:4321`) gets "Open on"
  links to the API's port; pasted links of its pages join.
- Checked: Debug builds without warnings; ChessQtTests 391/391 (9 new: `RookrelayTest` 7, `OnlineHubTest` 2);
  UI tests (Debug) 16 files: all passed (`tst_rookrelay` new: a guest at `FakeRookrelay`'s address, the switch,
  a casual Blitz seek, a challenge game kept with its link; `tst_games`' filter says "Lichess" again with both
  plugins; `tst_noOnline` reads no Welcome button).

### 2026-12-21 — step 6, the Lichess half run by hand (branch: docs/li18LichessLive_211226)

- Against the real lichess.org with two test accounts (a one-off harness, not committed): signed in through the plugin, a challenge declined and one accepted, moves both ways, a draw offer declined, the opponent's resignation (the game kept, its PGN, Analyse), quick pairing, a challenge by name: all 9 scenarios OK (`docs/LI-18-ManualTests.md` part 1).
- Left: the rookrelay half (part 2: the owner's server and its tokens) and both signed in together (LI-21's bar and Continue list); then close.
