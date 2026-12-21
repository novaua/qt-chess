# Active Handover

- **Last completed:** LI-08 plan (`docs/li08ChatPlan_211226`), docs only. Before it: LI-28 (`features/firstMoveNudge_031226`): 20–40 s of silence before the player's first online move: the pieces that can move wiggle, the low-time sound, the taskbar flash; once per game.
- **Current focus:** LI-08 (chat): the plan `docs/LI-08-ChatPlan.md` (branch `docs/li08ChatPlan_211226`, PR #284) is decided; merge it, then step 1 (needs the owner's recording of one real two-account game, with the chat after its end). LI-28: the owner sees it once on lichess.org, then close.
- **Next up:** LI-18 step 6: hand tests on lichess.org and on the owner's rookrelay server (`docs/LI-18-ManualTests.md`; with both signed in, LI-21's bar and Continue too), close. When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local): light = `develop`'s real-window scenes of 2026-12-02 (after LI-25), dark = its offscreen ones (before LI-25; LI-25 changes `draw-offer`, `messages`, `opponent-left-claim` / `-turn` at 640x560, LI-27 `online-blitz`, `online-challenge`, `online-days`); `-Screens`' real-window dark shots don't match the offscreen dark baselines.
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): step 5b raised it to 4; build the solution again.
  - The installer now ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - A rookrelay server for LI-18's hand tests: `http://u-mac-10.local` (API and pages on one address); its login links work once.
