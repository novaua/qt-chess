---
id: LI-41
title: "Viger Chess: people online, Chess TV, and the look of the website"
type: task
status: done
priority: low
---

# LI-41 Viger Chess: people online, Chess TV, and the look of the website

Three small optional things, none needed for the Christmas release. The spec: [`docs/rookrelay/chesspp-update-251226.md`](../../docs/rookrelay/chesspp-update-251226.md), **U14 and U15**. For our server only.

- **U14:** one line on the Online page from `GET /x/online` (people, bots, games), loaded with the page; a link "Watch on Viger
  Chess" to a game's page, `<address>/<game id>?tv`.
- **U15:** with the look on Automatic (needs BL-68), follow the website's: `GET /x/theme` once when the app connects. No answer or an
  unknown name keeps the look; the start of the app never waits for it. By date both show Christmas on the same days, so it matters
  only when the site's owner chooses another look by hand.

## Resolution

### 2026-12-26 — built (branch: features/vigerOnlineTvLook_261226)
- **U14:** under the server switch "12 people and 7 bots online · 3 games", loaded with the page, and "Watch on Viger Chess" while there
  are games: the click asks `GET /x/tv` which game the site shows first, so the link is never to a game that has ended meanwhile.
- **U15:** Automatic follows the site's look: asked when the account connects, and again when the day changes, so an app left running
  leaves Christmas on 15 January. No answer or an unknown name: by the date. Settings says when it follows the site.
- Two traits, `tv` and `siteTheme`; `OnlineHub::CoreVersion` is 11.
- Checked: 615 Qt tests (1 new) and all 29 UI test files (2 new functions in `tst_rookrelay`) pass, Release. The owner's server gives
  the three answers in the shape built for, and its `<game id>?tv` page opens (by `curl`; the app itself wasn't run against it).
