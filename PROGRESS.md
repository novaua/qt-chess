# Active Handover

- **Last completed:** LI-37 (bugs/challengeAccepted_231226): an accepted Unlimited or days-per-move challenge or rematch opens by itself. Before: live runs LI-09, TSK-04 (#324), LI-32 (#323), LI-16 (#322).
- **Current focus:** None. Waiting on the owner: LI-37 (0.1, 0.2) and the rest of TSK-04 in `docs/TSK-04-ManualTests.md`; LI-30's look (website, sound, colours); close LI-09? LI-08 (part 2's 9, 11, 12), LI-18 (rookrelay parts).
- **Next up:** LI-34 (names in another alphabet), LI-33 (draw and takeback limits), LI-36; BL-52..55 (BL-06's follow-ups). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - Live runs (`C:\Users\vital\chesspp-live-harness`, README there; tokens in `lichess-test-tokens.txt` / `rookrelay-test-tokens.txt`, never printed or committed): a temporary `TestSetup` hook and a script playing B, reverted after each run. Lichess limits seeks to ~6 a minute per address (both accounts share it; then 429 for ~50 s); real players take a public seek in seconds, so use a rare clock (13+7); a probe seek can be taken by a stranger: don't probe. A correspondence seek is joined, not paired: don't send one.
  - A live probe that leaves games unplayed (aborted) gets the test account a seek ban ("Too many aborts", ~10 min). A rookrelay event stream repeats every game already running: ignore those.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local) are stale (see the `run-chess-app` skill).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): it is 5 since LI-08; build the solution again.
  - The installer ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - The owner's rookrelay server: `http://u-mac-10.local`; its login links work once.
