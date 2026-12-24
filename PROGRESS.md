# Active Handover

- **Last completed:** BL-64's PR 1 (branch `features/setupDialogs_241226`): the setup dialogs with opponent tiles and the variant and clock folded into one line; BL-66 (the levels help scrolls).
- **Current focus:** BL-64: PRs 3-7 of `docs/BL-64-UiReviewPlan.md` are left (the owner agreed to all of it). BL-52: only step 4, the UI, is left; its plan has all of the owner's answers. BL-54 (robot characters): the plan is `docs/BL-54-CharactersPlan.md`; all three steps done; the owner plays the characters (`docs/BL-54-ManualTests.md`; an Lc0 added earlier needs Check again first), then their numbers are tuned and it is closed. BL-28 waits for its next occurrence on GitHub (read `[Watchdog]` in `robot.png.log`), BL-60 for its next anywhere (`<file>.stderr.txt`, `<file>.dmp` in the results; keep that build's exe and pdb). Waiting on the owner: LI-37 (0.1, 0.2) and the rest of TSK-04 in `docs/TSK-04-ManualTests.md`; LI-30's look (website, sound, colours); LI-08 (part 2's 9, 11, 12), LI-18 (rookrelay parts).
- **Next up:** BL-52 step 4 (its setup of two robots uses `OpponentTiles` / `CharacterPicker` and `GameRules`), then BL-64's PR 3 (Online). Then BL-53, BL-55. When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - Live runs (`C:\Users\vital\chesspp-live-harness`, README there; tokens in `lichess-test-tokens.txt` / `rookrelay-test-tokens.txt`, never printed or committed): a temporary `TestSetup` hook and a script playing B, reverted after each run. Lichess limits seeks to ~6 a minute per address (both accounts share it; then 429 for ~50 s); real players take a public seek in seconds, so use a rare clock (13+7); a probe seek can be taken by a stranger: don't probe. A correspondence seek is joined, not paired: don't send one.
  - A live probe that leaves games unplayed (aborted) gets the test account a seek ban ("Too many aborts", ~10 min). A rookrelay event stream repeats every game already running: ignore those.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local) are stale (see the `run-chess-app` skill).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): it is 6 since LI-34; build the solution again.
  - The installer ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - The owner's rookrelay server: `http://u-mac-10.local`; its login links work once.
  - Windows Defender: `x64` is excluded on this PC (BL-65); test engines must stay under it and keep the name `FakeUci.exe`.
