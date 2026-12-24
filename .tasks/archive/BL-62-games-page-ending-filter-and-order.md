---
id: BL-62
title: "Games page: Online filter, how games ended, oldest first"
type: task
status: done
priority: low
---

# BL-62 Games page: Online filter, how games ended, oldest first

The owner, 2026-12-24:
- the "Lichess" filter should say "Online";
- sorting: newest or oldest first;
- a filter for how a game ended: checkmate, and in contrast those lost on time.

## Resolution

### 2026-12-24 (branch: features/gamesPage_241226)

- The online filter is always "Online" (before: the server's name when the profile used only one, LI-18 step 5b).
- **Any ending · Checkmate · Out of time · Resigned or left · Draw**, together with the kind's filter; off for Unfinished.
  From `GameRecord::ending()`, which reads the record's result text, so games kept before this have it too. A game drawn on time
  is a Draw; an online game whose reason isn't known ("X wins") shows only under Any ending.
- **Newest first · Oldest first.** Like the filters, not remembered when the page is left.
- **Checked:** `GameLibraryTest::HowAGameEnded`, `tst_games` test 12, all UI test files, screenshots (also at 640x560).
