---
id: LI-30
title: "Chat on rookrelay: the server has it, the app's traits say no"
type: task
status: open
priority: low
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

To do: ask the owner whether the chat is meant to be there; if so, set the `chat` trait (`CoreVersion` stays: a
trait's value only), check `OnlineChatLine::fromJson` with `color`, record the real answers like `docs/LI-08-Recorded.md`
and run LI-08's window checks (`docs/LI-08-ManualTests.md`) on rookrelay. Related: [LI-08](LI-08-chat-in-lichess-games.md).
