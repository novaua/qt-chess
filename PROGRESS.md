# Active Handover

- **Last completed:** LI-24 (`bugs/revokedTokenNotice_021226`): a sign-in the server refuses (401: token revoked or expired) is now the window's message on any page; `FakeLichess.revokeToken()` for the tests.
- **Current focus:** None.
- **Next up:** LI-25 (the board resizes when a takeback question shows). Then LI-26, LI-27; LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`), close. LI-21. When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` = `develop`'s 141 dark scenes of 2026-12-01 (Debug, offscreen, after LI-18 step 5b).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: `http://u-mac-10.local` (API and pages on one address); its login links work once.
