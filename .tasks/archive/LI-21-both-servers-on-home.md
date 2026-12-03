---
id: LI-21
title: "Home's challenges and Continue list from every online server"
type: task
status: done
priority: medium
---

# LI-21 Home's challenges and Continue list from every online server

Found in LI-18 step 5b (2026-12-01). With two server plugins (Lichess, rookrelay) a profile can be linked to
both, but the app shows one server at a time: `Online.current`, the server chosen on the Online page
(`OnlineHub::setCurrent`, remembered in `AppSettings.onlineServer`).

What that leaves out, as the plan (`docs/LI-18-OnlineServersPlan.md`, "The plugin interface and `OnlineHub`")
wanted it:

- **Challenges:** the challenge bar, Home's challenge count and the Online page's list read
  `Online.current.incomingChallenges`. A challenge on the other server is not seen (and not sounded) until the
  player switches to it on the Online page. Both clients keep their event streams open, so the challenge is
  there: only not shown.
- **Continue:** Home's Continue card and the Continue list read `Online.current.ongoingGames`: the other server's
  unfinished games are listed only on its Online page.

Wanted: `OnlineHub` gathers `incomingChallenges` and `ongoingGames` of every client, each row with its `server`
id; the bar, Home and the Continue list show them all; Accept and Continue go to the row's server
(`ChessConnector.acceptChallenge(serverId, id)`, `continueOnlineGame(serverId, gameId)`: make that server
current first, as a game that starts on another client does now in `ChessConnector::connectOnlineClient`).

## Resolution

### 2026-12-03 — done (branch: features/bothServersOnHome_031226)
- `OnlineHub`: every client's `incomingChallenges` and `ongoingGames` together (by the servers' order, each row with
  `server` and `serverName`), `ongoingGamesLoading`, `ongoingGamesErrors`, `refreshOngoingGames()`,
  `challengeReceived(serverId, id)`.
- `ChessConnector`: `acceptChallenge(id, server)` and `continueOnlineGame(id, server)` make that server current
  first (`useOnlineServer`), refused while an online game goes on (its signals come from the current client);
  `continueOnlyGame()` decides on every server's games.
- QML: the challenge bar (Accept, Decline, Hide, Open on, "on rookrelay" for another server's; Accept hidden for
  another server's during an online game), its sound and taskbar flash, Home's Continue and Play online cards, the
  Continue list (cards with their server, Refresh of all) read the hub. The Online page stays its server's.
- Tests: `OnlineHubTests::EveryServersChallengesAndGames` (ChessQtTests, 12/12 OnlineHub tests pass);
  `tst_rookrelay` test_4c (both signed in, the Online page on rookrelay: Lichess's challenge in the bar and on
  Home, sounded; both servers' games in the Continue list; Continue and Accept play on Lichess). All 16 UI test
  files pass (Release). Offscreen dark scenes: no change beyond LI-25's and LI-27's known ones.