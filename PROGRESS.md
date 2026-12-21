# Active Handover

- **Last completed:** the live runs of LI-16, LI-09 and TSK-04 on lichess.org with the two test accounts (docs/liveRunsLi16Li09Tsk04_211226): results in `docs/LI-16-ManualTests.md`, `docs/LI-09-ManualTests.md`, `docs/LichessRematchPlan.md` §5 and each ticket's `## Resolution`. Before: BL-46 (#298).
- **Current focus:** None. Waiting on the owner: close LI-16 (all five scenarios OK, Lichess's lobby side of 2 not seen)? Close TSK-04 (4 and 6 not run)? LI-09 (1, 5 and the lobby-list parts not run: they need lichess.org in a browser)? Also LI-08 (part 2's 9, 11, 12) and LI-18 (rookrelay parts).
- **Next up:** BL-48 (Claim victory offered ~5 s before Lichess takes it), low. Owner's call: LI-30 (does rookrelay mean to serve chat?). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - Live runs (`C:\Users\vital\chesspp-live-harness`, README there; tokens in `lichess-test-tokens.txt` / `rookrelay-test-tokens.txt`, never printed or committed): a temporary `TestSetup` hook and a script playing B, reverted after each run. Lichess limits seeks to ~6 a minute per address (both accounts share it; then 429 for ~50 s); real players take a public seek in seconds, so use a rare clock (13+7); a probe seek can be taken by a stranger: don't probe. A correspondence seek is joined, not paired: don't send one.
  - A live probe that leaves games unplayed (aborted) gets the test account a seek ban ("Too many aborts", ~10 min). A rookrelay event stream repeats every game already running: ignore those.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local) are stale (see the `run-chess-app` skill).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): it is 5 since LI-08; build the solution again.
  - The installer ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - The owner's rookrelay server: `http://u-mac-10.local`; its login links work once.
