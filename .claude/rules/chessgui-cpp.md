---
paths:
  - "ChessGui/ChessGui/*.{h,cpp}"
---

# ChessGui's C++, class by class

The folder's map is `ChessGui/ChessGui/CLAUDE.md`; the QML in `qml/CLAUDE.md`. A ticket ID in brackets says
where the full story is.

## The game: `ChessConnector` (`chessconnector.h/cpp`)
The C++/QML bridge for the chess game: `Q_PROPERTY` bindings and slots that QML calls, **one call per user
action**; it owns the `Game`, the robot (`RobotSeat`), the `MoveGate`, the `GameClock` and the
`GameAnalyzer`, and writes the game's record into `GameLibrary`.
- **Starting:** `startComputerGame` / `startLocalGame(…, chess960)` (`StandardGame`, `RandomChess960` or a
  number); `Chess960`, `StartPositionNumber` (`GameTitle` ends "· Chess960 #N", the cards' details begin with
  it). Rematch, continue, replay and Play from here keep the start. `waitForStartFrame`: the window draws
  "Starting the game…" before it builds the game page.
- **Moves:** castling input as lichess.org (`moveTarget`: the king onto its rook, or onto its castling square
  when no move of its own goes there; also a premove). The review and replay positions are replayed from the
  start (`shownGame`).
- **Premove** (LI-05; vs the robot and on Lichess, not two players): during the opponent's turn `figureSelected` /
  `movePiece` set `PremoveFrom` / `PremoveTo` instead of moving (`PremoveDots`: the dots are premove targets;
  `CaptureSquares`: which targets take a piece); played right after the opponent's move if legal then, else
  dropped silently; `cancelPremove()` (right click, Esc).
- **Kept games** (see `GameLibrary`): the record is written with every move, takeback, result and when the game
  is left (`updateRecord`, `keepGameOnLeave`); leaving a local game never asks. `continueGame(id)` resumes an
  unfinished one (the robot at its level, or two players; the clock as left), `openGame(id)` replays any (mode
  `"replay"`); both refuse a record that can't be played (`keptGameFailed`).
- **Play from here** (BL-19 step 4): `PlayFromHere` is `{ gameId, ply, move, whiteToMove }` only while reviewing
  (the shown position of a replay, or of a local game stepped back once it is over; never a game going on), else
  `{}`. `startComputerGameFrom` / `startLocalGameFrom(gameId, ply, …)`: a new game with that game's first moves, a
  fork (`forkOfId`, `forkPly`): those moves aren't taken back and the clock doesn't count them.
- **Rematch:** `rematch()`: on Lichess always the other colour; vs the robot or two players it swaps the player's
  side when `RematchSwapsColours` (`AppSettings.rematchSwapsColours`, on by default; #193), for that game only
  (`applyPlayerSide`, not saved). Our Lichess challenge made with a game on the board is its rematch: `endGame()`
  (leaving it, `switchUser`) withdraws it while it waits (BL-36). **New opponent** (LI-16): `CanSeekAgain` (the
  Lichess game was paired by Quick pairing, `OnlineClient::canSeekAgain`), `newOpponent()` on a finished one:
  withdraws our waiting rematch, then the same seek again (`seekAgain`); the game stays until the new one starts. The setup dialogs offer the side last chosen in them (`AppSettings.computerSide`,
  `twoPlayerSide`).
- **A Lichess game's players** (LI-07, LI-11): both cards show the Lichess players. `PlayerName` is the Lichess
  name (`shownPlayerName()`; the result and the messages use it too), `PlayerTitle` / `OpponentTitle` ("GM",
  "BOT"), `OpponentDetail` the rating ("1523?" provisional), `PlayerDetail` the profile's name (when not the same)
  and the rating; `playerName()` stays the profile's (records, statistics, PGN of kept games). The opponent's
  avatar is their flair (`AvatarProvider::setOpponentOnline`), else the standard `online-player.png` (a pawn
  before a globe, `scripts/make_icons.py avatar`; never in the picker's `avatarNames()`; `opponentFallbackUrl`
  under a flair that loads or fails); the player's own flair, `PlayerFlair`, shows small after the name.
  `PlayerRatingChange` (LI-20): `{ rating, diff }` once `OnlineClient::gameRatingChanged` came for the game on
  the board (`onOnlineRatingChanged`, which also writes both changes into its kept record), else `{}`.
- **Starting on Lichess:** `onLichessGameStarted` starts from the game's variant and start FEN or refuses it
  (`gameStartFailed`); `startOnlineGame(…, joinedMoves)` puts a joined game's moves on the board before the page
  opens.
  `acceptChallenge(id)` (BL-10): the game on the board stays until the new one starts (a local game is then kept),
  so a refused Accept loses nothing; not during a running real-time Lichess game (`CanAcceptChallenge`);
  `AcceptingChallengeId`: the challenge being accepted, one state for the bar and the Online page.
  `continueOnlineGame(id)` rejoins (`StartingOnlineGame`, `StartingGameId` until it starts, `gameStartFailed`).
  `cancelOnlineStart()` or another profile drops both. `continueOnlyGame()` (Home's Continue): the only
  unfinished game of any server (`OnlineHub::ongoingGames`), else false and the list opens; it decides on the last
  lists while they refresh, and waits only for a signed-in server's list that never came and didn't fail
  (`OnlineClient::ongoingGamesLoaded`). LI-21: `acceptChallenge(id, server)` and `continueOnlineGame(id, server)`
  make the row's server current first (`useOnlineServer`; "" the current; not saved), never while an online game
  is on the board (finished too) or a start is under way: their signals come from the current client.
  `Reconnecting`; `switchUser` (also ends a seek).
- **Resign before a move** (BL-47): `resignGame()` of an online game with fewer than two plies posts `abort`, not `resign` (rookrelay
  refuses a resign then; lichess.org turns it into an abort); a refused abort stops a Resign-and-leave like a refused resign.
- **A game action Lichess refuses** (LI-13): `gameActionFailed(message)` (the window's short message), also after
  the game was left; not for a game already over. `resignAndLeave()`'s resign refused: the game stays
  (`resignAndLeaveStopped`, `LeaveFlow` asks again on Home).
- **The opponent left:** `ClaimWin` (`claimwin.h/cpp`): Lichess's countdown and "only on the opponent's turn"
  (Lichess refuses it on the player's) behind `OpponentGone`, `ClaimWinSeconds`, `CanClaimVictory`;
  `claimVictory()` posts only then. Its own count stops at 1 until the server's stream says 0 (lichess.org refuses
  a claim a few seconds before that, BL-48), or 10 s with no word from the server. The opponent can no longer play (rookrelay's `opponentLeft`, LI-18 step 5):
  `opponentLeft(forfeitAt)` (an invalid time: taken back), the window's short message.
- **The online game's chat** (LI-08, `docs/LI-08-ChatPlan.md`): `Chat` (`ChatModel`, `chatmodel.h/cpp`: rows `{ who,
  title, text, kind }`, kind `opponent` / `mine` / `server`, at most 200, cleared with the game; a line with a side,
  `OnlineChatLine::color`, is told by it, ours when it is the player's side (`setPeople`'s `myColor`: every guest on
  Viger Chess is "Player"), one without by its name), `ChatAvailable` (an
  online game on the board, finished too until it is left, whose server has the `chat` trait and whose opponent isn't the
  AI), `ChatMuted` / `setChatMuted(bool)` ("Chat off": this game only; its lines are dropped, and on again the chat is read
  from the server), `ChatUnread` (lines not ours that came while `ChatOpen` was false), `ChatPhrases` (lichess.org's
  presets: *Hello, Good luck, Have fun!, You too!* while the game goes on, *Good game, Well played, Thank you, I've got to
  go, Bye!* once it is over; a group is gone once one of its phrases was sent; all nine, kept, in a `ChatPhrasesOnly`
  game), `ChatPhrasesOnly` (LI-30: a server with guests, Viger Chess, and either player without `profile`: only the
  phrases go, `sendChat` sends nothing else), `sendChat(text)`; signals
  `chatLineReceived(who, title, text, server)` (only while the window is closed: its sound and Recent messages),
  `chatFailed(message)`. The model drops the stream's echo of our own line whichever comes first, the echo or the POST's
  answer (`notePending`, `addMine`, `addReceived`). **After the end** the stream is closed, so a `QTimer` polls
  `fetchChat` every 5 s (20 s after 24 polls with nothing new; `setChatPollTiming` for the tests) until the game is left.
  **Kid mode** (LI-29): `ChatAvailable` also needs `OnlineClient::chatAllowed`, from `UserManager::accountMayChat(server)` (the
  account's `kid`: true, false, or not known until its first `/api/account`: no chat then; never in an export). It changes
  during a game too (`onChatAllowedChanged`): off clears the lines, on reads the chat so far.
- **The first move's time** (LI-26): `FirstMoveTimer` (`firstmovetimer.h/cpp`) counts down the server's
  `OnlineClient::firstMoveExpiration(msLeft, plies)` (a state's `expiration`, never a fixed 30 s): `FirstMoveSeconds`,
  -1 when none is awaited, and only while the board is at that ply (not for the opponent's move the gate still holds,
  nor for ours not yet echoed). An abort once it has run out (`expired()`) says who: "Game aborted: Friend didn't
  move in time"; one before it says "Game aborted". `movableSquares()` (LI-28): the side to move's squares whose
  piece has a move the player can play now (empty when the player can't move): the pieces that wiggle when the
  player's first move doesn't come.
- **Draw and takeback limits:** `CanOfferDraw`: from ply 2, then 20 plies after our last offer (unknown after a
  rejoin), and not before the server's own limit; `TakebackUsed`: the server would refuse another request before our
  next move (`requestTakeback` sends nothing then). The server's come with `OnlineClient::offerLimits` (LI-33: Viger
  Chess only) and are cleared by `beginGame`.
- **The online game's server** (LI-18 step 5): `GameServer` (the `OnlineServer` of the game on the board, or of
  the kept game replayed while its plugin is loaded; else null), from which QML takes its name and traits;
  `setOnlineHub` (step 5b): every client's signals are connected, heard only from the hub's current one
  (`_onlineClient`, which QML's calls through `ChessConnector` go to); a game that starts on another makes it
  current, unless a game is going on (then it is left on its server);
  `OnlineGameHost` (`OnlineGameInfo::hostOf(OnlineGameUrl)`, with the port): "Open on lichess.org".
  `OpponentProfileUrl` (LI-32): that game's opponent's page, "" for one without (`OnlinePlayer::hasProfile`) or a kept
  game of another address than its server has now.
- **Analysis:** `analyseGame(id)` / `cancelAnalysis()`, `Analysing`, `AnalysisDone` / `AnalysisTotal`,
  `AnalysisDepth` (Settings → Computer). The board's game: `CanAnalyse` (a kept game that is over, a finished
  Lichess game once kept (LI-14), or a replay: never one going on), `AnalysingThisGame`, `Analysis` (per side accuracy and `?!` `?` `??` counts),
  `ShownAnalysis` (the shown position's eval, the move's mark, the engine's best: `ShownAnalysis.playedFrom/To`,
  `bestFrom/To`).
- **PGN:** `pgn(gameId)` / `pgnFileName(gameId)` / `exportPgn(file, gameId)`: the game on the board (`""`) or a
  kept one, through `GamePgn`.
- **Debugging the robot:** `robotState()` (logged by a scene that times out, with what it waited for; BL-28).

## Models and helpers of the game
- `BoardPieces` (`ChessConnector.Pieces`): one row per piece that keeps its id while it moves (`BoardDiff`), so
  the board can slide it.
- `MoveListModel` (`ChessConnector.MoveHistory`): one row per move number; a move changes only its row. The
  analysis's `wMark` / `bMark`.
- `MoveGate`: `setRobotPace` / `setPaused` are robot vs robot's (BL-52). It holds the moves from outside (the robot's answer, the Lichess opponent's) and releases them one at a
  time when the board is idle; a Lichess resync of more than two: all at once; in a real-time Lichess game the
  opponent's moves wait only for the page, not the board (`setHoldOnline`, LI-06). `GamePage` reports the board
  settled and the slide time.
- `GameClock` (`ChessConnector.Clock`): the two clocks, as on lichess.org. A local game: `moveMade()`. Lichess's
  times come with `setSnapshot()` and never flag here; a correspondence game shows the time left for the move
  (LI-02). On a flag `ChessConnector` asks `Board::CanMate` whether it loses or draws.

## The robot
- `RobotSeat` (`robotseat.h/cpp`, BL-52): one robot at the board: its level or character, its engine and the game's
  `RobotEngines`, its `EngineWorker` and that one's thread. `sit` + `beginGame` (a new game) or `resumeGame` (a kept one),
  then `start`, `ask(moves, maxMoveMs)` → `moveFound` / `moveFailed` (only the last question's), `answerDone` once the
  move is on the board (`isThinking` until then), `dropAnswer` (a takeback), `stop` (never waits, BL-16; `waitForStopped`
  only at the app's exit). It never sees the `Game`. `ChessConnector` has two: `_robot` (the player's opponent; Black in
  a robot vs robot game) and `_whiteRobot`; `robotToMove()`: the one whose turn it is, else null.
- **Robot vs robot** (BL-52, plan `docs/BL-52-RobotVsRobotPlan.md`): `startRobotsGame(white, black, …)`,
  each `{ characterId }` or `{ level, engineId }`; `GameMode` `"robots"`, White at the bottom, `PlayerName` and the player's
  avatar are White's (`resetRobots` gives the avatar back). `Robots`: the two for the cards, White first, in a replay too. Watched only: no moves, takeback, resignation. `RobotsPaused` /
  `pauseRobots(on)`, `RobotsSpeed` (`SlowRobots` 7 s, `NormalRobots` 3 s, `FastRobots` 1 s from move to move:
  `MoveGate::setRobotPace`). Paused or reviewing (`updateRobotsHold`): the answer waits in the gate, nobody is asked, the
  clock stands. An engine that fails pauses the game (`gameActionFailed`); going on starts it again. Once it is over both
  engines stop. Rematch swaps the seats; Continue goes on paused.
- `ChessEnginePlayer` wraps `UciConnector` to produce computer moves (`PositionMode`, `MakeRequest`:
  always with every move since the last capture or pawn move, so the engine sees a repetition);
  `EngineLevel.h`: levels 1–2 pick among the best moves at full strength (`PickWeakMove`), 3–5 use `UCI_Elo`.
  Both it and `EngineWorker` take a `PlayStyle` (BL-54, `PlayStyle.h`, no Qt): the strength (`EngineElo`, `Picker`,
  `FullStrength`, `NetworkPolicy`), the time, `OpeningVariety` (the game's first plies picked among several good moves, with any
  strength) and `MoveTaste` (`MoveTaste.h`: a bonus for kinds of moves, the picker's only, never above the
  temperature or 100 cp; `AddTaste` asks `ChessCore` what each move is). A level's is `EngineLevel::Style()`, with
  no opening and no taste; its numbers are pinned by `OtherEngineLevelTests`, as the rating rests on them.
  An engine without a strength limit (BL-06, Lc0): `EngineLevel(level, false)`'s style, chosen in `StartEngine()` by
  `PlayStyle::For(UciConnector::HasStrengthLimit())`: the picker for 1–4, full strength for 2.5 s at 5; without MultiPV the
  picker's levels play the engine's best move for their time. The picker's search stops at its depth or its
  `ThinkTime()` (1.5–2 s; the robot's clock shortens it). The levels' names, Elo and rating stay Stockfish's
  (`EngineLevel(level)`).
  `EngineWorker` runs it on its own thread, on the default engine's path (`""`: the bundled one), and logs
  `[Robot]` with `ChessEnginePlayer::Describe()` (the engine, the level, `UCI_Elo` / picker / full strength) once.
  The game's engine (BL-06 step 3): `startComputerGame(…, engineId)` / `startComputerGameFrom(…, engineId)`, an
  id of `Engines` ("", or one that can't be used: the engine used now); Rematch keeps it (`_robotEngineId`);
  `PlayFromHere.engineId` is the kept game's. `RobotSeat::start` takes it from `Engines::gameEngine` and keeps the
  game's `RobotEngines` (`RobotEngineName`, `RobotEngineBundled`, `RobotEngineId`; a replay: the record's).
  `continueGame(id, withoutItsEngine)`: the record's engine found again by its name (`Engines::idOf`); gone, it
  emits `continueWithoutEngine(gameId, message)` and returns false (`continueOnlyGame` true: the window asks);
  `withoutItsEngine`: the bundled engine goes on, a stretch of its own from that ply.
- **Characters** (BL-54, plan `docs/BL-54-CharactersPlan.md`): `RobotCharacter` (`robotcharacter.h/cpp`): id, name,
  avatar, strength in words, bio, its engine's family, its `PlayStyle`, the level that replaces it. `CharacterList`
  (`characterlist.h/cpp`, QML singleton `Characters`) reads `:/engines/characters.json` (an entry that can't be used is
  left out and logged); `available`: those whose engine is there (`engineFor`: family "Stockfish" is always the
  bundled engine, another family the first usable engine whose `id name` begins with it). `startCharacterGame` /
  `startCharacterGameFrom(gameId, ply, …)` (false: it can't play now, or not that Chess960 start); `Character` (`{}` vs a level); `LastLevel`
  stays. Rematch, Continue and Play from here (`PlayFromHere.characterId`) keep it. The record: `character`
  (`GameCharacter`: id, name, `untilPly`) and no `level`; statistics under `character:<id>`; the PGN's tag
  "Ember (Stockfish 17.1)". One that can't play any more: `continueWithoutEngine` asks, then the bundled engine goes on
  at its replacing level (3 for a character this version doesn't have), and `untilPly` says from where.

  **Maia** (step 3): a character with a `network` (`maia-1100.pb.gz`) and the style `policy`
  (`PlayStyle::NetworkPolicy`): no search, the network's likeliest move; in the first 10 plies one drawn by the policy
  among those with 5 % or more, as Lc0 plays the same game every time. Offered only when an Lc0 of the list has that
  network (`networkFor`); standard chess only (`playsChess960`). `engineWithoutNetwork`: Lc0 is there, no Maia network is.
  Its engine or network removed during the game: `rematch()` goes on at its replacing level and says so.

## The engines (BL-06, plan `docs/BL-06-EnginesPlan.md`)
- `EngineCheck` (`enginecheck.h/cpp`): `run(path)`, the full check on a thread of its own (`start(path)` →
  `finished`; `stop()`): the engine starts in its folder, says `uciok` and `readyok`, plays 6 legal plies at 200 ms,
  gives 3 MultiPV lines when it has the option, and a move from a Chess960 start when it has `UCI_Chess960`; the
  step that failed and why. `handshake(…)`: the quick look at start, `uci` only, 5 s from the process's start.
  `EngineCheckResult`: what it can do (name, author, Chess960, MultiPV, strength limit and Elo range, times),
  `abilities()` for the dialog, the file's size and time (`sameFile`), kept in `engines.json`.
- `EngineList` (`enginelist.h/cpp`, QML singleton `Engines`, a list model): row 0 the bundled engine
  (`UciConnector::EngineCandidates()`, a handshake each; `CHESS_ENGINE_PATH` stands in for it, added engines
  still listed), then the engines added by their path (`add`, the full check first: never one that fails or is
  listed already; `remove`: from the list only, but a download is deleted, BL-53), `choose(id)` (only one whose check passed), `check(id)`.
  `<data>/engines.json` (version 1: `chosen`, each engine's path, name, author and last check); this computer's,
  not a profile's. At start (`start()`) the default is looked at: its file gone → "missing", changed since its
  check → checked again, else a handshake; meanwhile and when it fails the robot plays the bundled engine and
  `fallbackMessage` says why (the window's caution message, once), and the choice stays. `enginePathForGame()`,
  `bundled`, `playsChess960`, `hasStrengthLimit`; `AppInfo`'s engine state and name forward to it. A game's engine
  (step 3): `gameEngines` (those whose check passed, the one used now first: `engineInfo(id)` each, `{ engineId,
  name, bundled, isDefault, playsChess960, hasStrengthLimit }`), `usable(id)`, `gameEngine(id)` (`GameEngine`: id,
  path, name, author, bundled; not usable: the one used now), `idOf(name, author, bundled)` (a kept game's: the
  bundled one whatever its version, else the first usable one of that name).
  Find engines (step 4): `find(folder)` ("" the usual places; a folder or a file: URL), `stopFinding()`;
  `finding`, `foundEngines` (`{ path, name, author, abilities }`: the files found that answered the quick look and
  aren't listed), `findStatus` (what it does, then what it came to: "Found 1 engine; 1 is in the list already."),
  `findFinished`; the files found get their handshake one at a time; `add()` of a found one takes it off
  `foundEngines` and keeps it with origin `found`. Finding never adds or runs an engine for a game by itself.
  Networks (BL-54): `addNetwork(engineId, file)` (an engine whose check says `takesNetworks`; first a move is played with
  it, `EngineCheck::runNetwork`; one per file name, told by `addFinished`), `removeNetwork`, `checkNetwork`,
  `networkPath(engineId, name)` ("" unless both can be used now); the roles `takesNetworks` and `networks` (`{ name, path,
  state, error }`); kept in `engines.json` with the engine. At start only the file's size and time are looked at.
- `EngineSearch` (`enginesearch.h/cpp`): the files that may be engines, by name (`known-engines.txt`, resource
  `:/engines/known-engines.txt` from `engines.qrc`: `stockfish*`, `lc0*`, …; `!` patterns leave installers
  out), in `usualPlaces()` (`engines\` beside the app and `<data>\engines\`, one folder down; PATH's folders) or a
  picked folder, `FolderDepth` 2 down; each file once, links followed for files only; `search()` here, `start()`
  on a thread. It runs nothing. `setExtraNames`: the tests' only, so that `FakeUci.exe` is found.
- **Downloads** (BL-53, plan `docs/BL-53-DownloadEnginesPlan.md`):
  - `EngineDownloads` (`enginedownloads.h/cpp`, QML singleton, a list model: a row per engine offered, Stockfish and Lc0):
    joins the three below with `EngineList`. A row's `state`: "" (nothing to offer, or the version here isn't known), "asking",
    "unreachable", "none", "offer" (`update`: an older one is here), "running", "failed". `refresh()` (the dialog's opening; not
    when offline, the scenes), `download(id)`, `cancel()`, `progress`, `progressText`, `runningName`, `finished(ok, message)`.
    The Maia networks are one job for an engine in the list, without a row: `missingNetworks(engineId)`, `downloadNetworks(engineId)`,
    `networksRunning`, `networksEngine`, `networksError`; those that came stay when a later one fails.
  - Lc0 joins the list with origin `downloaded` (`EngineList::addDownloaded`), never made the default; its update replaces that
    entry's file and keeps its id, networks and the choice of it. One added by hand gets no Update. The networks too have an
    origin (`addDownloadedNetwork`). Removing a download, engine or network, deletes its files (the role `download`: "41 MB") once
    nothing in the list needs them; what still runs, or a game or an analysis of this run was given (`keepForThisRun`), goes at a later start (`engines.json`'s `own.replaced`).
  - The downloaded Stockfish is the bundled engine (row 0, rated): `EngineList::setOwnEngine(path, check)`, kept in
    `engines.json`'s `own` → `UciConnector::SetOwnEngine`, the first candidate; one that doesn't answer leaves the place to the next
    for that run. The folder it replaces is deleted (`EngineInstaller::removeDownload`: whole or not at all) at once, or at a
    later start while its engine still runs.
  - `EngineCatalog` (`enginecatalog.h/cpp`): what can be downloaded, from `:/engines/downloads.json`: `engines()` (Stockfish,
    Lc0 for the CPU: GitHub's newest stable release, asked only by `refresh()`; `state(id)`, `error(id)`) and `networks()`
    (the three Maia files, their address and SHA-256 fixed). An `EngineDownload` `isReady()` once its file, size and
    SHA-256 are known; `withRelease` takes only a tag and an asset that fit, under the repository's own releases.
  - `FileDownload` (`filedownload.h/cpp`): one file to the disk, its size and SHA-256 checked, HTTPS only; no byte for
    30 s is a failure; a failed or cancelled one leaves no file.
  - `EngineInstaller` (`engineinstaller.h/cpp`): `install(download, enginePath)` (`enginePath`: what a network is checked
    with) → `step`, `progress`, `installed(download, path, check)`, `finished(id, ok, error)`; `cancel()`. Download,
    unpack (System32's `tar.exe`), `EngineCheck`, then the move to `<data>/engines/<id>-<version>/` ("-2" beside one that
    is there) or `<data>/engines/networks/`. The work is in `<data>/engines/.partial/<job>/`, one Chess++ at a time
    (`lock`); `cleanUp()`, for the app's start, deletes what a crash left.
- The robot's path in the app log: `ENGINE_TRACE` (`engineworker.h`, category `chess.engine`: asked, answered,
  held by the gate, played, the board settled), on in Debug builds and in `--screenshot` mode, else
  `QT_LOGGING_RULES="chess.engine.debug=true"`.

## Kept games, the rating, the analysis
- **A robot vs robot game** (BL-52): `kind: "robots"`, `white` and `black` a `RobotSide` each (level, character, engines;
  `name()`: "Ember", "Stockfish 17.1 level 3"; QML `whiteName`, `blackName`); `playerPlaysWhite` true, `playerAvatar` is
  White's. `robotSides()`: the robots of any record. The last `RobotsKeepCount` (20) finished ones are kept, apart from `keepCount`.
- `BroadcastServer` (QML singleton `Broadcast`; BL-22, plan `docs/BL-22-BroadcastPlan.md`): the game on the board for a browser, a
  read-only HTTP server on `QTcpServer`, off by default. It knows no game: `ChessConnector::broadcastState()` is its source, and
  `AppServices::wireBroadcast` calls `update()` on every signal that changes what is shown, `updateAtOnce()` on a result (Resign and leave takes the game
  off the board before `update()` would tell it). **An online game under way is only
  `hidden`** (fair play); the network's addresses begin with a random code, which is never logged; `Host` must be an address.
- `RecentGames` (QML singleton; LI-15, plan `docs/LI-15-RecentGamesPlan.md`): the finished games of `Online.current`'s
  account, from `OnlineClient::recentGames` (`games`: `GameRecord::toVariant`'s fields, `variantName`, `canOpen`).
  `RecentOnlineGame` reads one, its SAN moves only in `record()`; `OnlineGameResult`: a server's status and winner
  as a result and its text, the live game's too. `ChessConnector::openRecentGame(id)` replays one without keeping it
  (`_unkeptGame`, no `_recordId`); `analyseGame("")` keeps it first (`keepOpenedGame`).
- `GameRecord` and `GameLibrary` (QML singleton `GameLibrary`; BL-19, BL-20): every local game (vs the robot, two
  players) kept from its first move, finished or left, newest first. It follows the active profile. `games`,
  `unfinishedGames`, `count`, `unfinishedCount`, `finishedCount`, `remove(id)`. Its disk work is on the GUI thread; from 8 ms on
  it logs a `[Timing]` line (BL-30).
  - **An online game** (LI-14, plan `docs/LI-14-LichessAnalysisPlan.md`; replayed by `ChessConnector::openGame`
    with the server's players on the cards, `lichessPlayersShown()`, and `OnlineGameUrl` for More's items): only a
    finished one, `kind: "online"`, id `GameRecord::onlineRecordId(<server>, <its id>)` (`lichess-<id>`: never
    kept twice), and `OnlineGameInfo` (the JSON's `online` object: the server's id and name and the game's page,
    stored so it needs no plugin (LI-18 step 4), its id there, rated there, speed, days per move, both players as
    `gameFull` gave them, `OnlinePlayer::toJson`). A rated game's rating changes come after its end
    (LI-20, `setRatingDiffs`: the record written again) and its PGN tags them (`WhiteRatingDiff`,
    `BlackRatingDiff`). Never rated, continued (`continueGame`) or Played from
    here (`startFrom`); one cap with the local games; statistics rebuilt count it under its server's id; its PGN
    has Site (its page), the server's names, the Event as lichess.org's, both Elo and the clock. QML: `server`,
    `serverName`, `gameUrl`, `gameHost`, `onlineRated`, `onlineSpeed`, `onlineDays`. `ChessConnector::keepOnlineGame` writes it when the
    result comes on the board (`setResult` → `updateRecord`): not an aborted game, nor one without a move or left
    before its end; its facts from the game's `gameFull` (`OnlineClient::currentGameFull`, kept at the start). A
    move the gate held past the end completes it (`playOnlineMoves` → `updateRecord`). The statistics count a
    Lichess game by the same rule, so rebuilding them from kept games gives the same. Listed by when it ended
    (`finishedAt`: a correspondence game can have begun weeks before); `startedAt` stays Lichess's (the PGN's Date).
  - **Files:** one signed file per game, `users/<id>/games/<gameId>.json` (`{"record", "sig"}`); `put` / `remove`
    write only that file once the current event is done (`flush()` writes now; the destructor and a profile
    change do).
  - **Signature:** `GameSignature` (`gamesignature.h/cpp`): HMAC-SHA256 with one app-wide key and a key number.
    A game file that fails its check (edited, damaged, another game's id) is moved to `games/rejected/`
    (`setAsideCount`, `gamesSetAside`: "N kept games couldn't be verified and were set aside.").
  - **Keeping:** the last `keepCount` finished games (Settings → Data "Games kept", `AppSettings.gamesKept`,
    default 100; a smaller number asks first: `SettingsPage.setGamesKept`); it is every profile's:
    `finishedBeyond(keep)` counts them all for the confirm, `setKeepCount` trims every profile's.
  - **Playing kept moves:** `GameRecord::play` / `playOn` (false at a move that can't be played, a move from an
    empty square too).
  - **Chess960:** the record has `startFen` (`variant: "chess960"` in the JSON; `chess960()`, `startPosition()`,
    `replay(plies)` plays its moves from it; QML: `chess960`, `startPosition` number); its PGN has `Variant`,
    `SetUp`, `FEN`.
  - **Migrations, once:** a profile's old `chess.autosave` / `chess.save` (one that can't be read is kept as
    `.damaged`; a Lichess autosave isn't migrated); BL-19's `games.json` (trusted and signed, kept as
    `games.json.migrated`), never beside files of BL-20 (`hasSignedFiles`: a `rating.json`, a game file,
    `games.json.migrated`, `games/rejected/`; it is set aside then). A `games.json` that is there but can't be
    opened is never written over (migrated at a later write, its games merged; the rating waits for it).
- **The rating vs the robot:** `LocalRating` (Elo from 1200, provisional under 10 games), stored as it goes in
  `users/<id>/rating.json` (signed). `put` rates a finished robot game without takeback or fork once (`rated`,
  `ratingBefore`, `ratingChange` on the record) and gives the change back when a takeback resumes it. `rating`,
  `ratedGames`, `ratingProvisional` (Home's header, the Profile page, the cards, the PGN's player Elo).
  - A `rating.json` that fails its check, or is missing while rated games are kept, is set aside in
    `games/rejected/` and restored from the newest rated game (`ratingBefore + ratingChange` and its
    `ratedGames`, else 1200): `ratingRestored`, `ratingRestoredOnLoad`, "Your rating couldn't be verified and was
    restored…".
  - One behind the rated games that continue it exactly (`continued`: `ratingBefore` the rating so far, one more
    rated game each) catches up silently.
- **The analysis:** `GameAnalysis` (`gameanalysis.h/cpp`): per position the eval from White's view and the best
  move, stored on the record (`GameRecord::analysis`); win chances, judgements at 5 / 10 / 15 points and accuracy
  as lichess.org, worked out when read. `GameAnalyzer` (`gameanalyzer.h/cpp`) runs it on a thread with a
  full-strength engine of its own (`AnalysisWorker`), each position to the depth or `searchCap(depth)` (BL-06:
  Fast 1 s, Normal 3 s, Deep 8 s); kept only if the record's moves are still those analysed
  (`GameLibrary::setAnalysis`; `put` drops a stale one).
- **The robot's engine** (BL-06): `GameRecord::engines` (`RobotEngines`: a `RobotEngine` each, `id name`, `id
  author`, `bundled`, never the path, from `fromPly`; JSON `engines`), written when the game starts; more than one
  only after a Continue without the game's engine (step 3: "Lc0 v0.32.1, then Stockfish 17.1"; rated only when
  every stretch was the bundled engine's). A record of step 2 has `engine` (one), one from before none (the bundled
  "Stockfish"). QML: `engineName` (a robot game's, else ""), `engineBundled`; the cards name a non-bundled engine.
- `GamePgn` (`gamepgn.h/cpp`): a game as PGN, the seven standard tags plus the robot's Elo (only the bundled
  engine's) and `TimeControl`; the robot's player tag is its engines' names.

## Profiles and app services
- `UserManager`: `users.json` (`backups/users-1..3.json`), version 3 (`kUsersVersion`); statistics per opponent
  (an online server's games under its id, `"lichess"`; QML's row kind `"online"`), each profile's signed (`statsSig`). An older file is trusted once and written as version 3 at once, never when a
  profile already has signed files. Statistics that fail their check are restored from the newest backup whose
  statistics verify, else rebuilt from the kept games of every profile (`takeRestoredStatistics`,
  `statisticsRestored`). Its tests: `ChessQtTests/UserManagerTest.cpp`.
  - **Export / import** (`.chessprofile`, export format 2): the profile's signed game files (`games/<id>.json`)
    and `rating.json`. An import is checked before it is written (`GameLibrary::checkImport`): a failing game
    file goes to `games/rejected/`, a failing `rating.json` too (restored from the newest verified rated game);
    an old export's `games.json` comes in as signed files without their rating fields (unrated); statistics that
    don't verify are rebuilt from the imported games; `lastImport()` says what was found.
  - **The import's swap** (BL-29): written into `users/<id>.importing` (`AppConfig::writeFileUnflushed`) and
    swapped in by rename, the old folder kept as `<id>.replaced` until `users.json` is saved; `load()` recovers an
    interrupted swap (`recoverInterruptedImports`). An export fails on a game file it can't read
    (`AppConfig::failWritesForTest` for the tests). `[Timing] profile import/export` lines in the log.
  - **Online accounts** (LI-18 step 4): at most one per server, `users.json`'s `"accounts": [{ server, address,
    token, username, kind, expired, ratings, kid }]`. QML: `accounts`, `currentAccount` (the server the app
    plays on, `setCurrentServer`; every field there without one), `linkingServer`; `linkAccount(server,
    "browser" | "token" | "guest", token, address)`, `createUserWithAccount(server, method, address)`,
    `cancelLink()`, `unlinkAccount(server)`, `linkFailed(server, error)`, `accountsChanged`; a 401
    (`setAccountExpired`) also `accountExpired(server)`, once per token: the window's message (LI-24). Each sign-in through
    its server's `OnlineAuth`: the server at `address` for one whose traits have `serverAddress` (LI-18 step 5b:
    rookrelay; not an address: `linkFailed` before anything is asked), else where its client plays
    (`setServerSource`, from `AppServices`: the hub's; `setOnlineServers` for the tests); the token is bound to
    that server's `apiUrl` and kept here: `accountToken(server, address)`, C++ only, "" for another address;
    `accountAddress(server)`. A first run's guest (`createUserWithAccount(…, "guest")`) is always a new profile:
    every guest may have the same name. A token this
    Windows account can't decrypt (a data folder copied from another PC) marks the link expired: "reconnect".
    Written and `accountsChanged` once the call that asked is done. An account whose plugin isn't there stays.
    Another account linked on the current server, or its account unlinked, drops the waiting challenge
    (`pendingChallengeId`). An import never takes a token, even one written into the file.
- `AvatarProvider`: the avatars (`avatarNames()`), the opponent's flair.
- `AppInfo`: version, data and log folders, the engine's name and state, from `EngineList` (BL-06). The engine is
  looked for at start (`AppServices::start()` → `EngineList::start()`) and again while it is missing (`probeEngine()`:
  Settings, each game page's moves panel: a first start slower than the look's 5 s isn't final; the 5 s count from
  the process's start, BL-49); `engineFound` only once one answered (the Analyse buttons need it).
  `copyToClipboard(text, message)`: `copied(message)` becomes the window's short message.
- `AppConfig`: the data paths; `writeFileAtomically` (QSaveFile) for every file the app writes, a `[Timing] slow write`
  line from 100 ms on (most callers are on the GUI thread);
  `useOwnQmlCache()` (BL-39): the executable's compiled QML in a cache folder of its own,
  `<CacheLocation>/qml/<exe>-<hash of its path>` (`QML_DISK_CACHE_PATH`), called by `main.cpp` and `TestSetup`
  before the QML engine.
- `AppServices` (`appservices.h/cpp`): the QML services, how they work together (the online tokens, accounts,
  ongoing games) and their registration; `main.cpp` and the UI tests' `TestSetup` both use it. LI-18: it makes
  the `OnlineHub` and loads the server plugins from `pluginDir` (`defaultPluginDir()`: "online" beside the
  exe; the tests' `tst_noOnline`: none); `ChessConnector::setOnlineHub`, `UserManager::setCurrentServer` (the
  hub's current); `updateTokens()`: a client whose server takes an address plays at the account's
  (`OnlineHub::setAddress`, else the plugin's default), then each client gets the active profile's account on its
  server (`accountToken(id, apiUrl)`), and its `accountFetched` / `authExpired` go to that account; without a
  plugin there is no client and the app plays locally. The screenshot scenes need the Lichess plugin (exit code
  5 without it).

## Infrastructure
- `AppLog` (`applog.h/cpp`): `<data>/logs/ChessPlusPlus_AppDebug.log` (a screenshot scene's beside its picture,
  truncated); every thread writes it under one mutex. It rolls over at 5 MB (at start and while running) to
  `.1.log` … `.9.log`, the oldest dropped; when it can't be moved (another instance has it open) it is appended
  to and tried again later. Lichess's empty keep-alive lines aren't logged.
- `GuiWatchdog` (`guiwatchdog.h/cpp`), screenshot mode only: the GUI thread not answering for 3 s is logged with its
  stack (`[Watchdog]` lines), again each time the stall has doubled, and when it is over. Info lines: a warning
  would fail `installer\Test-Installer.ps1`. While the GUI thread is suspended the watcher takes no lock and allocates nothing.
- `FrameTrace` (`frametrace.h/cpp`): frame timing, off unless `QT_LOGGING_RULES="chess.frames.debug=true"`.
  `GameStartTiming`, always on (`chess.timing`): a `[Timing]` line from the action that starts a game to its
  first frame, with its steps (`ChessConnector` marks them, `GamePage` calls `gameShown`), and the engine stop's
  wait.
- `LayoutGate` (`layoutgate.h/cpp`, QML type): `open` from the first frame's polish pass, once a page's layout has
  settled; costly items behind it (`Loader { active: gate.open }`) are made once at their real size and are still
  in that frame.
- `SceneInput` (`sceneinput.h/cpp`, QML singleton, screenshot mode only): mouse clicks and drags sent to the
  window, for scenes that play as a user does (`play`).

## Invariants
- A local game ends by itself in every draw of `Game::FindDraw()` (`moveOnBoard`, CE-02), nobody claims it; an
  online game's draws are its server's. A takeback resumes a drawn game, as after a mate.
- A game file or `rating.json` that fails its check is never loaded: it goes to `games/rejected/`.
- On import, only `games/<id>.json` names are written under `games/`.
- Exports never carry an online token; it never reaches QML, and goes only to its server's client, at the address
  it was linked at (`accountToken`).
- Only `GameRecord::rateable()` games are rated: a finished robot game (a result, two plies or more, a valid
  level) without takeback or fork, never Chess960, only against the bundled engine (BL-06),
  never a game begun against a character (BL-54), also once a level went on without it.
- The robot and the analysis use an added engine only once its check passed; one that is missing or failed is
  never run for a game: the bundled engine plays, the window says so, and the choice stays (BL-06).
- A robot game keeps its engine (BL-06 step 3): chosen at the setup only, kept by Rematch, never changed during
  the game; a Continue without it asks first, and the record keeps each engine's stretch.
- An engine's or a network's file is never copied, moved or deleted by the app (BL-06: Remove takes it off the list only), but
  what the app itself downloaded into `<data>/engines/`, once an update replaced it or the player removed it (BL-53).
- A download starts only on the player's click; nothing of it is unpacked or run before its SHA-256 matched, and it gets its
  place only after its check passed (BL-53).
- Only a Maia character's game uses an added network: the levels and the analysis on Lc0 keep its own (BL-54). Removing games never changes the rating.
- A rated game copied from another profile doesn't move the rating.
- Unfinished kept games are never removed on their own.
- A robot vs robot game (BL-52) is never rated or in anybody's statistics, and never pushes a player's game out of the kept ones.
- In a robot vs robot game a clock runs only while its robot thinks: not in the pause between moves, a pause or a review.
- Only finished online games have a record (`kind: "online"`, id `<server>-<id>`; LI-14, the owner's decision):
  never rated, continued or Played from here; it carries its server's name and its page, so it needs no plugin.
- No analysis of the game going on (no hints): `CanAnalyse` is false while it is played; `GameAnalyzer`
  itself analyses any kept record it is given.
- A premove that isn't legal when its turn comes is dropped silently.
- Each executable (the app's Debug and Release builds, the installed app, `ChessGuiTests`) compiles its QML into a
  cache folder of its own (`AppConfig::useOwnQmlCache()`): one with other QML never rewrites a `.qmlc` another has
  mapped (BL-39).
