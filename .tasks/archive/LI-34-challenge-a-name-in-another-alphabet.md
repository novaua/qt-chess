---
id: LI-34
title: "Challenge a name in another alphabet on Viger Chess (optional)"
type: task
status: done
priority: low
---

# LI-34 Challenge a name in another alphabet on Viger Chess (optional)

The update doc's U8 (`docs/rookrelay/chesspp-update-211226.md`). A Viger Chess name may be in another alphabet (`Ольга`), and anybody can now make an
account. `OnlineClient::isUsername` (`OnlineCore/OnlineClient.cpp:1743`) takes only `[a-zA-Z0-9_-]{2,30}`, so
Chess++ says "That isn't a rookrelay username" and sends nothing.

- For Viger Chess also take letters and marks of other alphabets (`\p{L}`, `\p{M}`); keep refusing `open`, `ai`,
  spaces, `/`, `?` and `.`; escape the name in the path (`challengeUser`, `QUrl::toPercentEncoding`). The server
  answers an unknown name itself.
- `isUsername` is static and also used by `OnlinePage.qml:32`: it has to know the server. A server's method or trait
  changes the plugins' contract: `OnlineHub::CoreVersion` 6 and both plugins' JSON.

Until then such a player can be reached by a link, or sends the challenge themselves.

## Resolution

### 2026-12-23 — done (branch: features/namesInOtherAlphabets_231226)

- `OnlineServer::isUsername` (virtual; the default is Lichess's rule), `RookrelayServer`'s takes `\p{L}` and `\p{M}` too.
  `OnlineClient::isUsername` asks its server, no longer static, and still refuses `open` and `ai`.
- `OnlineClient::challengeUser` escapes the name (or a rematch's id) in the path.
- `OnlineHub::CoreVersion` 6, both plugins' JSON too: build the solution again.
- The length stays 2 to 30 characters: the update doc names no other limit.
- Checked: ChessQtTests (496) and every UI test file pass (new: `Username_AnyAlphabet`, `Challenge_NameEscaped`,
  `tst_rookrelay`'s `test_3a`). No QML changed, so no screenshots were taken. Not tried on a real Viger Chess server.
