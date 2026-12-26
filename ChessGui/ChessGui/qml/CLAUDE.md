# ChessGui/ChessGui/qml/

The app's QML. The C++ it calls: `ChessConnector` (the game), `UserManager`, `Online`, `GameLibrary`,
`AvatarProvider`, `AppInfo`, `Engines` (BL-06), `EngineDownloads` (BL-53), `Characters` (BL-54), `Broadcast` (BL-22), singletons in module `ChessPlusPlus`; their API is in
`.claude/rules/chessgui-cpp.md` and the headers.

## Rules
- The game only through `ChessConnector`, one call per user action (the root's Key Conventions, rule 1).
- A file that uses the services has `import ChessPlusPlus`.
- Online play is `Online.current` (LI-18: the `OnlineClient` of the server chosen on the Online page,
  `AppSettings.onlineServer`, else of the first server plugin), **null without a plugin**: what is always there (the window, Home, the command bars, the game page, the Continue list) reads it
  with `?.` and `??`, and hides online play by `Online.available` (Home's `onlineCard`, Welcome's sign-in
  buttons, the profile's `onlineAccounts`); the Online page and its parts are reached only with it. What is
  every server's (LI-21) reads the hub: `Online.incomingChallenges` (the challenge bar, Home's Play online card)
  and `Online.ongoingGames` (Home's Continue, the Continue list), each row with its `server`, whose Accept,
  Decline and Continue go to that server; the Online page keeps its server's (`Online.current`).
- What a server allows is its traits (`Online.current.server.traits`, the game's `ChessConnector.GameServer`;
  LI-18 step 5), its words its `name` and `webHost` ("Lichess", "lichess.org"): never a server's id or a fixed
  "Lichess" in a page (the speeds of `QuickPairingGrid`, `SeekDialog`, `TimeControlPicker`; `VariantPicker`'s
  `allowed`; Days per move; the game and analysis pages).
- The profile's account on the server the app plays on is `UserManager.currentAccount` (`connected`,
  `needsReconnect`, `username`, `ratings`; every field there without one), not a server's own fields.
- Pages ask for the app's dialogs through signals; `ChessGame.qml` and its parts (`ProfileFiles`, …) own them and
  the window's InfoBars. A page's own confirm or note stays in it (`GamesPage`'s Delete and `SettingsPage`'s
  "Games kept" `ConfirmDialog`; the InfoBars of `MovesPanel`, `OnlinePage`, `ProfilePage`). A page with a dialog
  of its own has `readonly property bool dialogOpen`: the window's `_dialogOpen` reads it, so its shortcuts
  (Esc among them) wait while it is open.
- Every short message goes through `ChessGame.notify()`.
- An item a UI test needs has an `objectName` (`ChessGuiTests/` finds items by it).
- Colours from `Theme` (light, dark, high contrast, and the look: `Theme.look`, BL-67; Automatic by the date, `Theme.clock`, BL-68, or the server's site, `Theme.siteLook`, LI-41); the app's options in `AppSettings` (the QtCore `Settings`).
- `-platform offscreen` (the UI tests, `-Offscreen` screenshots) renders with the software renderer, which has no
  shader effects: an item with `layer.effect` (`MultiEffect`) isn't drawn at all there. Enable such a layer only
  with `GraphicsInfo.api !== GraphicsInfo.Software`, so the item is drawn plain (the move list's and the
  captured strip's piece glow, BL-27).
- Debug and test helpers live only in `ScreenshotScene` (loaded only in `--screenshot` mode), never in the pages.
- A new QML file goes into `qml.qrc`, `ChessGui.vcxproj` and `ChessGui.pro`.

## The window and the pages
- `ChessGame.qml` — the window: a `StackView` with one page (`WelcomePage` on first run, `ProfilePickerPage`,
  `HomePage`, `GamePage`; `route()` picks it from `UserManager` and `ChessConnector.InGame`; before it builds the
  game page it shows "Starting the game…" (`StartNotice.qml`, over the popups) and waits until that is drawn:
  `ChessConnector.waitForStartFrame`). A sign-in a server refused (`UserManager.accountExpired`, LI-24) is the
  window's message on any page, "Your sign-in to <server> expired: reconnect in your profile", until closed; once: a
  request that failed for the same 401 ("Resign failed: Lichess sign-in expired") becomes that message instead, with
  ": reconnect in your profile" (`MessageCenter.signInLost`), and the Online page's error bar says nothing more.
  `ProfilePage` or `SettingsPage` are pushed over Home or the game, `OnlinePage` and `ContinueGamesPage` over
  Home. The InfoBars: under the command bar; on the game page's player column between its cards
  (`GamePage.barsArea`); the challenge bar over every page (Accept / Open on lichess.org, Decline, Hide; a sound
  and the taskbar flash for a new one).
- `GameSounds.qml` — every sound the app plays, one instance in the window (objectName `gameSounds`), with the
  sound effects switch and the volume. `play(name)` at once (check, low time, a challenge, a chat line, SettingsPage's
  preview through `soundPreviewRequested`); `playWhenSeen(name, then)` once the board shows the position
  (`ChessConnector.boardIdle`; at once while reviewing): a move's check (`then`: the "Check" message, with sound
  off too; told once, and only if the board still shows a check then), the mate and the win. Only a move's own sound, from its own Connections, plays as the slide starts.
  `played(name)` for the UI tests. A new sound goes here, not into a page.
- `MessageCenter.qml` — the messages' state, one instance in the window (`messageCenter`, `window.messages` for
  `ScreenshotScene`): the game's state (`statusKind`: an offer, the opponent left, the lost connection; Claim
  victory), the short message (`notify()`, which `ChessGame.notify()` forwards; 4 s, an error until closed) and
  the recent messages (`model`, `unseen`, `addRecent()`, `resetForUser()`). The window draws them
  (`CommandBarMessage`s, the InfoBars, `MessagesFlyout`) and tells it what they show (`shortShowing`,
  `statusFits`, `flyoutOpen`).
- `LichessChallenges.qml` — the Lichess challenges' state, one instance in the window (`lichessChallenges`,
  `window.challenges` for `ScreenshotScene`): the player's challenge waiting for the opponent (`pendingId`,
  `opponentName`, `rematch`; `resumePending()`, `clearPending()`; a rematch is withdrawn by `ChessConnector.endGame()`; it asks the window to
  open or close `ChallengeDialog`) and the ones to the player, of every server (`challengesShown`, `challenge`,
  `text()`: "on Viger Chess" for one not of the current server, `canAccept(c)`: another server's only without an
  online game on the board, finished too ("Leave this game first"), nor a start under way, `accept(c)`, `decline(c)`, `hide(c)`). The challenge bar and the dialog stay in the window; a new one's sound is GameSounds',
  the taskbar flash the window's.
- `ProfileFiles.qml` — a profile's export, import (`ImportConflictDialog` when it is here already) and delete
  (`deleteProfileConfirm`), with their dialogs; one instance in the window (`profileFiles`), which forwards the
  pages' requests and `inspectImport()` for the `import` scene. `DataCheckNotices.qml` — BL-20's notices (games set
  aside, the rating or the statistics restored): `tellAll()` once the window is up, then on each load.
- `LeaveFlow.qml` — leaving the game on the board: Home and Esc (`leave()`), Switch user (`switchUser()`),
  Resign (`resign()`) and closing the window (`windowClosing(event)`, from its `onClosing`), with their dialogs
  (`resignConfirm`, `switchUserConfirm`, `leaveOnlineDialog`; `onlineDialog` for `ScreenshotScene`); one instance
  in the window (`leaveFlow`). Each answer is one `ChessConnector` call. A running Lichess game asks first; its
  Resign leaves once Lichess has ended the game (`resignAndLeave()`; a resign Lichess refuses stays: `resignAndLeaveStopped`, LI-13), and after a Quit the window closes then:
  the window's `gameInfoChanged` calls `leaveFlow.gameInfoChanged()` after `route()`, and `quitRequested` closes it.
- `HomePage.qml` — account menu; Continue: the only unfinished game directly, two or more:
  `ContinueGamesPage` (`ChessGame.continueGames()`); action cards, among them **Games** (Ctrl+O): `GamesPage`;
  "Robot vs robot" (`robotsCard`, BL-52) while `AppSettings.robotGames` is on (the default; Settings → Computer).
- `ContinueGamesPage.qml` — every unfinished game: the kept local games first as `GameCard`s
  (`GameLibrary.unfinishedGames`), then every server's (`Online.ongoingGames`) as `OngoingGameCard`s, and
  `OngoingGamesRefresh { allServers: true }` (its Refresh is the command bar's `refreshGamesButton`).
- `GamesPage.qml` — the games library, objectName `library`: every kept game as a `GameCard`, Open (a replay) or
  Continue, Export PGN, Delete; a `ListView` of rows of cards, so only those in view are made (BL-61: never a `Repeater`
  over all games); the filters All · vs Robot · Two players · Online (`kind === "online"`, every server's) · Unfinished · Robots
  (`kind === "robots"`, BL-52: only while the setting is on or there are such games), how it
  ended (`GameRecord::ending()`) and newest or oldest first (BL-62). A kept online game (LI-14) is only opened: its card's
  menu has Open on <its host>, Open the analysis there and Copy link too, as
  `OngoingGameCard`'s. Every card's menu (`cardMenuButton` "…", a right click, the Menu key): Export PGN, Delete. `games.js`: the words for a kept game (a Lichess one:
  "GM Magnus (2850)", `details` "Rapid 10+5 · Rated", `dayAndMoves` "As White · 20 Nov 2026 · 3 moves"), shared with Home and the Continue list.
- `OnlinePage.qml` — pushed by "Play online" (`onlineCard`): with two server plugins or more, "Play on" and the
  server switch first (`serverSwitch`: `Online.setCurrent`, remembered in `AppSettings.onlineServer`; LI-18 step
  5b); where the traits have `tv`, who is online and "Watch on …" (`onlineNow`, `watchTvButton`, LI-41; links through `openLink`, which the UI tests replace); without a sign-in there, its `OnlineAccount` (`accountCard`: link or reconnect on the page itself); the challenges to the player with Accept and
  Decline… with Lichess's reasons; the server's unfinished games (`yourGamesCard`, only when there are any or they
  couldn't be loaded; without any `noGamesRow`, a line with Refresh) as `OngoingGameCard`s, one row until `showAllGamesButton`, and `OngoingGamesRefresh`; Quick
  pairing (`QuickPairingGrid`, lichess.org's tiles that can be played here: a click seeks a random opponent
  (`Online.current.startSeek`); without `fastSpeeds` no Bullet and Blitz but a link, `fastOnWebButton`; Custom: `SeekDialog`; Rated /
  Casual, `AppSettings.quickRated`, `quickChess960`; LI-40, where the traits have `seekWishes`: `quickAllowBots` (`AppSettings.quickBots`,
  casual only: off while Rated is chosen) and the tiles `quickTile_any_<speed>`, `Online.current.startSpeedSeek`), and `NearSeeks` (`nearSeeks`) under the waiting line: who else is waiting, `nearSeekPlay_<id>`, `widenSeekButton`; the seek goes on when the page is left, shown in every
  command bar (`SeekIndicator`); `BotsCard` (`botsCard`, LI-39: only where the traits have `bots` and any is online; a tile, `bot_<name>`,
  fills `challengeCard` with its name and 5+3 and scrolls to its button; a bot needs a clock, `botNeedsClock`, and is played rated only while the server says so); join by link; last, folded at each opening, a new challenge (`challengeCard`; a link, or to a named Lichess player, the only way to play
  Blitz; its Variant row, `AppSettings.onlineChess960`, apart from the local dialogs', and the Chess960 rating
  when chosen; before it `recentGamesCard` (LI-15), folded too: `RecentGames.games` as `RecentGameCard`s, asked for only once
  it is unfolded, More, Refresh; LI-27: Rated / Casual, `challengeRated`, `AppSettings.challengeRated` (casual by default), only
  with a clock or days and where `_ratedAllowed`). `timecontrols.js`: the clock presets, shared with `TimeControlPicker`; `lichess.js`:
  Lichess's words for a game, shared with the Continue list.
- `GamePage.qml` — command bar, the board between two `PlayerCard`s with a `CapturedStrip` and "+N" (LI-26: while an
  online game waits for a first move, the side to move's card shows its time left there, `firstMoveCountdown` from
  `ChessConnector.FirstMoveSeconds`, yellow from 20 s, red from 10 s; LI-28: after a random 20–40 s of silence
  before the player's own first move (the player White vs the robot or online, any server; the player Black only
  where the server awaits the first move, Quick pairing, and then after 10–20 s; not two players), once per game,
  the pieces that can move wiggle, `ChessConnector.movableSquares()`, not with Reduce animations, and
  `firstMoveNudge`: the window's low-time sound and taskbar flash; all off with Settings' "Nudge before my first
  move", `AppSettings.nudgeFirstMove`, on by default) (in a wide
  window where that gives a bigger board, the cards go `stacked` in a column left of the board, `area.side`: the name in up to two lines, the detail under it; in a row the detail shows whole or not at all); the
  moves (`MovesPanel` + `MoveList`) beside the board or in a bottom sheet; `ResultCard`, never over the board (BL-64): in a wide window at
  the top of the moves panel (`inPanel`: Rematch and New game; Analyse and the review buttons are the panel's), in a narrow one a low card over the bottom player card and the sheet's handle (Review,
  Analyse and Close too; closed, the handle's Result, `showResultButton`, brings it back; it waits while the sheet is open), "You won" / "You lost" only where one player is at the board (`_outcome`), the trophy not for a loss (a rated
  online game's "Rating 1531 +8" once the server told it: `ChessConnector.PlayerRatingChange`, LI-20); `EvalBar`
  and `AnalysisSummary` (the moves panel; "Best was …" in green) for an analysed game; Analyse in the moves panel, on the narrow window's card
  and in More. A Lichess game from Quick pairing (`ChessConnector.CanSeekAgain`, LI-16) has **New opponent** in
  New game's place on `ResultCard` (`ChessConnector.newOpponent()`; busy "Looking for
  an opponent…", on the narrow card "Seeking…", while `Online.current.seeking`; the page stays until the seek's game replaces it; Ctrl+N too). LI-08: an online
  game with chat (`ChessConnector.ChatAvailable`, finished too) has a 56 px **strip for the chat button** that the layout
  reserves, so nothing is covered (`chatStrip`: at the right in a wide window, and in a narrow one when the width
  allows; else above the moves sheet's handle; the button follows the sheet), `ChatButton` (objectName `chatButton`,
  badge `chatBadge`) and, above it while `ChessConnector.ChatOpen`, `ChatPopup` (`chatPopup`); the page's `dialogOpen`
  is true then, so Esc closes the chat, not the game (the window's `C` shortcut → `openChat()`); the page closes the
  chat when it is left or the chat goes (`ChatOpen = false`). In a narrow window where the open panel lies over board squares (`chatCoversBoard`), a click elsewhere closes it (`chatDismiss`, BL-46) instead of being swallowed; clear of the squares, the board stays playable. The review bar's **Play from here** (`MovesPanel`, the sheet handle in a narrow window) → its menu
  (vs computer… / Two players…) → the setup dialogs' `openFrom(position)`. More has **Open opponent's profile**
  (`opponentProfileMenuItem`, LI-32) during and after an online game, and in its replay, while `ChessConnector.OpponentProfileUrl` isn't "".
  **Robot vs robot** (BL-52, `mode` `"robots"`): watched only, no Resign, takeback or draw; the command bar has the speed
  (`robotsSpeedButton` with its menu, `AppSettings.robotsSpeed`; `robotsBulletSpeed` in a Bullet game, Fast at first) and Pause / Go on (`robotsPauseButton`, the window's `P`)
  until the game is over; the cards are `ChessConnector.Robots`' two (a level: the engine's name, "Level 3 · …" beside it).
- `WelcomePage`, `ProfilePickerPage`, `ProfilePage`, `SettingsPage` — first run (a button per server with a browser sign-in and "Create local profile"; the guests-only servers behind `otherServersButton`), "Who's playing?", the profile (its avatar, `avatarButton`, shows and hides the `AvatarPicker`),
  the settings (Appearance's "Look": `lookBox`, `AppSettings.look`, BL-67; "Pieces": `PieceSetPicker`, BL-43; Gameplay's "Nudge before my first move" switch, LI-28; `BroadcastCard`, BL-22: `AppSettings.broadcast…`, which `ChessGame.qml` binds to `Broadcast`; About's two rows open `AboutDialog` and `ShortcutsDialog`, which are the page's own). The profile's "Online accounts" (`onlineAccounts`, LI-18 step 4): one `OnlineAccount` (`foldable`: one line with "Connect…" until clicked, while not linked) per loaded
  server (`Online.providers`; objectName `account-<id>`, its buttons `link-<id>`, `disconnect-<id>`): linked (the
  ratings, its public page from `server.profileUrl`, `openProfile-<id>`, not a guest's: LI-32, Disconnect… → the window's `disconnectAccountConfirm`), its
  sign-in expired (Reconnect), or what its traits offer (step 5b): Link in the browser, a token
  (`server.tokenHint`; behind Advanced where the browser is offered), Play as a guest (`guest-<id>`), and the
  server's address where it is the player's (`address-<id>`, a warning for plain HTTP). Welcome: one button per
  server with a browser sign-in ("Continue with Lichess", objectName `continueWith_<id>`) or guests ("Play on
  Viger Chess as a guest", with its address). A guest where the server's `guestsRated` is false has no Rated choice
  in Quick pairing (`guestCasual`); the Custom seek takes only a server's `clocks` when it lists them.

## The board
- `ChessBoard.qml` — one geometry for all layers (`squareX/Y`, `squareAt`, a1 bottom left; turned for Black by
  `rotation`); the layers made behind a `LayoutGate`; the click `TapHandler`; the drag state (`dragFrom`,
  `dragPoint`, `dropSquare`) and the dragged piece under the pointer; coordinates (`MarkerRow`, `MarkerColumn`:
  only the shown set, the labels' size fitted once); the promotion dialog (`PawnPromotionOptions`).
- `ChessBoxes.qml` — the squares and their highlights (last move, premove, check, flagged king, selected piece,
  drop square: one item each, moved to its square).
- `NavigationLayer.qml` — the legal-move dots (premove targets in red). A target that takes a piece
  (`ChessConnector.CaptureSquares`: the other side's piece there, or en passant) shows its four corners in the
  dot's colour instead, as lichess.org, from a second instance under the pieces (`kind: "captures"`, objectName
  `captureLayer`; the corners a clipped Rectangle ring, made once per square; `ChessBoard` reads the targets
  once for both layers).
- `ChessFigures.qml` — the pieces, one item per row of `ChessConnector.Pieces` on its square; it slides when the
  square changes, a captured one fades out; a `DragHandler` per piece of the side to move, or of the player during
  the opponent's turn (a premove); drop → `ChessConnector.movePiece`. A piece rocks in place a moment when its
  square is in `ChessBoard.wiggle(squares)` (LI-28; its image turns, `wiggling`).
- `MoveArrows.qml` — on a judged move, over the pieces: the move played in its mark's colour and the engine's best
  in green.

## Shared components
- `Theme.qml` (also `levelColor(level, count)`: the computer levels' colours), `AppSettings.qml` (singletons), `SettingRow`, `AppDialog`, `ConfirmDialog`, `InfoBar`,
  `AppMenu` and `AppComboBox` (never a plain `Dialog`, `Menu` or `ComboBox`: the Fluent style paints those grey in every look; `PopupTint` is the surface of the last two),
  `Ribbon` (BL-69: the Christmas look's strip along the window's top edge, one in the window, over the pages; no room, no clicks),
  `Snow` (BL-69: 32 flakes behind the pages while `Theme.snowing`; a page's background is `Theme.pageBg`, never `windowBg`, or it hides them),
  `IconButton`, `HomeCard`, `BoardPreview`, `ChoiceRow`, `SectionCard` (`foldable`: its title, `foldButton`, folds it; its user hides the content by `expanded`), `AvatarPicker`, `FocusRing` (keyboard
  focus outline for custom-drawn items).
- Piece images only through `Theme.piece(key, set)` ("N" White's knight, "n" Black's; `set` left out: the chosen
  one, `AppSettings.pieceSet`, so every binding follows a change at once). A piece `Image` sets `sourceSize` to
  the size it is drawn at (or more, when small): left out, the ~300 px picture is shrunk on the GPU and its
  outlines come out jagged (BL-45). The sets: `Theme.pieceSets` (Classic
  the default; an id this version doesn't know draws Classic). `PieceSetPicker`: a tile per set (objectName
  `pieceSet_<id>`), its pieces on the board's squares.
- `CommandBar` (`messageArea`: the item over which short messages show; at its right end `SeekIndicator`: a seek
  waiting, its menu with Cancel seeking).
- `CommandBarMessage` — a message over the command bar, taking no room: "Check", "Game saved", an offer with
  Accept / Decline, the lost connection, the opponent left (Claim victory: `ChessConnector.CanClaimVictory`;
  closable). A short message takes the state's place for its time (an error until closed), but an offer or Claim
  victory is hidden at most 4 s ("Check" not at all) and takes the place back at once when it comes; text without
  buttons is cut short to fit (all of it on hover); with buttons its `shortText` takes the place of a text that
  doesn't fit whole ("Takeback?", "Draw?", "Rematch?", "Opponent left · 12 s": LI-25, they fit the smallest window,
  so an offer never shrinks the board; also without buttons, rather than a text cut short); only what doesn't fit
  even so falls back to the InfoBar.
- `ChatButton` (round 48 px: the unread badge "9+", a pulse until opened, a still ring with Reduce animations) and
  `ChatPopup` (LI-08; lichess.org's chat: "Chat room" with the on/off switch `chatSwitch`, lines `name: text` with the
  title before it, our own name in the accent colour, the server's lines grey italics; the phrase chips
  `chatPhrase-<n>` from `ChessConnector.ChatPhrases`; the input `chatInput`, "Please be nice in the chat!", 140
  characters, Enter sends; off in a `ChessConnector.ChatPhrasesOnly` game, "With a guest, only these phrases can be sent"; the failure under it, `chatError`). A panel in the page, not a Popup, no scrim: the board
  stays playable. All its state is `ChessConnector`'s. A line that comes while it is closed: the window's
  `chatLineReceived` → the "chat" sound and a Recent messages line, no short message.
- `MessagesFlyout` — the recent messages: the last 20 of the session, an open offer still answerable; "Recent
  messages" in the game's More menu and Home's account menu, Ctrl+M, a dot for new ones (`NewMessagesDot`,
  `RecentMessagesMenuItem`); cleared when the profile changes.
- `GameCard` — a game: a `BoardPreview`, who, whose turn or the result, Continue / Open, two lines of details, "…" for its menu (`hasMenu`).
  `OngoingGameCard`: one of `Online.current.ongoingGames`, or of `Online.ongoingGames` (its `server`: its host,
  and Continue there); a right click opens its menu: Continue (a game playable
  here), Open on <its host>, Copy link (`AppInfo.copyToClipboard`, "Link copied"); `serverLabel`: "Lichess · ".
- `OpponentTiles` (the setup dialogs' opponents, avatar and name, five in a row: the characters `character_<id>`, the
  profiles `opponent_<id>`, Guest's id ""; a double click starts). `GameRules` (their variant and clock folded into one line that says them, `rulesLine`,
  "Standard · No clock"; a click opens `VariantPicker` and `TimeControlPicker` under it and scrolls to them; the last item of its
  dialog; `hasVariant` false: only the clock).
- `TimeControlPicker` (the clock tiles of the setup dialogs and the challenge card), `VariantPicker` (the setup
  dialogs' Variant row, Standard / Chess960, `AppSettings.chess960`; none in Play from here; `online`: the Online
  page's, `AppSettings.onlineChess960`).
- `BusyButton` (a button whose action waits for Lichess: `busy`, a ring in the icon's place and `busyText`; set
  `idleText` / `idleIcon`), `BusyRing` (spinning, or a still clock with Reduce animations).

## Dialogs
- Setup: `RobotPicker` (one robot: Levels | Characters, then the character, or the engine and the level; `choose(state())` puts a
  choice back) is `ComputerGameDialog`'s opponent, and there are two in `RobotsGameDialog` (BL-52, `robotsDialog`, made on its first
  opening by `ChessGame.openRobotsDialog`): `whiteSeat` / `blackSeat` say who plays and pick whose picker shows (`whiteRobot`,
  `blackRobot`), `swapRobotsButton`; its choices are kept apart from the others' (`AppSettings.robots…`).
  `ComputerGameDialog`, `TwoPlayerDialog` (both: the opponent, the side, then `GameRules`, `computerRules` / `playersRules`; they fit the smallest window folded, BL-64), `ChallengeDialog` (a Lichess
  challenge waiting for the friend or a named player; "Don't wait" for one without a clock, LI-37), `SeekDialog` (Quick pairing's Custom tile: the player's own
  clock or days per move; Seek off below Rapid), `LeaveOnlineDialog` (in `LeaveFlow`: Leave / Resign / Stay when
  leaving or closing during a running Lichess game).
- Profiles: `CreateUserDialog`, `ImportConflictDialog` (in `ProfileFiles`), `RestoreBackupDialog`.
- Others: `LevelsHelpDialog` (the five computer levels: F1, the robot's avatar; an engine without a strength limit
  gets the picker's hints, `hintWithoutElo`), `ApplyMovesDialog` (moves typed in UCI: `ChessConnector.applyMoves`),
  `EnginesDialog` (BL-06, Settings → Computer → Manage…, in `SettingsPage`: `Engines`' rows `engine_<id>` with
  `engineChoose_`, `engineState_`, `engineCheck_`, `engineRemove_`, the path and the author as the name's tooltip, the path also under it when two share a name or a check failed; Add engine… is a `FileDialog`, then
  `Engines.add`; step 4: `findEnginesButton` → `Engines.find("")`, `lookInFolderButton` → a `FolderDialog`, then
  `Engines.find(folder)`, `findStatus`, the found rows `found_<n>` with `foundAdd_<n>` → `Engines.add`; a find that
  found any scrolls the list, `enginesScroll`, to its `foundTitle`: BL-56; BL-53: under the list `EngineDownloads`' rows `download_<id>`, `downloadText_`, `downloadBar_`,
  `downloadButton_` → the question `downloadConfirm`, `downloadCancel_`; Settings' `downloadStockfishButton`, without an engine, →
  `openForDownload(id)`: asks once the version is known; a download that ends with the dialog closed is the window's message), `AboutDialog` (version, links, licences; its engine line, `aboutEngines`,
  drops the author's own trailing full stop, as its sentence goes on: BL-57), `ShortcutsDialog` (every key: a new shortcut goes into
  its list). `ComputerGameDialog`'s **Engine** box (`computerEngine`, rows `computerEngine_<id>`; BL-06 step
  3): `Engines.gameEngines`, shown with two or more; the last one picked (`AppSettings.computerEngine`), Play from
  here's game's (`PlayFromHere.engineId`); the dialog's `engine` (`engineInfo`) drives its note
  `computerEngineNote` ("…aren't rated", a non-bundled one), its Variant row (`playsChess960`), the level's hint
  and the levels help's `engine` from the setup. The robot's card "Lc0 … · level N"; the window tells
  `Engines.fallbackMessage` once (`ChessGame._tellEngineFallback`) and asks before a Continue without the game's
  engine (`continueWithoutEngineConfirm`, `ChessConnector.continueWithoutEngine`).
- BL-54: `ComputerGameDialog`'s **Levels | Characters** (`computerOpponents`, `AppSettings.vsCharacter`): on Characters a
  `CharacterPicker` (`characterPicker`, tiles `character_<id>` and the chosen one's strength and bio, from `Characters.available`, the last one picked
  `AppSettings.computerCharacter`; without those that don't play Chess960 when it goes on from such a game) and `characterNote` (its engine, never rated) stand in place of the engine and the
  level. The dialog scrolls in a low window (`computerDialogBody`). In the game the robot's card has the character's
  name, avatar and strength, and its avatar only a tooltip (no levels help). Step 3: `networkHint` (Lc0 is there, no Maia
  network is), and in `EnginesDialog` an engine's **Networks** (`networks_<id>`, `addNetwork_<id>` → a `FileDialog`, then
  `Engines.addNetwork`; rows `network_<file>` with `networkState_`, `networkCheck_` (a bad one's), `networkRemove_`; BL-53: `getMaia_<id>` while it lacks a Maia network → `downloadConfirm`, then `EngineDownloads.downloadNetworks`, `maiaText_`, `cancelMaia_`).

## Tooling
- `ScreenshotScene` — the `--screenshot` scenes (the `run-chess-app` skill); `SceneInput` plays them with the
  mouse.
