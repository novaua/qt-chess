---
id: LI-39
title: "Viger Chess: a list of bots to play"
type: task
status: open
priority: medium
---

# LI-39 Viger Chess: a list of bots to play

Today a bot can be challenged only by typing its name. The spec: [`docs/rookrelay/chesspp-update-251226.md`](../../docs/rookrelay/chesspp-update-251226.md), **U11**. For our server only.

- A "Play a bot" list on the Online page from `GET /x/bots` (public): name, level, "in a game". Loaded when the page opens and on
  refresh, no polling. An empty list hides the section.
- A click opens the usual challenge dialog with the name filled in. Bots decline a game without a clock. Rated only where the
  bot's `GET /api/user/{name}` has `botRated: true`; guests always play casual.

**Done when:** a guest starts a 5+3 game with a bot in two clicks.

The spec's answer is from the server's code, not seen from a running server with bots online: check it there first.
