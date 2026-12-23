---
id: LI-37
title: "Open an accepted challenge without a clock by itself"
type: bug
status: in_progress
priority: high
---

# LI-37 Open an accepted challenge without a clock by itself

The owner's TSK-04 run (2026-12-23), Unlimited games on lichess.org:
1. A challenge by name, accepted on the website: the board opens there, nothing changes in Chess++. The game is only under
   Your games. Expected: it opens by itself.
2. Rematch pressed in Chess++, accepted on the website: the result card stays as it was. Expected: something shows that the
   app waits, and the rematch opens once it is there.

**Cause:** by design since LI-02, a challenge without a clock (Unlimited, days per move) was sent and left on the server
(`directChallengeLeft`), so nothing waited for its `gameStart`. Only one with a clock was waited for.

## Resolution

### 2026-12-23 — the fix (branch: bugs/challengeAccepted_231226)
- Every challenge or rematch to a named player is waited for: the "Waiting for … to accept…" dialog, then its game opens. One
  without a clock can be left with **Don't wait** (not withdrawn; its game is then under Your games). Cancel withdraws it.
- A decline of one without a clock comes on the event stream (`challengeDeclined`): checked on lichess.org for Unlimited and 3 days.
- Tests: 492 Qt tests (4 new), 170 ChessCore tests and every UI test file pass (new: `test_16b_unlimitedChallengeAndRematch`).
- Left: the owner's look on lichess.org, `docs/TSK-04-ManualTests.md` 0.1 and 0.2; then it closes.
