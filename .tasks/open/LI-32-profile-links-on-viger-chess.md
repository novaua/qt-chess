---
id: LI-32
title: "Profile links on Viger Chess"
type: task
status: open
priority: low
---

# LI-32 Profile links on Viger Chess

Every Viger Chess account has a public page at `<address>/@/<name>`; the update doc's U6 (`docs/rookrelay/chesspp-update-211226.md`).

- `RookrelayServer::profileUrl(username)` as `LichessServer.h:19` does: `webUrl() + "/@/" + <the name, escaped>`
  (a name may have letters outside ASCII, LI-34).
- **A guest has no page:** `OnlineAccount.qml:28` shows "Open profile" for every signed-in account; leave it out when
  the account's kind is `guest`.
- The opponent's page would be new: offer it only when the player has `"profile":true` in `gameFull`
  (`OnlinePlayer::hasProfile`, which LI-30 adds).
- Still no analysis page: `gamePage(true, false)` stays.

Related: LI-30 (adds `hasProfile`), LI-31.
