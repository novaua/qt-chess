---
id: LI-34
title: "Challenge a name in another alphabet on Viger Chess (optional)"
type: task
status: open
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
