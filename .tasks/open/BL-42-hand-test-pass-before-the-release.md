---
id: BL-42
title: "One hand-test pass before the release"
type: task
status: open
priority: high
---

# BL-42 One hand-test pass before the release

For BL-41 ([`docs/MVP-ReleasePlan.md`](../../docs/MVP-ReleasePlan.md) §3–4). Many tickets are coded and wait
only for the owner's hand tests. Run them once on the release candidate (after LI-20), grouped by what each
session needs. A failure gets its own bug ticket (listed in BL-41); a ticket whose tests all pass is closed.

**Session 1, the app alone (no network):**
- [ ] BL-02: its manual checks (the ticket's list).
- [ ] BL-16, BL-17: the owner's checks in each ticket.
- [ ] BL-14: steps 3–5's manual checks (vs the robot).
- [ ] LI-05: premove vs the robot (the ticket's "Left for the owner").

**Session 2, one Lichess account (lichess.org, against real players or the Lichess AI):**
- [ ] LI-18 steps 2–4: link and unlink the Lichess account on the Profile page, sign in again, play a game.
- [ ] LI-09: [`docs/LI-09-ManualTests.md`](../../docs/LI-09-ManualTests.md) scenarios 1, 2 and 5 (the Lobby rows), 8; the ticket is closed, the rest passed.
- [ ] LI-16: [`docs/LI-16-ManualTests.md`](../../docs/LI-16-ManualTests.md).
- [ ] LI-02: [`docs/LI-02-ManualTests.md`](../../docs/LI-02-ManualTests.md).
- [ ] LI-05: premove on Lichess.
- [ ] LI-06: the reconnect (Wi-Fi off and on during a game).
- [ ] LI-01A: [`docs/LI-01A-LichessManualTests.md`](../../docs/LI-01A-LichessManualTests.md).
- [ ] LI-20: the rating change after a rated game.
- [ ] BL-13: the check of #141 (a draw offer, the lost connection, the opponent left; Ctrl+M and the dot).
- [ ] BL-14: the plan's §5 rows 8 and 9 (a fast opponent, a reconnect with several moves, being mated).
- [ ] BL-18: continuing an unfinished Lichess game.

**Session 3, two Lichess accounts (two PCs, or a second profile):**
- [ ] BL-10: [`docs/BL-10-ManualTests.md`](../../docs/BL-10-ManualTests.md).
- [ ] TSK-04: rematch accept, decline, cancel; opponent gone and Claim victory.

**Session 4, a clean PC (or VM) without Chess++ or the VC++ runtime:**
- [ ] TSK-02: the installer installs the runtime; the setup log's `VC++ runtime …: exit code` line.
- [ ] The installer's Stockfish download; the first start (Welcome, a profile, a robot game, Lichess sign-in).
