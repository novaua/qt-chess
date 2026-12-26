---
id: LI-39
title: "Viger Chess: a list of bots to play"
type: task
status: done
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

## Resolution

### 2026-12-26 — U11 (branch: features/playABot_261226)

- The trait `bots` (Viger Chess only; `OnlineHub::CoreVersion` 9, the plugins' JSON too: build the solution again);
  `OnlineClient::loadBots` / `askBotRated`; `BotsCard.qml` on the Online page.
- A bot's tile fills the page's challenge card: its name, Real time, 5+3 unless the player has picked a clock; the page scrolls to its
  button. "No clock" with a bot's name: said, and the button is off. Rated is offered only while the bot's `botRated` is true.
- Checked on the owner's server: `/x/bots` and `/api/user/<bot>` answer as the spec says (`botRated` false for the two bots asked).
- Tests: `RookrelayTest::Bots_LoadedAndRated`, `tst_rookrelay` test_3b (a guest's 5+3 game in two clicks, against the fake
  server); all of `ChessQtTests` (590) and the UI tests passed. Not tried: a game with a real bot; the Rated choice on the page with a linked account.
