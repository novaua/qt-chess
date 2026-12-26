---
id: LI-29
title: "Lichess kid mode: support it from the UI"
type: task
status: in_progress
priority: high
---

# LI-29 Lichess kid mode: support it from the UI

Chess++ has no support for Lichess's kid mode today: nothing in the code or the UI knows of it (found while looking at
LI-08's hand test 12, 2026-12-21). What kid mode does to the Board API, and whether a kid-mode account can use the
app at all, is **not known yet**: part of this ticket is finding out.

## Wanted

Planning first (a plan in `docs/LI-29-KidModePlan.md` on a `docs/…` branch, for the owner's approval), then the steps.
The plan answers, from the Lichess docs and from real accounts where one can be made:

- What kid mode changes in the API: can a kid-mode account sign in (OAuth, a personal token), play through the Board API,
  challenge, be challenged, seek? Which calls answer with what, and with which wording?
- How the app learns that an account is in kid mode (the account's JSON, a refused call), and what it shows then:
  a plain explanation in place of a bare "Chat failed: …" or an error under Play; which screens hide or disable what.
- The other side: an opponent in kid mode (their chat is off: do our lines go nowhere, does the server say so?).

## Scope: the chat's test cases (LI-08)

LI-08's hand test 12 (a closed or kid-mode chat) could not be run with two ordinary accounts. It belongs here, with the
rest of the chat's:

- Our account in kid mode: is the chat button shown, and what does a send answer? A clear line instead of "Chat failed".
- The opponent in kid mode (or a chat the opponent or Lichess closed): the send's answer, what the window says, whether
  the button, the phrases and the unread counting still make sense.
- A closed chat after the game's end (the poll `GET`s answer?) and a chat that closes during the game.
- `FakeLichess` learns the answers found (`refuseChat` today gives one status and one message), the UI tests
  (`tst_chat`, `tst_chatWindow`) and `docs/LI-08-ChatPlan.md`'s table get them.

Related: [LI-08](LI-08-chat-in-lichess-games.md) (chat; `docs/LI-08-Recorded.md` has what a refused chat form answers).

## Resolution

### 2026-12-25 — the plan (branch: docs/li29Plan_251226)

- `docs/LI-29-KidModePlan.md`, from Lichess's API document and source; waits for the owner's approval.
- Found: Lichess's API sends and gives the chat of a kid-mode account as any other's. Chess++ must turn it off itself, so the plan
  proposes a higher priority.
- Left: the approval, the one PR of the plan, its hand tests with a kid-mode account.

### 2026-12-26 — the plan's PR (branch: features/lichessKidMode_261226)

- The owner approved the plan. A kid-mode account has no chat: `OnlineClient::chatAllowed` (from `UserManager`'s account, closed until
  the first `/api/account` says that kid mode is off) stops `GET`, `POST`, the poll and the stream's lines; `ChatAvailable` follows it,
  so the button, the strip and `C` go. The Profile page says "Kid mode is on: no chat."
- Each game's start asks `/api/account` again (the code review's finding). Turned on during a game, the next answer (3 s after the end) closes the chat and clears it. The kid flag isn't written into a
  profile export.
- Checked: ChessQtTests (one test fails sometimes, not of this change: BL-72), all 29 UI test files (`tst_chat` 08 to 10 are new).
- The code review also covered LI-41: the site's look stays when a call for it fails, and is asked for each hour, not only at midnight.
- Left: the plan's four hand tests, with a real kid-mode account.
