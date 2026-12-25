# LI-16 New opponent — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-11-26 |
| **Build** | `develop` with LI-16 step 1 (Release) |
| **Plan** | [`LI-16-NewOpponentPlan.md`](LI-16-NewOpponentPlan.md) |
| **Lichess** | <https://lichess.org/api#tag/Board/operation/apiBoardSeek> |

The automated tests play against a stand-in for Lichess (`FakeLichess`: `LichessSeekTest`, `tst_lichess` test_19
and test_20). Only the real lichess.org shows the following:

- that a real seek's game is known as one (its `gameStart`'s `source`), so its card shows **New opponent**;
- that the second seek is paired and its game replaces the finished one on the same page;
- that Cancel from the command bar's seek icon takes the second seek off Lichess.

Write the result in the last line of each scenario: **OK**, or what happened instead. Add the time, so the app
log can be found (*Settings → About → Open log folder*). Each seek is logged as `LichessClient: seek time=…`.

**Real players are fine**, as in LI-09's results: a Rapid tile is paired with someone in a minute or two. With a
second account B, keep the games **Casual** (rated games between two accounts of one person are against Lichess's
fair play rules) and let B take the seek from lichess.org's **Lobby** tab.

Already checked by the tests and the screenshot scenes, no need to look again:
- **The card's look:** New opponent in New game's place, two rows of two, one column in a narrow window. Scene
  `lichess-new-opponent` (also `@640x560`).
- **The request:** New opponent sends the first seek's body again (`time`, `increment`, `rated`, `variant`).
- **A challenge's game:** New game, as before.
- **A rematch challenge of ours still waiting:** withdrawn first, and the seek isn't refused.

## 1. New opponent after a Quick pairing game

1. Home → **Play online** → a Rapid tile (e.g. **10+0**), Casual. Wait for the game.
2. Play it to its end (or resign).
3. The result card shows **Rematch**, **New opponent**, **Review**, **Analyse** (a narrow window; in a wide one the last two are the moves panel's own); no **New game**.
4. Click **New opponent**. It says "Looking for an opponent…" and can't be clicked again; the game page stays,
   with the seek icon in the command bar. Its menu says what is sought: the same clock and Casual.
5. While waiting: **Review moves** and **Analyse** still work on the finished game.
6. When paired: the new game opens on the same page, with the new opponent's card.

Result:

## 2. Cancel the second seek

1. As 1, steps 1–4.
2. The command bar's seek icon → **Cancel seeking**. The button is **New opponent** again.
3. With B: the seek is gone from lichess.org's Lobby tab.

Result:

## 3. Home while it waits

1. As 1, steps 1–4.
2. **Home**: the seek goes on beyond the game page, as beyond the Online page; its icon is in Home's command bar.
3. When paired: the game opens from Home.

Result:

## 4. A challenge's game keeps New game

1. With B: B challenges A (or A accepts a challenge from the bar); play it to its end.
2. The result card shows **New game**, not New opponent. New game leaves for the Online page.

Result:

## 5. Ctrl+N

1. As 1, steps 1–2.
2. **Ctrl+N** does what New opponent does (the seek starts, the page stays).

Result:

## Left to do by hand

**Nothing: LI-16 is closed (2026-12-23).** What was left was checked another way, see "Cancel on Lichess's side" at the
end. The steps by hand, kept for a later look at the Lobby tab itself:

Only one thing from the live run: **scenario 2, step 3** (B's Lobby tab no longer lists the seek after Cancel). With
a second account B in a browser: A plays a Quick pairing game (Casual, e.g. **13+7** from Custom, so a stranger doesn't
take the seek), it ends, A clicks **New opponent**, B sees the seek in the Lobby tab (name, 13+7, Casual), A cancels
from the seek icon, and within a few seconds the row is gone (reload the page if it doesn't move). Don't join it with
B. Optional: close the app with the second seek waiting, the row goes too (LI-09's scenario 3 step 5).

## Live run, 2026-12-21 (the owner's two test accounts: A in the app, B played by a script)

Debug build of `develop` (44605bb) with a temporary, uncommitted hook that points the UI-test window at
lichess.org (the live harness, outside the repo). Real lichess.org, **Casual**; B took the seek by sending the
same seek from its own token. The seeks used a clock real players rarely seek (13+7): on a busy lobby a stranger
took the app's 10+0 seek before B did, twice.

| # | Result |
| :-- | :-- |
| 1 | **OK.** A seek's game ends: the card shows Rematch, **New opponent**, Review moves, Analyse; no New game. New opponent is "Looking for an opponent…" and can't be clicked again; the seek icon is in the command bar; Review moves and Analyse stay enabled. B's seek pairs it and the new game replaces the finished one on the same page. Both games' `gameStart` had `source` `lobby`. |
| 2 | **OK in the app, Lichess's side not seen.** Cancel seeking from the icon: the button is New opponent again, the app's request is closed (app log). That Lichess's lobby list no longer shows the seek wasn't checked: a probe seek from B can be taken by a real player (it was, once). |
| 3 | **OK.** Home while it waits: the icon is in Home's command bar and the seek goes on; B's seek pairs it and the game opens from Home. |
| 4 | **OK.** B challenges A, A accepts on the bar, the game is played to its end: the card shows New game, no New opponent. |
| 5 | **OK.** Ctrl+N on the finished game starts the seek. |

Also seen: a seek sent right after others gets Lichess's **429**: "Quick pairing: Lichess asks to wait a minute before
seeking again" on the page (see `LI-09-ManualTests.md`, the live run).

## Cancel on Lichess's side, 2026-12-23 (scenario 2, step 3)

A script on the real lichess.org, the two test accounts, no app: it drops the seek's connection, as the app's Cancel does.
Casual 13+7, with a narrow rating range to keep strangers out. If Lichess still had A's seek, B's same seek would pair with it.

| Step | Result |
| :-- | :-- |
| A seeks, 4 s later the connection is closed | Lichess had accepted the seek (HTTP 200) and held it open |
| 3 s later B sends the same seek and waits 10 s | **Not paired**: A's seek is gone |
| A seeks again while B's still waits (the control) | Paired in about 0.2 s (`source` `lobby`): the two seeks do match |

**OK.** The control game was played one move each and resigned; no game left open. Not looked at: the row in the Lobby tab.
Lichess's public lobby feed shows an anonymous viewer only anonymous players' seeks, so it can't be used for this.
