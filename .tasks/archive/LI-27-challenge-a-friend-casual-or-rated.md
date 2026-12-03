---
id: LI-27
title: "Challenge a friend: choose Casual or Rated"
type: task
status: done
priority: low
---

# LI-27 Challenge a friend: choose Casual or Rated

Found 2026-12-01, in the rookrelay acceptance test (ChessPpServer M2-06, scenario 6), Release build at `ae37e92`.

**What happens:** *Challenge a friend* has no Casual or Rated choice. Its links are always casual (the web site's
accept card said "3+2 Blitz • Casual" for link `VfSYQJNm`). The owner looked for the choice.

**Wanted:** a Casual / Rated choice when the account is signed in and the time control has a clock, sent as
`rated=true` on `POST /api/challenge/open`. Lichess takes `rated` there too; rookrelay takes it for an account
with a clock and refuses it for a guest ("Sign in to play rated.", 403). A guest, and Unlimited, show Casual only.

## Resolution

### 2026-12-03 — done (branch: features/challengeFriendRated_031226)
- **Online page:** the challenge card has Rated / Casual (`challengeRated`, Quick pairing's order, under Variant),
  casual by default as lichess.org's form, remembered in `AppSettings.challengeRated`. Hidden for Unlimited and
  for a guest where the server's `guestsRated` is false (rookrelay), as Quick pairing's choice.
- **OnlineClient:** `createOpenChallenge(…, days, rated)` and `challengePlayer(…, variant, rated)` send `rated`
  (`addRated`): true only with a clock or days and without a `fen`. The named challenge takes the choice too (one
  card, one choice). A rematch is now rated as its game was (`RematchInfo::rated`, from `gameFull`), except a
  Chess960 rematch, which sends its position and so is casual (Lichess: a `fen` is casual only).
- **Tests:** `LichessRatedChallengeTests` (8, `LichessChallengeTest.cpp`): default casual, rated with a clock and
  with days, Unlimited casual, a named player rated, a rated game's rematch rated (named and link), a rated Chess960
  rematch casual; ChessQtTests' Lichess tests 170/170. UI: `tst_lichess` test_11b (the choice, Unlimited, the bodies
  of the link and the named challenge), `tst_rookrelay` test_2 (no choice for a guest); all 16 UI files pass
  (Release). Offscreen screenshots: only `online-blitz`, `online-challenge`, `online-days` differ (the new row).
- Not run: a rated link on lichess.org or the owner's rookrelay server by hand.
