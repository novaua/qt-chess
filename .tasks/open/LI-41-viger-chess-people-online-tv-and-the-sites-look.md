---
id: LI-41
title: "Viger Chess: people online, Chess TV, and the look of the website"
type: task
status: open
priority: low
---

# LI-41 Viger Chess: people online, Chess TV, and the look of the website

Three small optional things, none needed for the Christmas release. The spec: [`docs/rookrelay/chesspp-update-251226.md`](../../docs/rookrelay/chesspp-update-251226.md), **U14 and U15**. For our server only.

- **U14:** one line on the Online page from `GET /x/online` (people, bots, games), loaded with the page; a link "Watch on Viger
  Chess" to a game's page, `<address>/<game id>?tv`.
- **U15:** with the look on Automatic (needs BL-68), follow the website's: `GET /x/theme` once when the app connects. No answer or an
  unknown name keeps the look; the start of the app never waits for it. By date both show Christmas on the same days, so it matters
  only when the site's owner chooses another look by hand.
