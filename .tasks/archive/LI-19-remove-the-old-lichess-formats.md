---
id: LI-19
title: "Remove the old Lichess formats (before LI-18 step 4)"
type: task
status: done
priority: low
---

# LI-19 Remove the old Lichess formats (before LI-18 step 4)

The owner (2026-11-29): until the first public release Chess++ keeps no compatibility with its older versions or
old file formats. Since LI-18 step 4 (#265, #266) a Lichess sign-in is an online account (`users.json`
`accounts`) and a kept Lichess game is a record of kind `"online"`; nothing writes the old formats any more.
Remove the code that still **reads** them, on one condition: **no capability is lost** with the new format.

## What reads the old formats today

- `UserManager::accountsFromJson` (`UserManager.cpp`, "Before LI-18 step 4"): a profile without `accounts` gets its
  `lichessToken` / `lichessUsername` / `lichessExpired` / `lichessRatings` as a Lichess account at lichess.org;
  `oldLichessServer()` / `oldLichessAddress()` (`UserManager.h`). Also reached by an import (`readImport`), so an
  old `.chessprofile` brings its Lichess username in.
- `OnlineGameInfo::fromOldLichessJson` (`gamelibrary.cpp`) and the `kind == "lichess"` branch of
  `GameRecord::fromJson`: LI-14's record (kind `"lichess"`, a `"lichess"` object) read as an online game on
  lichess.org.
- Their tests: `UserManagerTest` `Accounts_OldLichessFields_Migrated`, `GameLibraryTest`
  `AnOldLichessRecord_ReadAsAnOnlineGame`; the comments and docs that name them (`chessgui-cpp.md`'s Online
  accounts and online game, `gamelibrary.h`, `UserManager.h`).

## Nothing lost (checked when the plan was written; check again before removing)

- Account: the new one holds all the old fields had (token, username, expired, ratings) plus server, address
  and kind.
- Game: `OnlineGameInfo` holds all the old `"lichess"` object had (id, rated, speed, days per move, both players)
  plus the server's id and name and the page. The statistics key stays `"lichess"` (the server's id).

## Before removing: the owner's own data

- `users.json` is converted by any save once a build with LI-18 step 4 has run: check that every profile has
  `accounts` and no `lichess…` field.
- **Game files are not converted on their own**: an old record stays kind `"lichess"` on disk until it is written
  again. Without the reader it would load as a game of an unknown kind (no server, no page, no players). Look in
  every profile's `users/<id>/games/*.json` for `"kind": "lichess"`. If there are any, the owner chooses: re-save
  them once (a one-off, not shipped code), or let them go.
- Old `.chessprofile` exports made before step 4 would come in without their Lichess username (the token never
  came through an export anyway: reconnect, as before).

## Done when

- The readers, `oldLichessServer` / `oldLichessAddress` and their tests are gone; the docs no longer mention the old
  fields or kind `"lichess"` as read.
- ChessQtTests and the UI tests pass; the owner's data folder still shows the Lichess account and the kept Lichess
  games.

Related: LI-18 (step 4 made the new formats), LI-14 (the kept Lichess games).

## Resolution

### 2026-12-21 — done (branch: features/removeOldLichessFormats_211226)

- **The owner's data checked first** (`%LOCALAPPDATA%\ChessPlusPlus_Inc\ChessPlusPlus`, read only, no values
  printed): `users.json` version 3, all 3 profiles with `accounts` (lichess; lichess and rookrelay; rookrelay) and
  no `lichess…` field; the 60 kept game files are kinds `computer` 36, `local` 1, `online` 23: none `"lichess"`, so
  nothing to re-save. (`ChessPlusPlus_Inc_Faild\ChessPlusPlus`, an old copy the app never reads, still has a
  version-1 `users.json` with the old fields.)
- **Nothing lost:** as the ticket says; the account and `OnlineGameInfo` hold every old field.
- **Removed:** `UserManager::accountsFromJson`'s fallback to the `lichess…` fields (a profile without `accounts`
  has none), `oldLichessServer()` / `oldLichessAddress()`, `OnlineGameInfo::fromOldLichessJson` and
  `GameRecord::fromJson`'s `kind == "lichess"` branch; the tests `Accounts_OldLichessFields_Migrated` and
  `AnOldLichessRecord_ReadAsAnOnlineGame`; `chessgui-cpp.md`'s two mentions.
- **Tests:** ChessQtTests (Debug) without `LichessNetworkTests`: 423 of 424; the one failure,
  `SendChat_PostsTheRoomAndTheText`, is flaky and unrelated (its answers' order): filed as BL-50.
  `scripts\Run-UiTests.ps1 -Build` (Release): 19 files, 0 failed.
