---
id: LI-32
title: "Profile links on Viger Chess"
type: task
status: done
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

## Resolution

### 2026-12-23 — done (branch: features/profileLinks_231226)

- `RookrelayServer::profileUrl`: `<address>/@/<name>`, the name percent-encoded.
- The profile's "Open profile on ..." is left out for a guest's account.
- New: **Open opponent's profile** in the game's More menu, during and after an online game and in its replay
  (`ChessConnector.OpponentProfileUrl`): only for an opponent with `"profile":true`, and in a replay only while
  the server is still at the kept game's address. Lichess never sends `profile`, so it isn't offered there.
- Checked: ChessQtTests (488) and every UI test file pass (`tst_rookrelay` has the new cases); every screenshot scene
  is as develop's but `more-menu`, 4 px taller (the spacing Qt keeps for a hidden menu item, as for the two there).
  Not clicked through against a real server in a browser.
