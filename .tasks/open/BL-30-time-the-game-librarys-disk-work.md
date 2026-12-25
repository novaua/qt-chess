---
id: BL-30
title: "Time the game library's disk work; move it off the GUI thread only if slow"
type: task
status: in_progress
priority: low
---

# BL-30 Time the game library's disk work; move it off the GUI thread only if slow

Found by the async review of 2026-11-21. Unmeasured: likely invisible on an SSD, plausible hitches on an HDD, a redirected AppData folder or with antivirus scanning.

**Found:**
- Every move writes the game's file on the GUI thread: `ChessConnector::updateRecord` → `GameLibrary::put` → `scheduleSave` (`singleShot(0)`) → `save()` → `QSaveFile` (flushed, renamed), right as the piece starts to slide (a GUI-thread animation). A few KB per game; `rating.json` and `users.json` at the game's end.
- `GameLibrary::reload` → `readProfile` reads and HMACs every game file at start and at every profile switch.
- Changing "Games kept" reads every other profile's files (`finishedBeyond`, `trimOtherProfiles`).

**Step 1 (measure):** `[Timing]` lines (`chess.timing`) for a `save()` over ~8 ms, and for `reload()` / `finishedBeyond` with their file counts. Check with 500 games on a slow disk (a USB stick through `--data-dir`).

**Step 2, only if step 1 shows stalls:**
- Cheapest: save once the board has settled (the move gate idle) instead of `singleShot(0)`.
- Else one writer QObject on its own QThread: the GUI thread builds the bytes; the queue is latest-wins per path; a remove after pending writes of the same id; failures back by signal into `_changed` (its retry stays); `flush()` (profile change, destructor) drains the queue synchronously.
- `readProfile` on a worker, with a loading state that Home's Continue, `continueOnlyGame` and the rating respect.

**Test:** `GameLibraryTest`: the write order, a failed write retried, `flush()` on a profile change and in the destructor writing everything, a reload while writes are queued. UI tests `tst_games`, `tst_restart`, `tst_profiles` pass.

Not to change: the Lichess network code is already asynchronous and correct (replies with context objects, `deleteLater`, members nulled before `abort()`); `QFuture` wrappers or coroutines would add churn, not safety. `std::async` fits nowhere here (a discarded future blocks; no event-loop delivery).

## Resolution

### 2026-12-25 — step 1, the timings (branch: features/libraryTiming_251226)

- `GameLibrary` logs its disk work from 8 ms on (`chess.timing`): `[Timing] games library: save, 1 files, 9 ms`; `load`, `count the other
  profiles' games` and `trim the other profiles` too.
- `GameLibraryTest::DiskWork_500Games_Timing` measures it with 500 games of 80 half-moves; `CHESS_TEST_DATA_DIR` puts them on another disk.
- On the owner's PC (its SSD), Release: a move saved in 4.2 to 4.4 ms (median; slowest 6.3), 500 games loaded in 114 to 127 ms, another
  profile's 500 counted in 105 to 113 ms. Debug: 7 ms (slowest 8.8), 658 to 676 ms, 572 to 683 ms. In the UI tests (Release) some saves
  took 8 or 9 ms, about half a frame.
- So nothing here calls for step 2 on an SSD (100 games are kept by default, not 500).
- Checked: ChessQtTests 564 of 564 (Debug); `tst_games`, `tst_restart`, `tst_profiles` (Release).
- Left: the same test on a slow disk (`CHESS_TEST_DATA_DIR`), which decides step 2: the owner's.
