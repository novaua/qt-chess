# Active Handover

- **Last completed:** LI-18 step 5b (#273): the rookrelay plugin, the Online page's server switch.
- **Current focus:** None. 5b checked against the owner's rookrelay server (`http://u-mac-10.local`, accounts Robot1 and G-Master1): token and guest sign-in, link games (friend and anonymous), a named challenge, quick pairing Blitz, offers, rematch, all in the app too; one bug: LI-22 (a rated game's rating change).
- **Next up:** LI-22 (small), then LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`), close. LI-21 (both servers' challenges and Continue on Home). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` = `develop`'s 141 dark scenes of 2026-12-01 (Debug, offscreen, after LI-18 step 5b).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: `http://u-mac-10.local` (API and pages on one address); its login links work once.
