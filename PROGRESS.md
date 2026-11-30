# Active Handover

- **Last completed:** LI-18 step 4's review fixes; BL-45 (smooth pieces, #271).
- **Current focus:** LI-18 step 5a (`features/li18ServerTraits_301126`): the servers' traits, the server's name in the wording, C4 (`clockPaused`, `opponentLeft`). Built, unit and UI tests pass (Debug); the screenshot comparison with `develop` is still to run.
- **Next up:** LI-18 step 5b: the rookrelay plugin, its sign-in and address, the Online page's server switch, two clients in `ChessConnector`, `FakeBoardApi`'s rookrelay mode. Then step 6. When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `tst_lichess` test 22 fails in a local Release run (on `develop` too, GitHub's Debug run passes): BL-44.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` = `develop`'s 141 scenes of 2026-11-30 (Debug, offscreen, after BL-45).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5a raised it to 3; build the solution again.
  - A rookrelay server for LI-18's hand tests: the owner's local one (ask for its address; the connection doc, section 2).
