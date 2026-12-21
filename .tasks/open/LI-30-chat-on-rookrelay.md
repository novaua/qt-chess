---
id: LI-30
title: "Chat on rookrelay: the server has it, the app's traits say no"
type: task
status: open
priority: medium
---

# LI-30 Chat on rookrelay: the server has it, the app's traits say no

Found 2026-12-21 in LI-18 step 6's live run (`docs/LI-18-RookrelayRun.md`): the owner's rookrelay server already serves
the Board API's chat, although `docs/rookrelay/chesspp-connection.md` says nothing of it and `RookrelayServer`'s traits have
`chat` false (so the app shows no chat button there, LI-08).

- `POST /api/board/game/<id>/chat` (`room=player&text=…`) answers `200 {"ok":true}`.
- The game stream sends the line as `{"type":"chatLine","room":…,"username":"B","text":"…"}` (the sender's own line too),
  as lichess.org does; seen: the sender's own line.
- `GET /api/board/game/<id>/chat` answers `[{"user":"B","text":"…","color":"black"}]`: **an extra `color` field**, no
  system lines seen (a draw offer was not tried).
- Not yet known: the limits (length, rate), a line after the game's end, `room` `spectator`, how a refusal reads.

**The owner (2026-12-21):** yes, chat is meant to be there; it is part of the server's release 1.0. The server's
side, with every change Chess++ needs: `docs/rookrelay/chesspp-update-211226.md` (#305); the site is now called
**Viger Chess** (the id `rookrelay` stays).

**Plan:** [`docs/LI-30-VigerChatPlan.md`](../../docs/LI-30-VigerChatPlan.md): the update doc's U1–U4 (chat on; whose
line by its `color`; the text cleaned as the server does; a game with a guest: the nine phrases only), in two PRs,
then hand tests. The owner chose the recommended Q1–Q4 (2026-12-21). U5–U8 and a finding are LI-31 to LI-35.

Related: [LI-08](LI-08-chat-in-lichess-games.md) (the chat), LI-18 (the plugin).
