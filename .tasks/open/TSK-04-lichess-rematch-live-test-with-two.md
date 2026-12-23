---
id: TSK-04
title: "Lichess rematch: live test with two Lichess accounts"
type: task
status: open
priority: medium
---

# TSK-04 Lichess rematch: live test with two Lichess accounts

<!-- migrated from TASKS.md:54 (In Progress) -->

- [ ] Lichess rematch: live test with two Lichess accounts — direct rematch accept / decline / cancel, `opponentGone` + Claim victory (scenarios in [`docs/LichessRematchPlan.md`](docs/LichessRematchPlan.md) §5); the hand tests left: [`docs/TSK-04-ManualTests.md`](../../docs/TSK-04-ManualTests.md)

## Resolution

### 2026-12-21 — live run on lichess.org with two test accounts (branch: docs/liveRunsLi16Li09Tsk04_211226)
- A on a Debug build of `develop` (with a temporary hook, uncommitted), B a script on the Board API. Results in
  `docs/LichessRematchPlan.md` §5 ("Live run, 2026-12-21"): 1 accept (colours swapped), 2 decline (banner, card stays),
  3 cancel while waiting, 7 Esc withdraws the challenge: all OK. 4 (anonymous opponent), 5, 6 not run.
- `opponentGone` arrives 13–18 s after the opponent's stream closes; Claim victory works but the first claim, at the
  app's 0, was refused and the next one 5 s later accepted: filed BL-48.
- Left: what needs a browser or the app closed on purpose is written as hand tests, `docs/TSK-04-ManualTests.md` (an opponent without an account, B's Rematch click on lichess.org, restart with a rematch pending, a real tab closing). TSK-04 closes once the owner has run them or decides not to.

### 2026-12-23 — live run: the app closed with a rematch waiting (branch: docs/liveRunsLi09Tsk04_231226)
- `docs/TSK-04-ManualTests.md` 3: OK, direct and open link. Found: a direct rematch stays on Lichess about 20 s after the
  app closes (LI-36).
- Left, need a person in a browser: 1 (an opponent without an account), 2 (B clicks Rematch on lichess.org), 4 (optional,
  a real tab closed). A scripted browser can't do them: lichess.org shows it a bot check, which we don't go around.
- The owner's closing checklist: `docs/TSK-04-ManualTests.md`, "To close TSK-04".

### 2026-12-23 — the owner's run in a browser (branch: bugs/challengeAccepted_231226)
- B's Rematch click on lichess.org reaches the app, and Accept starts the game (1.2, 1.3 OK): the plan's §6 risk is answered.
- Found: LI-37 (an Unlimited challenge or rematch accepted by B didn't open in the app), fixed.
- Left: LI-37's two steps (0.1, 0.2), 1.4, 1.5, Part 2 (an opponent without an account).
