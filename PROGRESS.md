# Active Handover

- **Last completed:** BL-45 (`bugs/smoothPieces_301126`): the board's pieces (and the dragged piece, the promotion choices) are decoded at their drawn size (`sourceSize`), no longer a ~300 px picture shrunk on the GPU with jagged outlines on a big board.
- **Current focus:** None. BL-41's release decisions wait until the owner says it's time to prepare the release: don't ask before. BL-28 waits for a next occurrence in CI.
- **Next up:** LI-18 step 5; when the release comes: BL-42 (the owner's hand tests, four sessions) and BL-41's list (README, signing, version).
- **Active gotchas:**
  - `tst_lichess` test 22 fails in a local Release run (on `develop` too, GitHub's Debug run passes): BL-44.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off (popup scenes too): `-Offscreen`. Local baselines are stale (e.g. `settings`, `about`; `starting`, `timing`, `levels`, the message, challenge and profile scenes renewed from `develop` on 2026-11-22); `lichess-result` / `lichess-new-opponent` now show the rating change (LI-20); new scenes without one: `pieces`, `game-chessnut`, `game-obsidian` (BL-43; `settings` changed: the Pieces row), `capture`, `capture-ep`, `premove-capture`, `online-game-menu`, `lichess-result`, `lichess-new-opponent`, `games-lichess`; `games-empty`'s line changed (LI-14); the `profile*` scenes changed (LI-18 step 4). `-Offscreen` pictures of the move list or a captured strip differ from older ones (their figures now drawn). BL-45 changed every board scene's piece outlines: the local `-Offscreen` and light baselines are `develop`'s of 2026-11-30, before it (accept the board scenes with `-Update` once it is merged).
  - An old `x64\<config>\LiChessConnector.dll` from before LI-18 step 3 may still lie beside the exe: unused (the plugin is `online\LichessOnline.dll`). "plugin skipped: coreVersion …" in the log = a stale plugin: build the solution again.
  - A rookrelay server for LI-18's hand tests: the owner's local one (ask for its address; the connection doc, section 2).
