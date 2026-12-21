---
id: LI-31
title: "The name Viger Chess (ex. rookrelay)"
type: task
status: open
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
