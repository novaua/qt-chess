# Active Handover

- **Last completed:** LI-21 (`features/bothServersOnHome_031226`): Home, the challenge bar and the Continue list show every server's challenges and unfinished games; Accept / Continue make that server current.
- **Current focus:** None.
- **Next up:** LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`; with both signed in, LI-21's bar and Continue too), close. LI-28 (its questions for the owner). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local): light = `develop`'s real-window scenes of 2026-12-02 (after LI-25), dark = its offscreen ones (before LI-25; LI-25 changes `draw-offer`, `messages`, `opponent-left-claim` / `-turn` at 640x560, LI-27 `online-blitz`, `online-challenge`, `online-days`); `-Screens`' real-window dark shots don't match the offscreen dark baselines.
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: `http://u-mac-10.local` (API and pages on one address); its login links work once.
