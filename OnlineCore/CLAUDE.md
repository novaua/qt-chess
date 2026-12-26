# OnlineCore/

Online play through the Board API (Lichess's, which other servers answer too; LI-18, plan
`docs/LI-18-OnlineServersPlan.md`): a DLL (`ONLINECORE_EXPORT`), Qt Core + Network, that knows no server. What a
server does its own way is its `OnlineServer`'s, in that server's plugin: Lichess's is `LiChessConnector/`,
rookrelay's `RookrelayConnector/`.
QML has `Online` (the `OnlineHub`) and its `current` client (`Online.current`, null without a plugin); it calls
that directly for non-game work (account, challenges, seeks), the game itself goes through `ChessConnector` (rule 1 and 2 of the
root's Key Conventions). Its tests: `ChessQtTests/` (`Lichess*Test.cpp`, with a `LichessClient`, against
`FakeLichess`).

## Files
- `OnlineClient` — an account on one server: everything below; most of its contract is in the header's comments.
  Made with its server (`std::shared_ptr<OnlineServer>`; QML: `client.server`, `serverChanged`; `setServer`: the
  same server at another address, which drops what the client had there, LI-18 step 5b): its addresses (`setBaseUrl` / `setAssetBaseUrl` only
  for the tests' fakes), `canPlay` / `playsVariant` (a challenge's or ongoing game's `canPlayHere`), the links
  (`gameIdFromUrl`, `colorFromUrl`), and its name in the messages ("Lichess didn't answer", "Lichess sign-in
  expired": `noAnswerMessage()`, `signInExpiredMessage()`). Its comments name Lichess where the Board API's
  behaviour is Lichess's.
- `OnlineStream` — one ndjson GET that stays open (the game stream, the event stream) with a silence watchdog;
  its owner gives it the server's "didn't answer" (`setNoAnswerMessage`).
- `OnlineServer` — the interface of what differs: `id`, `name`, `apiUrl` / `assetUrl` / `webUrl` (`webHost`),
  `gameUrl` (QML too), `gameIdFromUrl`, `colorFromUrl`, `canPlay(speed, source, variant)`,
  `seekRateLimitMessage`, `createAuth`; for the Profile page's account `profileUrl(username)` ("" none) and
  `tokenHint` (LI-18 step 4); `traits()` (step 5, `CoreVersion` 3), and `playsVariant` from them; `apiUrl` for QML
  and `normalAddress(text)` (what the player typed → `http(s)://host[:port]`, else ""; step 5b, `CoreVersion` 4); `chatSystemUser()` (LI-08, `CoreVersion` 5: the name its own chat lines come
  under, "" none); `isUsername(text)` (LI-34, `CoreVersion` 6: could be a player's name there; by default Lichess's
  2 to 30 letters, digits, - or _; `OnlineClient::isUsername` also refuses `open` and `ai`, other calls' words).
- `OnlineTraits` — what a server allows, a `Q_GADGET` (QML: `client.server.traits.x`): `browserSignIn`,
  `tokenSignIn` / `tokenPageUrl`, `guestSignIn`, `serverAddress`, `fastSpeeds` (Bullet and Blitz anywhere),
  `clocks` (the only ones it takes; empty: any), `variants` / `chess960`, `correspondence`, `guestsRated`,
  `gamePage` / `analysisPage`, `rematchOffers`, `chat` (LI-08), `recentGames` (LI-15), `retryAfter` (LI-38), `bots` (LI-39), `seekWishes` (LI-40), `tv` and `siteTheme` (LI-41). A new one allows standard chess only and no chat; each server
  sets the rest.
  QML and `ChessConnector` decide by these, never by the server's id.
- `OnlineAuth` — the interface of a sign-in (`startLogin`, `useToken`, `startGuest` (step 5b), `cancel`;
  `loginSucceeded(token, username, kind)` / `loginFailed`), made by the server. The token goes to `UserManager` (ChessGui), which stores it as the
  profile's account on that server, bound to the server's `apiUrl`; `AppServices` gives each client only its
  own server's token.
- `OnlineHub` — the servers the app has (QML singleton `Online`): `loadPlugins(dir)` (the folder "online" beside
  the app, `AppServices::defaultPluginDir`) reads each DLL's metadata first and skips one of another
  `coreVersion` (`CoreVersion`), without an id, of an id already there, of an id that isn't lowercase letters and
  digits or is a local statistics kind (`computer`, `user`, `guest`, `online`, `earlier`), or whose server's
  `id()` isn't its JSON's (logged); `addPlugin` for the tests.
  One `OnlineClient` per plugin; `current` (the one `setCurrent(id)` chose: the Online page's server switch,
  else the first by the plugin's `order`), `available`, `client(id)`, `providers` (`{ id, name }`). Step 5b:
  `createServer(id, address)` (a sign-in at an address), `setAddress(id, address)` (a server whose traits have
  `serverAddress` plays at the account's: `OnlineClient::setServer`); one seek across the servers (a seek or a
  game starting on one client, or another current, ends the others' seeks). LI-21: every client's
  `incomingChallenges` and `ongoingGames` together (by the servers' order, each row with its `server` and
  `serverName`; a client without a token has none), `ongoingGamesLoading`, `ongoingGamesErrors`,
  `refreshOngoingGames()`, `challengeReceived(serverId, id)`: Home, the challenge bar and the Continue list.
- `OnlineProviderPlugin` — a server's plugin: `createServer(address)`; `Q_PLUGIN_METADATA(IID
  OnlineProviderPlugin_iid FILE "<server>.json")` with `{ id, name, order, coreVersion }`.
- `OnlinePlayer`, `RematchInfo` (in `OnlineClient.h`): a game's player as `gameFull` gives them (`hasProfile`: Viger
  Chess's `profile`, an account's; a guest there has none, Lichess never sends it); the last game's
  settings for a rematch.

## OnlineClient by area
- **Variants (LI-01A stage 2):** the server's `playsVariant` (Lichess: standard, chess960); a challenge's or
  ongoing game's `canPlayHere` is the server's `canPlay` (Lichess: false for another variant, and for what the
  Board API can't play: Bullet, UltraBullet, and Blitz except from a friend, the API or the AI); `variantName` (Lichess's
  names, QML too); `gameStarted` ends with the game's `variant` and start FEN (`""` for `startpos`):
  `ChessConnector::onLichessGameStarted` starts from it or refuses the game with `gameStartFailed`;
  `challengePlayer(…, variant)`; a Chess960 rematch sends the game's `fen` (the same position); the `chess960`
  rating pool.
- **Rated challenges (LI-27):** `createOpenChallenge` and `challengePlayer` take `rated`; `rated=true` goes out
  only with a clock or days and without a `fen` (an Unlimited game, and a Chess960 rematch, are casual). A
  rematch is rated as its game was (`RematchInfo::rated`). Whether a guest may is the server's (`guestsRated`;
  QML hides the choice).
- **A challenge or rematch to a named player (LI-37):** always waited for (`directChallengeSent`, then `gameStarted`,
  `challengeDeclined` or `challengeCanceled`). With a clock it lives only while its `keepAliveStream` request is open,
  which also ends it (`done`); without one (Unlimited, days per move) it stays on the server
  (`directChallengeStays()`), the event stream tells its end, and `leaveDirectChallenge()` stops waiting without
  withdrawing it (`directChallengeLeft`: its game is then only listed in `ongoingGames`). LI-36: the app closing
  cancels one with a clock (`withdrawChallengeOnQuit`, from `AppServices` on `aboutToQuit`, up to 2 s): Lichess keeps it
  for about 20 s after a dropped connection.
- **Players (LI-07, LI-11):** `gamePlayer(white)`: the game's `OnlinePlayer` from `gameFull` (id, name, title,
  rating, provisional; the AI is "Stockfish level N"; gameFull has no flair), set before `gameStarted`;
  `toJson()` writes it back in that shape, with the flair (a kept Lichess game's players, LI-14);
  `currentGameFull()`: the started game's `gameFull` as it came (rated, speed, clock, `createdAt`). Then one
  `POST /api/users` for both players' flairs (`fetchPlayerFlairs`, never on a resync); `gamePlayersChanged` when
  they come. `flairUrl()`: `<asset base>/assets/flair/img/<flair>.webp` (the server's `assetUrl()`: lichess1.org);
  `setAssetBaseUrl` for the fakes.
- **Rating change (LI-20):** the game stream doesn't carry it. A rated game that ends (not aborted, nor
  `noStart`) asks `GET /game/export/<id>` (JSON) after 1 s, again after 2 and 4 s while its players' `ratingDiff`
  isn't there yet; `handleGameExport` (tests and the `lichess-result` scene feed it) emits
  `gameRatingChanged(gameId, whiteDiff, blackDiff)`. Not stopped by `stopStream()`: a kept game wants it after
  the player has left. `OnlinePlayer::ratingDiff()` / `hasRatingDiff()` (`toJson` writes it as the export names it).
- **Chat (LI-08, plan `docs/LI-08-ChatPlan.md`; only where the server's traits have `chat`):** the game stream's
  `chatLine` of room `player` → `chatReceived(gameId, OnlineChatLine)` (spectator lines and lines without text are left
  out; `OnlineChatLine::color()`: the side that wrote it, from Viger Chess's `color`, "" from Lichess); `sendChat(gameId, text)` (`POST /api/board/game/<id>/chat`, form `room=player&text=…`, `chatText()`: control characters and "other symbols" such as emoji dropped as Lichess does, zero-width and
  direction marks too, composed (NFC), each run of white space one space and trimmed as Viger Chess does (on every
  server), cut to `ChatMaxLength` 140, nothing for empty text; a refused form's reason is read out of its `error` object) → `chatSent(gameId, text)` or `chatFailed(gameId, text, "Chat failed:
  <reason>")` (a 429: "you are sending too fast"); `fetchChat(gameId)` (`GET …/chat`, `[{ text, user, color }]`) →
  `chatLoaded(gameId, lines)`, silent when it fails; asked after a started game's `gameFull` (a rejoin) and a stream
  resync, never for a game with the AI. **Both take the game's id and are not stopped by `stopStream()`**: the stream
  closes when the game ends (`_currentGameId` is clear then) and the chat goes on.
- **Kid mode (LI-29, plan `docs/LI-29-KidModePlan.md`):** `accountFetched(…, kid)`: `/api/account`'s `kid` (left out: false),
  for any server. `setChatAllowed` (`AppServices`, from the profile's account; false at first): without it no chat is sent,
  asked for or given on, as Lichess's API gives and takes a kid-mode account's chat like any other's. `AppServices` asks for the
  account again as each game starts.
- **The first move (LI-26):** while a side's first move is awaited a state has `expiration` (`millisToMove`, of
  which `idleMillis` are gone; Lichess 30 s, rookrelay may give more): `firstMoveExpiration(msLeft, plies)`, -1 once a
  state has none; not sent with the end (an abort's reason needs the last one).
- **Draw and takeback limits (LI-33; Viger Chess's, Lichess tells neither):** each state of a game going on, gameFull's
  too, gives `offerLimits(drawFromPly, takebackUsed)` for our side: `wdrawFrom` / `bdrawFrom` (the half-moves played
  before it may offer a draw; -1 none) and `wtakebackUsed` / `btakebackUsed` (this move's one request is made).
- **A server's own lines (LI-18 step 5, the connection doc's C4; Lichess sends neither):** `clockPaused` in a
  state stops the clock until a state without it (`updateClock`); `{"type":"opponentLeft","forfeitAt":…}` →
  `opponentLeft(forfeitAtMs)`, 0 for `null` (taken back).
- **The game stream (LI-06, BL-10 step 1):** lost mid-game (closed, or 20 s without even a keep-alive line), it
  reconnects on its own (`OnlineStream`: the 1 → 15 s backoff, a 4xx stops it); its `gameFull` is then a resync,
  as is a move POST without an answer: `gameConnectionChanged`, `ChessConnector.Reconnecting`.
  `setBaseUrl` / `setStreamTiming` for the fake-server tests.
- **A move while the server restarts (LI-38; only where the traits have `retryAfter`):** a move's 503 with `Retry-After`
  (up to 30 s) leaves it on the board and sends it once more after that time, unless it was played, taken back or its game
  left meanwhile (`dropMoveRetry`); until then it counts as in flight, so a resync waits for it. A second refusal only
  resyncs: the first try may have been played. A 503 without the header is a refusal, said with the server's text.
  A game that ends without the move takes it back before `gameEnded`; a mate (`postMove`'s `endsGame`) is sent again even
  when the player has left the game.
- **The request id (LI-38):** a refused call's `X-Request-Id`, where the server sends one, is logged (`logRequestId`, for
  every call of a client and of `RookrelayAuth`): the server's log has the same id.
- **Game actions (LI-13):** `resign`, `abortGame`, `offerDraw`, `requestTakeback` (also the answers to an offer):
  one that Lichess refuses or doesn't answer gives `gameActionFailed(gameId, action, "Resign failed: <reason>")`;
  one it takes says nothing (the game stream shows it). `ChessConnector` says it, also after the game was left.
- **Joining (BL-17, BL-18):** `gameStarted` carries the game's moves so far, which
  `ChessConnector::startOnlineGame(…, joinedMoves)` puts on the board before the game page opens. `rejoinGame`
  has its own `rejoiningGameId` / `rejoinFailed`, not `networkError`.
- **Ongoing games (LI-04, BL-24):** `ongoingGames`, the unfinished Lichess games (`refreshOngoingGames`,
  `GET /api/account/playing`); `ongoingGamesLoaded`: while a refresh is in flight the last list stays.
- **Finished games (LI-15, `docs/LI-15-RecentGamesPlan.md`; only where the traits have `recentGames`):** `loadRecentGames()`,
  `loadMoreRecentGames()` (`GET /api/games/user/<name>`, ndjson, ten a page, `until` for More) → `recentGames()`, the
  games as the server gives them, for ChessGui's `RecentGames`; `recentGamesLoaded` goes false on a `gameFinish`.
- **Bots (LI-39; only where the traits have `bots`):** `loadBots()` (`GET /x/bots`, public, no polling) → `bots`
  (`{ name, level, playing, rated }`, free ones first), `botsLoading`, `botsError` (the last list stays); `askBotRated(name)`
  (`GET /api/user/<name>`, `botRated`) sets the row's `rated`, false until then. A bot is challenged by its name
  (`challengePlayer`), with a clock only.
- **Who is online, and TV (LI-41; only where the traits have `tv`):** `loadOnlineNow()` (`GET /x/online`, public, no polling) →
  `onlineNow` (`{ people, bots, games }`; empty after a load that failed); `askTvGame()` (`GET /x/tv`) → `tvGameFound(url)`, the page of the
  game its site shows first at that moment (`<gameUrl>?tv`), or `tvFailed`.
- **The site's look (LI-41; only where the traits have `siteTheme`):** `loadSiteTheme()` (`GET /x/theme`, with a token: `AppServices`
  asks on connecting, `Theme` each hour) → `siteTheme`, "" until an answer or without a token; a load that fails leaves the last one. `OnlineHub::siteTheme` / `siteThemeServer`: the first client's
  that has one, `refreshSiteTheme()`; ChessGui's `Theme` follows it in Automatic.
- **The account's event stream (BL-10):** open while there is a token (`startEventStream`, from `AppServices`);
  Lichess allows one per token, so the challenge wait and the rematch watch share it. It gives
  `incomingChallenges` / `challengeReceived` / `declineChallenge` (Lichess's reasons) / `challengeAcceptFailed`,
  `rematchOfferId` (the one the rematch bar shows), and refreshes `ongoingGames` on games started or ended
  elsewhere.
- **Quick pairing (LI-09):** `startSeek(limitSec, incrementSec, days, rated, variant)` (`POST /api/board/seek`;
  real time: the request held open while it waits, `cancelSeek()` aborts it; `days`: a correspondence seek left
  on Lichess, `seekSent`); `seek` (`{ limitSec, incrementSec, speed, rated, variant, since }`), `seeking`,
  `seekWaitedSec` (counted once here for every view), `seekFailed`, `speedOf`. Its game is the first `gameStart`
  that `seekMatches` (source lobby or pool, its speed, variant and rating, no move of ours, not a known game; a
  rated seek takes a casual game too: Viger Chess makes one casual after 10 rated games between the same two players
  in 24 hours, gameFull's `casualReason`, `RematchInfo::casualReason`, LI-35),
  else Your games polled quietly once Lichess ends the request. A seek ends with a game starting,
  `acceptChallenge`, a real-time challenge of ours, a new token, Switch user (`ChessConnector::switchUser`).
  Hand tests: `docs/LI-09-ManualTests.md`. LI-16: the seek's game is remembered (`_seekGameId`; its `gameFull`
  sets `RematchInfo::fromSeek`, with `rated`): `canSeekAgain()`, `seekAgain()` (the same clock, rating and
  variant, as they were asked for, whatever game it met); a rejoin of it after a restart isn't known as one. Hand tests: `docs/LI-16-ManualTests.md`.
- **Quick pairing's wishes (LI-40; only where the traits have `seekWishes`):** `startSeek(…, allowBots)` (a free bot takes the seat
  when nobody comes; always casual) and `startSpeedSeek(speed, rated, allowBots)` (any clock of a speed, or `any`; `seek` has
  `anyClock`, no clock of its own) go to `POST /x/seek`, a seek without either stays on `/api/board/seek`. There a search's own
  answer names its game (`seekAnswered`: `{"gameId"}`, whatever its speed; `{"error"}`: nobody came), on both paths; the
  `gameStart` may come first, and `seekMatches` doesn't ask an any-clock seek's speed. `seekAgain()` repeats the wish
  (`RematchInfo::seek`), not the clock it met.
- **Who else is waiting (LI-40; there too, on either path):** 10 s into a real-time seek, then every 3 s (the server's limit),
  `GET /x/seek/near` → `seekNearby`, up to three searches that nearly fit, and our own search's id; no search of ours, or a 4xx (but 408 and 429): not
  asked again. `joinNearSeek(id)` and `widenSeek()` (`seekCanWiden`; the seek's state becomes any clock of its speed), one at a time
  (`seekNearAction`); refused: `seekNearFailed`, the seek waits on. A joined game has the other's clock and rating: from the sending on
  `seekMatches` asks neither (`_seekTakesAnyGame`).
- **Screenshot mode:** no refreshes of its own, our moves aren't posted, the token is a placeholder.

## Invariants
- A token never reaches QML: `UserManager::accountToken(server, address)` is C++ only, profile exports never
  carry one, and a client gets only its own server's, linked at that server's `apiUrl`.
- One event stream per token.
- No chat for an account in kid mode, nor for one not known yet not to be (`chatAllowed`, LI-29).
- Every request ends after 30 s without a byte (`RequestTimeoutMs`, an inactivity timeout on `OnlineClient`'s
  and `LichessAuth`'s `QNetworkAccessManager`; `setRequestTimeout` for the tests); the streams live on
  Lichess's keep-alive lines. A reply that timed out (`timedOut`: canceled or `TimeoutError`, and we didn't abort it)
  fails as "<server> didn't answer" (`noAnswerMessage`), and the busy state it held clears; a game stream timed
  out before its `gameFull` fails as one (`rejoinFailed`, else `networkError`).
- One seek at a time, across the servers (`OnlineHub`); none while a real-time challenge of ours waits.
- Chess++ plays only what the server's `playsVariant` allows (Lichess: standard and chess960): another variant is listed with `canPlayHere`
  false, and a game of one that starts anyway is refused by `ChessConnector::onLichessGameStarted`.
- `OnlineCore` includes no server's header and references no plugin: what is Lichess's goes into its plugin
  (LI-18; `scripts\Check-OnlineIsolation.ps1`).
- A raised `OnlineServer` / `OnlineProviderPlugin` contract raises `OnlineHub::CoreVersion` (11 since LI-41) and the plugins'.
- Tests never play against lichess.org: `FakeLichess` on 127.0.0.1 (`setBaseUrl`). The one exception,
  `LichessNetworkTests`, only checks a fake token there.
