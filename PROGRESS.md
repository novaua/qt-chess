# Active Handover

- **Last completed:** BL-41 plan (`docs/mvpReleasePlan_291126`): the owner's MVP spec checked against the app (`docs/MVP-ReleasePlan.md`); new tickets BL-41 (the release), BL-42 (one hand-test pass), LI-20 (rating change on the result card); BL-04 and BL-07 closed.
- **Current focus:** LI-18 step 5 (not started). BL-41's release decisions wait until the owner says it's time to prepare the release: don't ask before. BL-28 waits for a next occurrence in CI.
- **Next up:** LI-20 (an MVP gap, small) or LI-18 step 5; when the release comes: BL-42 (the owner's hand tests, four sessions) and BL-41's list (README, signing, version).
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off (popup scenes too): `-Offscreen`. Local baselines are stale (e.g. `settings`, `about`; `starting`, `timing`, `levels`, the message, challenge and profile scenes renewed from `develop` on 2026-11-22); new scenes without one: `capture`, `capture-ep`, `premove-capture`, `online-game-menu`, `lichess-result`, `lichess-new-opponent`, `games-lichess`; `games-empty`'s line changed (LI-14); the `profile*` scenes changed (LI-18 step 4). `-Offscreen` pictures of the move list or a captured strip differ from older ones (their figures now drawn).
  - An old `x64\<config>\LiChessConnector.dll` from before LI-18 step 3 may still lie beside the exe: unused (the plugin is `online\LichessOnline.dll`). "plugin skipped: coreVersion …" in the log = a stale plugin: build the solution again.
  - A rookrelay server for LI-18's hand tests: the owner's local one (ask for its address; the connection doc, section 2).
