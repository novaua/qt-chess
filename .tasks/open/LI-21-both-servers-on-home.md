---
id: LI-21
title: "Home's challenges and Continue list from every online server"
type: task
status: open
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
