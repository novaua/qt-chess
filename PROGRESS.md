# Active Handover

- **Last completed:** LI-18 step 4 (`features/li18Accounts_281126`): a profile has online accounts, one per server (`users.json` `accounts`, the old `lichess…` fields migrated and still written for one release), each token bound to its server's address; the Profile page's "Online accounts" (`OnlineAccount.qml`); kept online games as kind `"online"` with `OnlineGameInfo` (old `"lichess"` records read as Lichess's); `lichess.json` an input of the plugin's moc.
- **Current focus:** LI-18 step 5 (the rookrelay plugin, its sign-in and address, the traits in QML, the Online page's server switch). LI-16: coded; its hand tests on lichess.org (`docs/LI-16-ManualTests.md`) wait for the owner, then it closes. BL-28 waits for a next occurrence in CI.
- **Next up:** LI-18 step 5; LI-15 (a plan first, against `OnlineClient`). The owner's hand tests: LI-16, LI-09 (1, 3–9).
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off (popup scenes too): `-Offscreen`. Local baselines are stale (e.g. `settings`, `about`; `starting`, `timing`, `levels`, the message, challenge and profile scenes renewed from `develop` on 2026-11-22); new scenes without one: `capture`, `capture-ep`, `premove-capture`, `online-game-menu`, `lichess-result`, `lichess-new-opponent`, `games-lichess`; `games-empty`'s line changed (LI-14); the `profile*` scenes changed (LI-18 step 4). `-Offscreen` pictures of the move list or a captured strip differ from older ones (their figures now drawn).
  - An old `x64\<config>\LiChessConnector.dll` from before LI-18 step 3 may still lie beside the exe: unused (the plugin is `online\LichessOnline.dll`). "plugin skipped: coreVersion …" in the log = a stale plugin: build the solution again.
  - A rookrelay server for LI-18's hand tests: the owner's local one (ask for its address; the connection doc, section 2).
