# LI-09 Quick Pairing — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-11-20; results 2026-11-22 |
| **Build** | `develop` with #210–#213 (Release) |
| **Plan** | [`LI-09-QuickPairingPlan.md`](LI-09-QuickPairingPlan.md) (§5 step 5, §6 Risks) |
| **Lichess** | <https://lichess.org/api#tag/Board/operation/apiBoardSeek> |

The automated tests seek against a stand-in for Lichess (`FakeLichess`: `LichessSeekTest`, `tst_lichess`
test_13–15), which pairs a seek when the test says so. Only the real lichess.org shows the following:

- whether a seek from the app is paired with someone using lichess.org's Quick pairing tiles, or only with
  someone who takes it from the lobby's list (Risk 1, how fast a seek pairs);
- what a seek's game carries in its `gameStart` (`source`, Risk 2);
- that Cancel takes the seek off Lichess;
- that a custom clock and a correspondence seek arrive as sent.

Write the result in the last line of each scenario: **OK**, or what happened instead. Add the time, so the app
log can be found (*Settings → About → Open log folder*). Each seek is logged as `LichessClient: seek time=…`.
The game that comes of it is logged as a `gameStart` line; copy its `source` and `speed`.

**You need two Lichess accounts**, as for BL-10:
- **A** is linked to the app's profile.
- **B** is signed in in a browser (a private window works).
- Scenario 8 also needs **A** signed in to lichess.org in another browser.

**Keep the games casual** (the Quick pairing card's **Casual**). Rated games between two accounts of one
person are against Lichess's fair play rules. Scenarios 1 and 5 need a rated seek: in 1 the game is aborted
before the first move, which Lichess doesn't rate; 5 isn't played.

**Where B finds A's seek:** lichess.org's home page, the **Lobby** tab (real time) or the
**Correspondence** tab. Each row shows the player, rating, clock and Rated / Casual; a click joins it.

Already checked by the tests and the screenshot scenes, no need to look again:
- **The card's look:** the Quick pairing card, the greyed Bullet and Blitz tiles, the waiting tile, the
  seek icon and its menu, the Seek dialog with its Blitz reason. Scenes: `quick-pairing`,
  `quick-pairing-waiting`, `quick-pairing-indicator`, `seek-dialog`, `seek-dialog-blitz` and
  `seek-dialog-days`.
- **The seek's request:** `time`, `increment`, `days`, `rated` and `variant` for the tiles and the dialog,
  including `time=0.5`.
- **Its game against the fake server:** the game opens from the Online page or from Home.
- **What ends a seek:** Cancel from the tile, the line or the icon; Back keeps the seek and says so once;
  Switch user ends it. A challenge of ours cancels the seek and blocks a new one; accepting a challenge
  ends it; so does a new token.
- **Errors:** a refusal and a lost connection are reported.

## Results so far (2026-11-22, the owner; real players on lichess.org, account A only)

The owner played Quick pairing against **real Lichess players** rather than with a second account B, so
the scenarios with B (1–9) are only partly covered; scenario 10 is the closest match.

- **Every Rapid tile (10+0, 10+5, 15+10, …)**: a click starts the search; **Cancel** shows and the tile
  waits. Paired after different waits; a game opened each time and played without trouble; won and lost a
  few (scenarios 2 and 10, partly).
- **Cancel** after 30 s and more stopped the search (scenario 3, the app's side; the lobby list not
  checked).
- **Colour:** the player got Black in most of the games. The seek sends no colour, so Lichess picks one
  at random (its seek also takes `color=white|black` if a choice is wanted); a handful of games is within
  chance. Not a bug.
- **Changed after these tests:** the tiles no longer show the player's rating ("1500?", the Lichess rating
  in that pool, provisional): it read as a setting. The tiles show the clock and the speed only, as
  lichess.org's.
- **Not run yet:** 1 (a pool tile on lichess.org meets the seek), 3's lobby side, 4 (paired on another
  page), 5 (rated, B's view), 6 (Chess960), 7 (Custom clock), 8 (correspondence), 9 (Lichess refuses).
  (Most ran live later, below; the owner closed LI-09 on 2026-12-23 without the rest.)
- **The end of a game** (a later Rapid game, 2026-11-22): the result card offers **Rematch**, **New game**
  (back to the Online page) and **Review moves**, but no **Analyse**, and the game isn't kept here (Lichess
  games have no record, BL-19), so it can't be found or analysed afterwards. lichess.org offers Rematch,
  New opponent and Analysis board. Filed: **LI-14** (analyse a Lichess game), **LI-15** (the last Lichess
  games from the server, 10 at a time with More), **LI-16** (the end of a game: Rematch, New opponent,
  Analyse).
- **Ideas from the tests:** Bullet and Blitz can't be sought through Lichess's Board API (Lichess's own
  site and app play them); a service of our own for fast games is noted in TSK-13. The opponent's avatar in
  a Lichess game: a standard avatar and the Lichess flair (LI-11).

## Live run, 2026-12-21 (the owner's two test accounts: A in the app, B played by a script)

Debug build of `develop` (44605bb) with a temporary, uncommitted hook that points the UI-test window at
lichess.org (the live harness, outside the repo). B has no browser: its seek is a `POST /api/board/seek` of the
same clock, **Casual**, which Lichess pairs with the app's seek as a lobby hook. So scenarios that need lichess.org's
own pages (a pool tile, the Lobby list, a correspondence join, a rated seek seen from B's side) were **not run**.

- **Every game's `gameStart` had `source` `lobby`** for a seek (a challenge: `friend`) (Risk 2). Pairing with B took
  under 2 s once both seeks were up.
- **A stranger can take the seek instead of B.** On a busy lobby a real player took the app's 10+0 seek (and once
  B's), and joined both accounts' 3-day correspondence seeks within minutes. The runs then used a clock real players
  rarely seek (13+7, 20+0). Games with a stranger that never began were aborted; nothing was left open.
- **Lichess's rate limit on seeks** is per address, shared by both accounts: about **6 seeks, then HTTP 429 for about
  50 s** ("Too many requests"). The app says it: "Quick pairing: Lichess asks to wait a minute before seeking
  again". This answers scenario 9's "does Lichess refuse, what does the page say" for the rate limit.

| # | Result of the live run |
| :-- | :-- |
| 1 | **Not run** (needs B on lichess.org's pool tile; a token can't join a pool). |
| 2 | **OK** with B's matching seek instead of the Lobby list: the game opened at once, no dialog, clocks 13:00 (20:00 for 20+0), moves both ways, B resigned, the result card. The Lobby row wasn't looked at. |
| 3 | **Partly OK.** Cancel from the icon in the command bar and from Back → Home's icon (the "Still looking for an opponent. Cancel it from the icon at the top." message once) work in the app. Not checked: that the seek is gone from the Lobby list, closing the app. |
| 4 | **Partly OK.** Paired while on **Home**: the game opened. Not run from the Games page. |
| 5 | **Not run** (a rated seek can be taken by a stranger; its Rated flag is checked by the UI tests' request body). |
| 6 | **OK.** Casual Chess960: the title ends "· Chess960 #N" and the back rank matches B's `initialFen`. |
| 7 | **OK.** Custom's dialog opens at the last clock; 20+0 and 13+7 paired, clocks as sent. **½+12 is accepted by Lichess**, paired, clock 0:30 and the 12 s increment. The Blitz refusal (5+3) not run live (UI tests). |
| 8 | **Partly.** The message "Your seek is on Lichess. When someone takes it, the game shows in Your games. Only lichess.org can cancel it." is shown with the seek sent. A correspondence seek isn't paired by a second seek: it is listed and **joined** (B can't, through the API); real players joined A's and B's seeks within minutes, and the two games were aborted. Your games / Continue not checked. |
| 9 | **Partly.** A seek the app refuses with 429 shows the page's error "Quick pairing: Lichess asks to wait a minute before seeking again". Not run: a seek while A plays on lichess.org (the app itself refuses a seek during its own game). |
| 10 | As on 2026-11-22. |

### Still to do by hand (what the live run could not show)

Each needs lichess.org in a browser, so a person. Work from a browser signed in as **B** (a private window) and the
app linked to **A**; Casual, and the Lobby tab for B's side.

- [ ] **1.** A pool tile of lichess.org meets the app's rated seek (whole scenario below).
- [ ] **2.** The app's seek is listed in B's **Lobby** (name, rating, clock, Casual); B joins it from the list (the live
  run used B's own seek, which is another path); the `gameStart` line says `lobby`.
- [x] **3.** Closing the app with a seek waiting takes the seek off Lichess too (step 5 below): OK, live run 2026-12-23. After Cancel it is gone:
  checked on 2026-12-23 by pairing, not in the Lobby list (`LI-16-ManualTests.md`, "Cancel on Lichess's side").
- [x] **4.** A seek taken while the app is on **Games** opens the game without a click: OK, live run 2026-12-23.
- [ ] **5.** A **rated** seek shows as Rated in B's Lobby (whole scenario below; cancel it, don't play it).
- [ ] **8.** A correspondence seek is joined by B from the **Correspondence** tab; the game shows under Your games and
  Home's Continue, and plays (steps 2 and 4 below). Cancel an unjoined one on lichess.org: it **can't be
  cancelled from the app and a stranger may join it**, so join it at once.
- [x] **9.** A seek while A is in a real-time game elsewhere: Lichess refuses it and the page says why: OK, live run
  2026-12-23.

Optional: **7** the Blitz refusal (5+3: Seek off, with the reason) was checked only by the UI tests.

Two limits to keep in mind while you do these: Lichess allows about **6 seeks a minute from one address** (then 429
for about 50 s; the app says "Quick pairing: Lichess asks to wait a minute before seeking again"), so go slowly; and
on a busy lobby a **stranger may take the app's seek** before B does: a rare clock (13+7 from Custom) keeps the
two accounts together, and a game with a stranger that never began should be aborted (not left).

## 1. A pool tile on lichess.org meets the app's seek (Risk 1)

lichess.org's Quick pairing tiles are rated pools, so the app's seek is rated here.

1. The app: **Play online** → Quick pairing, **Rated**, **Standard**. Click **10+0**.
   - **Expected**:
     - the tile shows a ring and the time waited;
     - "Looking for an opponent… 0:0N" with **Cancel** is under the grid;
     - the command bar's clock icon shows the time.
2. In the browser, B clicks lichess.org's **10+0** Quick pairing tile.
   - **To find out**: does Lichess pair B with A within a minute? If it does, the app opens the game with B.
     Note the `gameStart` line's `source` (`pool` or `lobby`).
   - If not within a minute: B cancels on lichess.org, and A clicks the waiting tile to cancel. Then a seek
     from the app waits for someone in the lobby list, which can be slow outside busy hours. Write that down
     for the plan's Risk 1.
3. If a game started: before anyone moves, B clicks **Abort** in the browser.
   - **Expected**: the game ends as aborted in the app too; no rating change on A's Profile page.
4. Set the card back to **Casual**.

Result: **Not run** (needs B on lichess.org's tile; a token can't join a pool). Step 1 seen with real players: the tile waits and **Cancel** shows (2026-11-22).
Live run 2026-12-21: not run. **To do by hand.**

## 2. B joins A's seek from the lobby list

1. The app: Casual, Standard, **15+10**.
2. In the browser, B opens the **Lobby** tab.
   - **Expected**: A's seek is listed: A's name and Rapid rating, **15+10**, Casual.
3. B clicks it.
   - **Expected**:
     - the app opens the game with B at once: no "Accept", no dialog;
     - the command bar's icon is gone;
     - clocks are 15:00, + 10 s.
   - Log: `gameStart` with `source` `lobby`.
4. Play two moves each; then B resigns.
   - **Expected**: the moves go both ways; the result card.

Result: **Partly OK** with real players instead of B (2026-11-22): the game opened at once each time, moves both ways, games won and lost to the end.
Live run 2026-12-21: OK with B's own matching seek (the game opened at once, clocks as sent, `source` `lobby`). **To do by hand:** step 2's Lobby row and B joining from the list.

## 3. Cancel takes the seek off Lichess

1. The app: Casual, **30+0**. B's **Lobby** tab lists it (Classical).
2. Click the waiting **30+0** tile (or **Cancel** under the grid).
   - **Expected**: the app stops waiting; within a few seconds the seek is gone from B's lobby list (reload the
     page if the list doesn't move).
3. Again 30+0; **Back** to Home.
   - **Expected**:
     - "Still looking for an opponent. Cancel it from the icon at the top.";
     - the icon with the time in Home's command bar.
4. Click the icon → **Cancel seeking**.
   - **Expected**: the icon goes; the seek is gone from B's lobby list.
5. Again 30+0, then close the app (the window's ×).
   - **Expected**: the seek is gone from B's lobby list.

Result: **Partly OK** (2026-11-22): Cancel after 30 s and more stopped the search in the app.
Live run 2026-12-21: OK in the app: Cancel from the icon; Back → the message once and Home's icon. **To do by hand:** the seek gone after closing the app (step 5).
2026-12-23: OK, a cancelled seek no longer pairs (a script, `LI-16-ManualTests.md`); the Lobby list itself not looked at.
2026-12-23, step 5: OK. The app closed with a 13+7 seek waiting; started again it isn't seeking, and B's same seek, open for 10 s, wasn't paired.

## 4. Paired while on another page

1. The app: Casual, **10+5**; **Back** to Home; open **Games** (the library).
2. B takes A's seek from the lobby list.
   - **Expected**: the app opens the game with B from the Games page, without a click.
3. B resigns.

Result: Not run yet.
Live run 2026-12-21: OK from **Home** (the game opened without a click). From the **Games** page: see below.
Live run 2026-12-23: **OK** from **Games**: the game opened without a click (B's matching seek, not the Lobby list), `source` `lobby`.

## 5. A rated seek (not played)

1. The app: **Rated**, Standard, **10+0**.
   - **Expected**: B's lobby list shows A's seek as **Rated**.
2. A cancels it (the tile). Don't let B take it.

Result: Not run yet.
Live run 2026-12-21: not run (a stranger could take a rated seek). **To do by hand**, quickly: B must not take it, and
if a stranger does, resign the game at once (it is rated).

## 6. Chess960

1. The app: Casual, **Chess960** (the card's Variant row), **10+0**.
   - **Expected**: B's lobby list shows it as Chess960.
2. B takes it.
   - **Expected**:
     - the game page's title ends "· Chess960 #N";
     - the pieces behind the pawns are the same as in the browser.
3. B resigns.

Result: Not run yet.
Live run 2026-12-21: **OK** (B's matching Chess960 seek): the title ends "· Chess960 #N", the pieces match B's start position. Not to be done again, unless B should join from the Lobby list (as 2).

## 7. A custom clock

1. The app: Casual, Standard; the **Custom** tile.
   - **Expected**: the Seek dialog, "Casual · Standard, as chosen on the Quick pairing card.", **20+0 · Rapid**.
2. Move the sliders to **5+3**.
   - **Expected**: "5+3 · Blitz" in red; **Seek** is off; the reason is under the sliders.
3. Move them to **20+0**; **Seek**.
   - **Expected**:
     - the dialog closes;
     - the Custom tile shows "20+0", the ring and the time;
     - B's lobby list shows **20+0**.
4. B takes it.
   - **Expected**: the game, clocks 20:00. B resigns.
5. Optional: **½+12** (½ minute, 12 s: Rapid by its increment).
   - **Expected**: B's lobby shows "½+12", or note what Lichess shows or refuses.
   - Cancel from the Custom tile.

Result: Not run yet.
Live run 2026-12-21: **OK** for 20+0 and 13+7 (the dialog opens at the last clock; clocks as sent) and **½+12** (Lichess takes it, the game's clock is 0:30 + 12 s). Not run live: step 2's Blitz refusal (UI tests only), and B finding the seek in the Lobby list.

## 8. A correspondence seek

1. The app: Casual, Standard; **Custom** → **Correspondence**, **3** days; **Seek**.
   - **Expected**:
     - "Your seek is on Lichess. When someone takes it, the game shows in Your games. Only lichess.org can
       cancel it." with **Open on lichess.org**;
     - nothing waits in the grid and no icon in the command bar.
2. B's **Correspondence** tab lists it (3 days). B joins it.
   - **Expected**: within seconds the app's **Your games** on the Online page lists the game. If the app was
     on another page, Home's Continue offers it. Continue plays it: B's moves arrive, A's go out.
3. B resigns.
4. Again a correspondence seek (5 days). In the other browser, signed in as A, cancel it from lichess.org's
   Correspondence tab.
   - **Expected**: it is gone from B's list; the app shows nothing of it (it never followed it).

Result: Not run yet.
Live run 2026-12-21: only step 1's message was seen ("Your seek is on Lichess. …"). A second seek can't join a correspondence seek, so B has to join it in the browser (step 2); strangers joined the 3-day seeks of both test accounts within minutes, so **do step 2 right after step 1**. **To do by hand:** steps 2, 3 and 4 (Your games, Continue, playing, the other browser's cancel).

## 9. Lichess refuses

1. In the browser signed in as A, start a real-time game on lichess.org (B challenges A, 10+0). Leave it
   running.
2. The app: Casual, **10+0**.
   - **To find out**: does Lichess refuse the seek (the Online page shows "Quick pairing: <Lichess's
     reason>"), or take it? Note the message.
   - If it waits, cancel it.
3. Finish the browser game (resign).

Result: Not run yet.
Live run 2026-12-21: not run. What was seen: Lichess's **rate limit** (429) reaches the page as "Quick pairing: Lichess asks to wait a minute before seeking again". The app itself refuses a seek while its own game runs, so this scenario needs A's game in another client.
Live run 2026-12-23: **OK.** A's game ran outside the app (a script accepted it with A's token): the app stayed on Home and listed it as ongoing. The app's 13+7 seek was refused at once, nothing waited, and the page said "Quick pairing: You are already playing <B>".

## 10. A real opponent (optional, any time)

With B away: A seeks **10+0** (or 15+10) **Rated** and waits, at a busy hour.
- **Note**:
  - how long it waits until someone takes it (or 3 minutes without);
  - the `gameStart` line's `source`;
  - after the game, A's rating change on the Profile page (the tiles no longer show a rating).

Result: **OK** (2026-11-22, the owner): every Rapid tile (10+x and the others) paired with real players after
different waits (some seeks cancelled after 30 s and more); the games played well, won and lost. Mostly
Black: Lichess's random colour (the seek sends none). Not noted: the `source`, the exact waits, a rating
change. A later Rapid game also played to the end; after it, no Analyse and no way to find
the game again: LI-14, LI-15, LI-16.
