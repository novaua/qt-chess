---
id: LI-23
title: "An unfinished no-clock rookrelay game says \"not playable here\""
type: bug
status: open
priority: medium
---

# LI-23 An unfinished no-clock rookrelay game says "not playable here"

Found 2026-12-01, checking LI-22 against the owner's rookrelay server (`http://u-mac-10.local`).

**What happens:** an unfinished rookrelay game without a clock (an Unlimited challenge, by link or to a player) is
listed in Your games with `canPlayHere` false. Its card on the Online page and in the Continue list shows "Open
on u-mac-10.local" instead of Continue, and Home's Continue doesn't rejoin it. The game itself plays: accepting
the Unlimited challenge started it, and its moves went both ways.

**Cause:** rookrelay, as Lichess, gives a game without a clock the speed `correspondence`
(`/api/account/playing`: `"speed":"correspondence","perf":"correspondence"`, no `secondsLeft`).
`RookrelayServer::canPlay` (`RookrelayConnector/RookrelayServer.cpp`, LI-18 step 5b) refuses that speed, meant for
rookrelay's lack of days-per-move games; but no rookrelay game has days per move, so the speed only ever means "no
clock" there. `OnlineClient::parseOngoingGames` asks `canPlay(speed, source, variant)` for each row.

**Fix:** `RookrelayServer::canPlay` takes any speed (the variant check stays): days per move are kept out where
they can be made, by the traits (`correspondence` false: no Days per move in the pickers). `RookrelayTest`'s
`Server_Traits` expects `canPlay("correspondence", …)` false: it becomes true. A UI test: an ongoing no-clock game
on `FakeRookrelay` (`addOngoingGame`, its `speed` "correspondence") has Continue.

**How to see it:** link a rookrelay account, take an Unlimited challenge, leave the game for Home: its card says
"Open on <host>"; the log says `… "correspondence" "friend" "standard" vs … (not playable here)`.
