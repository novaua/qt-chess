---
id: LI-24
title: "A revoked rookrelay token signs out with no message the player sees"
type: bug
status: done
priority: medium
---

# LI-24 A revoked rookrelay token signs out with no message the player sees

Found 2026-12-01, in the rookrelay acceptance test (ChessPpServer M2-06, scenario 3), against
`http://u-mac-10.local`, Release build at `ae37e92`.

**What happens:** the owner linked Chess++ with a rookrelay API token, then deleted the token on the web site.
Chess++ was signed out, but the owner saw no message: "Chess++ is not logged in when revoked. Did not see any
messages."

**From the log:** the 401 was received and handled:

```
[2026-12-01 22:38:20] OnlineClient: "event stream" lost; reconnecting in 1000 ms
[2026-12-01 22:38:21] OnlineClient: "event stream" error | HTTP 401 | ... "Host requires authentication"
[2026-12-01 22:38:21] OnlineClient: 401 for "/api/stream/event" - the token is no longer valid
[2026-12-01 22:38:21] OnlineClient: token "cleared"
```

So `checkAuthExpired` emitted `authExpired`, and `needsReconnect` should be set. Its text exists on Home
(`HomePage.qml`, "… sign-in expired: reconnect in your profile") and on the account card
(`OnlineAccount.qml`). The owner was most likely on the Online page, which says nothing.

**Wanted:** wherever the player is, a notice at the moment the sign-in is lost ("Sign-in to u-mac-10.local
expired. Link again"), and the Online page showing the same state as Home. The same holds for Lichess.

**How to see it:** link a rookrelay account with an API token (web: `/me` → API tokens), stay on the Online page,
delete the token on the web. Within about a second the log says "the token is no longer valid"; the page shows
nothing.

## Resolution

### 2026-12-02 — fixed (branch: bugs/revokedTokenNotice_021226)

- **Cause:** a 401 marked the account expired (`UserManager::setAccountExpired`) and the pages followed it
  (the Online page already swaps its sections for the "<server> account … expired. Reconnect it in your profile"
  card, Home's card says it too), but nothing told the player at the moment it happened: the owner saw the
  page go to "not linked" with no message saying why.
- **Fix:** `UserManager::accountExpired(server)`, emitted once per token by `setAccountExpired`; the window
  (`ChessGame.qml`) makes it its message on any page, critical (until closed, kept in Recent messages): "Your
  sign-in to rookrelay (u-mac-10.local) expired: reconnect in your profile" (a server with an address shows
  it), "Your sign-in to Lichess expired: …". The Online page's card got an objectName (`accountCard`).
- **Tests:** `FakeLichess.revokeToken()` (the event stream cut, every `/api/` call 401). `tst_rookrelay`
  `test_4c_revokedTokenSaid`: on the Online page the token is revoked → the message, Recent messages, the
  page's card, no quick pairing, Home's card. `UserManagerTest`: `accountExpired` once per token. Passed:
  `tst_rookrelay` (9/9), every UI test file, `ChessQtTests` UserManager (45/45).

### 2026-12-02 — review fixes (branch: bugs/reviewFixesLi24to26_021226)

- A 401 on a request (a seek, an accept, a game action) was said twice: the window's notice and the request's own
  "<server> sign-in expired". Now once: the notice waits 500 ms (`MessageCenter.signInLost`), and a request's failure
  that says it in that time becomes the message, with ": reconnect in your profile"; the Online page's error bar says
  nothing while the account isn't connected. `tst_rookrelay` test_4c: a seek's 401 first, one message, no error bar.
