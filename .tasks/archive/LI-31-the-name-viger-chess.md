---
id: LI-31
title: "The name Viger Chess (ex. rookrelay)"
type: task
status: done
priority: medium
---

# LI-31 The name Viger Chess (ex. rookrelay)

The owner's server is now called **Viger Chess**, "V Chess" where there is little room; "rookrelay" was a working
name. Its update doc's U5 (`docs/rookrelay/chesspp-update-211226.md`).

**Change** what the player reads: `RookrelayServer::name()` and `seekRateLimitMessage()` (`RookrelayServer.h`),
`name` in `RookrelayConnector/rookrelay.json`, the four messages in `RookrelayAuth.cpp` (e.g. "No rookrelay server at
…"), the tests that compare the name (e.g. `tst_rookrelay.qml:108`, "rookrelay · vs Friend"), the screenshots that
show it, and the docs where the player's text is quoted.

**Keep** the id `rookrelay` (`RookrelayServer::id()`, the plugin's metadata): accounts and kept games are stored
under it. Folder, class and file names can stay. The address stays the player's to type: `vigerchess.com` doesn't
serve the site yet, so it is not the default.

Related: LI-18 (the plugin), LI-30.

## Resolution

### 2026-12-21 — done (branch: features/vigerChessName_211226)

- The player reads "Viger Chess": `RookrelayServer::name()`, its 429 wording, `rookrelay.json`'s `name` (the Online
  page's switch, Welcome's "Play on Viger Chess as a guest"), `RookrelayAuth`'s four messages ("No Viger Chess server
  at …"). The id `rookrelay` stays (accounts, kept games, `AppSettings.onlineServer`), so do folders, classes, files.
- Welcome's sign-in buttons are named by the server's id now, `continueWith_<id>` (was `continueWith<name>`, which
  a name with a space broke); `tst_noOnline` follows.
- Tests: `tst_rookrelay` compares the new name (title, Continue card, challenge text, sign-in expired),
  `RookrelayTest` the "No Viger Chess server at" message. `RookrelayTest` + `OnlineHubTest` 20/20, every UI test
  file passed (19). Screens `welcome`, `profile`, `online` (also 640 wide) looked at: "Viger Chess" fits
  everywhere, so "V Chess" isn't used.
- Not changed: a game kept before keeps the name it was saved with (`serverName` in its file: "rookrelay"; no
  compatibility before the release); the LI-18 plan and run records quote the old name as it was.
