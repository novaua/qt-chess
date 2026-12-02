# Active Handover

- **Last completed:** LI-26 (`features/firstMoveCountdown_021226`): the first move's countdown on the side to move's card (the server's `expiration`), "Game aborted: X didn't move in time"; LI-28 filed for the optional nudge.
- **Current focus:** None.
- **Next up:** LI-27 (Casual or Rated for a friend's challenge). LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`), close. LI-21, LI-28. When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local): light = `develop`'s real-window scenes of 2026-12-02 (after LI-25), dark = its offscreen ones (before LI-25); `-Screens`' real-window dark shots don't match the offscreen dark baselines.
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: `http://u-mac-10.local` (API and pages on one address); its login links work once.
