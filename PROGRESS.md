# Active Handover

- **Last completed:** LI-08 (chat) built and checked live on lichess.org (#284-#289; its tickets BL-46, LI-29 filed), LI-18 step 6's hand tests run live on lichess.org and rookrelay (#291, #292; BL-47, LI-30 filed), a flaky `tst_games` Copy link test retried (#293).
- **Current focus:** None active. Waiting on the owner: close LI-08 (its part 2's 9, 11, 12 can't be run with ordinary accounts)? Close LI-18 (not run on rookrelay: the Profile page's link form, rejoin / Continue, `clockPaused` / `opponentLeft`, a revoked token, Continue across both)? LI-28, LI-16, LI-09, TSK-04: live runs possible with the test accounts, then ask before closing each.
- **Next up:** BL-47 (rookrelay refuses Resign before a move: abort instead; a small fix), then the live runs above. Owner's calls: BL-46 (open chat covers the board when narrow), LI-30 (does rookrelay mean to serve chat?). When the release comes: BL-42, BL-41's list.
- **Active gotchas:**
  - Live runs against lichess.org / rookrelay use the owner's test tokens in `C:\Users\vital\lichess-test-tokens.txt` and `rookrelay-test-tokens.txt` (`TEST_USER_A` / `_B`, never printed or committed); a one-off harness (a temporary `TestSetup` hook and a script playing B), reverted after each run: the tests' rule is that they never reach a real server. A rookrelay event stream repeats every game already running: ignore those.
  - `.tasks/archive/_unmatched-progress.md`: 7 old log entries that match no ticket, for the owner to file or drop.
  - Screenshots in a real window time out while the screen is off: `-Offscreen`. `test-results\baselines` (local) are stale (see the `run-chess-app` skill).
  - A plugin of another `coreVersion` is skipped ("plugin skipped: coreVersion …" in the log): it is 5 since LI-08; build the solution again.
  - The installer ships `online\RookrelayOnline.dll` too (its default address is a server on the same PC): ask the owner before a release whether it goes out.
  - The owner's rookrelay server: `http://u-mac-10.local`; its login links work once.
