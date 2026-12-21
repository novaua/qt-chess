---
id: TSK-04
title: "Lichess rematch: live test with two Lichess accounts"
type: task
status: open
priority: medium
---

# TSK-04 Lichess rematch: live test with two Lichess accounts

<!-- migrated from TASKS.md:54 (In Progress) -->

- [ ] Lichess rematch: live test with two Lichess accounts — direct rematch accept / decline / cancel, `opponentGone` + Claim victory (scenarios in [`docs/LichessRematchPlan.md`](docs/LichessRematchPlan.md) §5)

## Resolution

### 2026-12-21 — live run on lichess.org with two test accounts (branch: docs/liveRunsLi16Li09Tsk04_211226)
- A on a Debug build of `develop` (with a temporary hook, uncommitted), B a script on the Board API. Results in
  `docs/LichessRematchPlan.md` §5 ("Live run, 2026-12-21"): 1 accept (colours swapped), 2 decline (banner, card stays),
  3 cancel while waiting, 7 Esc withdraws the challenge: all OK. 4 (anonymous opponent), 5, 6 not run.
- `opponentGone` arrives 13–18 s after the opponent's stream closes; Claim victory works but the first claim, at the
  app's 0, was refused and the next one 5 s later accepted: filed BL-48.
- Left: the owner's say whether TSK-04 is closed with 4 and 6 not run.
