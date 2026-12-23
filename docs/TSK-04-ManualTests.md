# TSK-04 Lichess rematch — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-12-21 |
| **Build** | `develop` (Release) |
| **Plan** | [`LichessRematchPlan.md`](LichessRematchPlan.md) (§3 design, §5 testing, §6 Risks) |
| **Lichess** | <https://lichess.org/api#tag/Challenges> |

The unit tests and UI tests (`tst_lichess` test 16 and 19) play against a stand-in for Lichess. On 2026-12-21 a
script played the second account on the real lichess.org (see "Live run" in the plan's §5): **accept, decline, cancel
while waiting, Esc while pending, and `opponentGone` with Claim victory are done**. What follows is what that run could
not show: it needs a **browser** (an opponent without an account, or someone clicking Rematch on lichess.org's page)
or the app closed on purpose.

Write the result in the last line of each scenario: **OK**, or what happened instead, with the time so the app log
can be found (*Settings → Advanced → Log files → Open*).

**You need:**
- **A**, linked to the app's profile;
- **B**, signed in to lichess.org in a browser (a private window works);
- for scenario 1 also a browser window with **no login** (another private window, or another browser).

**Keep the games casual.** Lichess allows about 6 seeks a minute from one address; challenges aren't seeks, so a
rematch isn't limited by that. Play a move each (a game nobody moved in is aborted, and the aborts of a test account
count against it).

## To close TSK-04: the recheck (about 10 minutes)

What is left, in one sitting and in this order; the numbered scenarios below have the background. Everything else is done.

**Set up**
- [ ] The app: a Release build of `develop`, its profile linked to **A**. Settings → Gameplay: "Rematch swaps colours" needs
  no change (online rematches always swap).
- [ ] **Window B**: a private browser window signed in to lichess.org as **B**.
- [ ] **Window N**: another browser, **not signed in** (a second private window of the same browser shares B's sign-in).
- [ ] Every game: **Casual**, Real time **10+0**, one move each before anyone resigns.

**The owner's run of 2026-12-23** (Unlimited games): 1.2 and 1.3 OK. Found: LI-37 (the app didn't open the game when B accepted an Unlimited
challenge or rematch), fixed. To look at again, with LI-37's build:
- [ ] 0.1 The app challenges B, **Unlimited**. **Expected**: "Waiting for <B> to accept…"; B accepts: the game opens by itself.
- [ ] 0.2 After it, the app: **Rematch**. **Expected**: the same wait; B accepts: the rematch opens by itself, colours swapped.

**Part 1. B clicks Rematch on the website** (scenario 2; the one that matters)
- [ ] 1.1 The app: Play online → Challenge a friend, B's name under "Lichess username", Casual, 10+0, **Challenge <B>**. Window B: accept it.
  One move each. **B resigns** in the browser. The app shows the result card.
- [ ] 1.2 Window B: click **Rematch**. Touch nothing in the app for 30 s.
  - **Expected**: the command bar says "<B> offers a rematch" ("Rematch?" in a narrow window) with **Accept** and
    **Decline**.
  - **Nothing shows**: write that down with the time, skip to Part 2.
- [ ] 1.3 The app: **Accept**. **Expected**: a new game starts in both windows, colours swapped, 10:00 each.
- [ ] 1.4 One move each, B resigns, B clicks **Rematch**; the app: **Decline**. **Expected**: the offer goes, the result card
  stays, window B no longer waits for a rematch.
- [ ] 1.5 B clicks **Rematch** again (if the button is gone: a new game as in 1.1, then Rematch). The app: this time click
  **Rematch on the result card**, not Accept. **Expected**: the game starts at once; no "Waiting for <B> to accept…".
  B resigns after a move each.

**Part 2. An opponent without an account** (scenario 1)
- [ ] 2.1 The app: Challenge a friend with **no username**, Casual, 10+0; copy the link. Window N: open it and join. One move
  each; N resigns.
- [ ] 2.2 The app: the result card → **Rematch**. **Expected**: the **Rematch** dialog with "Your opponent played anonymously, so
  send them this new link to play again:", a **new** link, Copy and a QR code.
- [ ] 2.3 Window N: open the new link and join. **Expected**: the game starts in the app, colours swapped, 10:00 each.
  One move each, N resigns.

**Part 3. Optional: a real tab closed** (scenario 4)
- [ ] 3.1 A game against B, a move each, **B to move**: close window B's tab. **Expected**: within a minute "Your opponent left
  the game. You can claim victory in N s."; at 0, **Claim victory** ends the game as a win.

**When it closes**
- Parts 1 and 2 as expected: close TSK-04.
- 1.2 showed nothing: that is an answer too (the plan's §6 risk, first point). File a ticket for it (the app can't show a
  rematch offered on the website), then close TSK-04. 1.3 to 1.5 don't count then.
- Anything else that differs: a bug ticket with the time and the app log (*Settings → Advanced → Log files → Open*); TSK-04 stays
  open until it is fixed and that step is run again.

| Step | Result (OK, or what happened, with the time) |
| :-- | :-- |
| 0.1 an Unlimited challenge opens (LI-37) | |
| 0.2 its rematch opens (LI-37) | |
| 1.2 the offer shows | OK, 2026-12-23 16:11 (Unlimited; from the app's log) |
| 1.3 Accept | OK, 2026-12-23 16:11 (Unlimited: no clocks) |
| 1.4 Decline | |
| 1.5 Rematch answers the offer | |
| 2.2 the new link | |
| 2.3 the rematch by link | |
| 3.1 the tab closed (optional) | |

## 1. Rematch against an opponent without an account (plan row 4)

1. The app: **Play online** → a new challenge by **link** (Casual, 10+0). Open the link in the window with **no
   login**: it joins as "Anonymous". Play one move each, then the anonymous side resigns.
2. The app: the result card → **Rematch**.
   - **Expected**: the dialog titled **Rematch**, saying "Your opponent played anonymously, so send them this new
     link to play again:", with a **new link**, Copy and a QR code (not the "Waiting for … to accept…" of a named
     opponent).
3. Open the new link in the no-login window.
   - **Expected**: the game starts in the app with **colours swapped** and the same clock.
4. Optional: **Cancel rematch** with the link unopened: the dialog closes, the result card stays.

Result:

## 2. B clicks Rematch on lichess.org (plan §6, first risk)

The plan didn't know whether a Board API client ever sees the opponent's offer. The app has a path for it (the
command bar's "Rematch?" with Accept / Decline; Rematch on the card then **accepts** the offer).

1. A challenges B (or B challenges A) by name, Casual 10+0; play a move each; B resigns **in the browser**.
2. In B's browser, click **Rematch** on the end-of-game panel. A does nothing yet.
   - **To find out**: does the app show the offer ("Rematch?" with Accept and Decline, and in Recent messages)?
     Write down what appeared and how soon; if nothing did, that is the answer to the plan's risk.
3. If it showed: **Accept**.
   - **Expected**: the game starts with the colours swapped.
4. Again 1–2; this time **Decline** in the app.
   - **Expected**: the offer goes; B's browser says it was declined; the result card stays.
5. Again 1–2; this time A clicks **Rematch** on the result card instead of the offer's Accept.
   - **Expected**: that accepts the offer (like Lichess: asking back accepts): the game starts.

Result:

## 3. The app closed or restarted while a rematch waits (plan row 6)

1. **Direct** rematch (against B, a named opponent): the result card → **Rematch** (the dialog says "Waiting for B
   to accept…"). Close the app (the window's ×).
   - **Expected**: the challenge is **gone from B's browser** (its notification disappears; the app's request was the
     keep-alive that held it).
2. Start the app again.
   - **Expected**: **nothing restored**: Home, no challenge dialog, no challenge on Lichess.
3. **Open-link** rematch (against the opponent of scenario 1): **Rematch**, then close the app with the link unopened.
4. Start the app again.
   - **Expected**: the challenge is **restored like an open challenge** (the dialog with its link on Home); opening the
     link in the no-login window still starts the game.

Result: live run 2026-12-23 (B a script, the app closed by its window and started again on the same profile):
- **Direct (1–2): OK, but not at once.** Started again: Home, no dialog, nothing restored. The challenge was still on
  Lichess when the app was back and went about 20 s after the close; B's event stream got **no** `challengeCanceled`.
  Until then B could accept a game nobody is at: LI-36, fixed since (the app cancels it as it closes; live run OK, 2026-12-23).
- **Open link (3–4): OK**, with an ordinary open challenge (a rematch gets a link only against an opponent without an
  account), accepted by B, not by an anonymous window. It is restored when the **Online page** opens, not on Home (as
  the code means it): the dialog with the same challenge, and the link still starts the game.

## 4. A real browser leaves a game (opponent gone, optional)

The live run closed the script's game stream; a real tab closing is the website's own way. Casual 10+0 against B,
each side moved, **B to move**: close B's tab.
- **Expected**: within a minute the bar "Your opponent left the game. You can claim victory in N s." (the count
  starts near 112 s); at 0 **Claim victory** is offered. BL-48 is fixed: the first click should be taken; one that is refused is a bug.
- **Also**: B's tab reopened before the end → the bar goes; and with **A to move** the bar says "Make your move, then
  you can claim victory".

Result:
