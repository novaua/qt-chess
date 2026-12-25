---
id: LI-15
title: "My recent Lichess games, from the server"
type: task
status: in_progress
priority: medium
---

# LI-15 My recent Lichess games, from the server

The owner (2026-11-22): Lichess games aren't saved here, "however games are saved on the Lichess server, so this may be fine as soon as we can query the server — the last 10 at most, and a More button."

**Today:** a finished Lichess game is gone once its page is left. The Games library (`GamesPage`) keeps only local games, and the Online page lists only *unfinished* Lichess games (`ongoingGames`, LI-04).

**Wanted:** the player's **last 10 Lichess games** (finished), newest first, with **More** for the next 10. Each is a card like `GameCard`: opponent, result, clock and speed, date, a `BoardPreview` of the final position. On a card:
- **Open**: a replay on the board, as a kept game's (`mode "replay"`, from its moves and start FEN);
- **Analyse**: LI-14;
- **Open on lichess.org** and **Copy link**, as `OngoingGameCard`'s menu (LI-10).

**The API (to check in the plan):** `GET /api/games/user/{username}?max=10&moves=true&pgnInJson=false&finished=true` with `Accept: application/x-ndjson`, one game per line (id, players with ratings, status, winner, speed, clock, variant, initialFen, moves, createdAt / lastMoveAt). **More** asks again with `until=<the last game's createdAt − 1>`. Lichess rate-limits this export, so ask only when the list is shown, cache the pages for the session, and refresh on demand.

**To decide in the plan:**
- **Where:** a **Lichess** filter on the Games page (beside All · vs Robot · Two players · Unfinished), or a section on the Online page under "Your games".
- Whether opening a game keeps it locally afterwards. Connected to LI-14's decision (b).
- Offline, or not linked to Lichess: the filter or section says so instead of an empty list.

**Tests:** `FakeLichess` serves `/api/games/user/<name>` (ndjson, two pages); `LichessClientTest` parses them, including `until`; the UI test checks the list, More, and a replay opening.

Related: LI-14, LI-16, LI-04 (unfinished games), LI-10 (a card's link menu).

## Resolution

### 2026-12-25 — built, with default decisions (branch: features/recentLichessGames_251226)

- Plan, decisions and hand tests: `docs/LI-15-RecentGamesPlan.md`. In short: a folded Recent games card on the Online page, ten a
  page with More; Open replays a game without keeping it, Analyse keeps it.
- `Chess::SanReader`; `OnlineClient::loadRecentGames` / `loadMoreRecentGames`, `OnlineTraits::recentGames` (`OnlineHub::CoreVersion` 7:
  build the solution again); `RecentGames`, `RecentOnlineGame`, `OnlineGameResult`; `ChessConnector::openRecentGame`; `RecentGameCard`; the
  scene `online-recent`.
- Checked: ChessTests 186 of 186 and ChessQtTests 573 of 573 (Debug), all 25 UI test files (Release; after the
  review's fixes the five that touch it: `tst_lichess` failed once from test 12b on, the race that PR #356 fixes, then passed three times), the scene `online-recent`
  (dark, offscreen) looked at.
- Code review (medium): four findings, fixed: the list after another sign-in, after a game that ends during a request and after a
  server switch; the PGN of a game not kept (its ratings, clock and link).
- Left: the hand tests with a real account: the request was never answered by lichess.org with a sign-in. Without one `curl` got a
  404, which Lichess gives that tool by its name (the plan has the details).
