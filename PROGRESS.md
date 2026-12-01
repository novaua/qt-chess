# Active Handover

- **Last completed:** LI-18 step 5a (#272): the servers' traits, their name in the wording, C4.
- **Current focus:** LI-18 step 5b (`features/li18Rookrelay_011226`): the rookrelay plugin (`RookrelayConnector`), its guest / token sign-in at the player's address, the Online page's server switch, `ChessConnector` on every client. Built, unit and UI tests pass (Debug); screenshots differ from `develop`'s only where 5b shows something new (and today's date). PR open.
- **Next up:** LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`), close. LI-21 (both servers' challenges and Continue on Home). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` = `develop`'s 141 scenes of 2026-11-30 (Debug, offscreen, after BL-45): after 5b is merged, retake them (`-Update`).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: the owner's local one (ask for its address; the connection doc, section 2).
