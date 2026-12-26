#pragma once
#include "onlinecore_global.h"
#include "OnlineServer.h"
#include "OnlineStream.h"
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSet>
#include <QTimer>
#include <QVariantMap>
#include <functional>
#include <memory>

class QNetworkReply;

// LI-08: a line of a game's chat: the Board API's chatLine (the game stream) or an element of GET .../chat.
// The user is the name as the server sends it ("lichess" for the server's own lines: OnlineServer::chatSystemUser).
// LI-30: the side that wrote it, where the server says (Viger Chess's "color", in both; every guest there has the
// same name); Lichess doesn't.
class ONLINECORE_EXPORT OnlineChatLine
{
public:
	OnlineChatLine() = default;
	OnlineChatLine(const QString& user, const QString& text, const QString& color = {})
		: _user(user), _text(text), _color(sideOf(color)) {}
	QString user() const { return _user; }
	QString text() const { return _text; }
	QString color() const { return _color; } // "white", "black", or "" when the server doesn't say
	bool operator==(const OnlineChatLine& other) const
	{
		return _user == other._user && _text == other._text && _color == other._color;
	}

	// GET .../chat: [{ "text": "...", "user": "name", "color": "white" }, ...], oldest first; a line without text is
	// left out.
	static QList<OnlineChatLine> fromJson(const QByteArray& body);

private:
	static QString sideOf(const QString& color); // "white" or "black", else ""

	QString _user;
	QString _text;
	QString _color;
};

// LI-07: a player of an online game, as gameFull gives them (the Board API's GameEventPlayer): name,
// title ("GM", "BOT", …), rating and whether it is provisional. Lichess's AI has no name, only its level.
// gameFull has no flair: OnlineClient asks /api/users for it once the game has started (LI-11).
class ONLINECORE_EXPORT OnlinePlayer
{
public:
	OnlinePlayer() = default;
	static OnlinePlayer fromJson(const QJsonObject& player);
	// The player as gameFull has them, plus the flair once it came ("flairUrl"): fromJson reads it back
	// (LI-14: a kept Lichess game's players).
	QJsonObject toJson() const;

	QString name() const;  // "Stockfish level 3" for the AI; "" for an anonymous player
	QString title() const { return _title; }
	int     rating() const { return _rating; }  // 0: none (anonymous, the AI)
	bool    provisional() const { return _provisional; }
	QString ratingText() const;  // "1523", "1523?" (provisional, as lichess.org writes it), "" without one
	bool    isAi() const { return _aiLevel > 0; }
	QString id() const { return _id; }          // Lichess's user id (lowercase); "" for the AI, an anonymous player
	QString flairUrl() const { return _flairUrl; } // LI-11: the flair's image, "" without one (or not known yet)
	// LI-30: gameFull's "profile": true, Viger Chess's for a player with an account (a page of their own); a guest
	// there has none. Lichess never sends it.
	bool    hasProfile() const { return _profile; }
	void    setFlairUrl(const QString& url) { _flairUrl = url; }
	// LI-20: a rated game's change of the player's rating, once the server has told it (gameRatingChanged);
	// rating() stays the one from before the game.
	bool    hasRatingDiff() const { return _hasRatingDiff; }
	int     ratingDiff() const { return _ratingDiff; }
	void    setRatingDiff(int diff) { _ratingDiff = diff; _hasRatingDiff = true; }

private:
	QString _id;
	QString _flairUrl;
	QString _name;
	QString _title;
	int     _rating = 0;
	bool    _provisional = false;
	int     _aiLevel = 0;
	bool    _profile = false;
	int     _ratingDiff = 0;
	bool    _hasRatingDiff = false;
};

// Settings of the last game, kept so a rematch can recreate it with colors swapped.
struct RematchInfo
{
	QString gameId;              // the game itself: the opponent's rematch offer names it in rematchOf
	QString opponentId;          // Lichess user id; empty = anonymous opponent
	QString opponentName;
	bool    playedAsWhite     = true;
	int     clockLimitSec     = 0; // 0 with days == 0: no clock (unlimited)
	int     clockIncrementSec = 0;
	int     days              = 0; // correspondence: days per move
	QString variant           = QStringLiteral("standard");
	QString startFen;            // a Chess960 game's start (gameFull's initialFen): its rematch keeps it (LI-01A); "" = none
	bool    rated             = false;
	QString casualReason;        // LI-35: why the server made a rated game casual (Viger Chess's "pairLimit"); "" = it didn't
	bool    fromSeek          = false; // LI-16: paired by our real-time seek (quick pairing): seekAgain() repeats it
	QVariantMap seek;            // LI-40: that seek (OnlineClient::seekState), {} when it isn't known
	bool    valid             = false;
};

// LI-18: a player's account on one online server, through the Board API (Lichess's, which other servers
// answer too): challenges, quick pairing, the game, its actions, the ongoing games, the event stream. What
// the server does its own way (addresses, links, what may be played there, its name, signing in) its
// OnlineServer says. Its comments name Lichess where the Board API's behaviour is Lichess's.
class ONLINECORE_EXPORT OnlineClient: public QObject
{
	Q_OBJECT
	// LI-04: the player's unfinished games on Lichess (refreshOngoingGames), one map per game, most
	// urgent first: gameId, color, opponentName, opponentRating, opponentIsAi, isMyTurn, secondsLeft,
	// timeLeftText, speed, variant, variantName ("Chess960"), canPlayHere, lastMove, fen, rated.
	Q_PROPERTY(QVariantList ongoingGames READ ongoingGames NOTIFY ongoingGamesChanged)
	Q_PROPERTY(bool ongoingGamesLoading READ ongoingGamesLoading NOTIFY ongoingGamesChanged)
	Q_PROPERTY(QString ongoingGamesError READ ongoingGamesError NOTIFY ongoingGamesChanged) // the last refresh failed
	// LI-15: the player's finished games on the server (recentGames, C++: RecentGames makes QML's list of them).
	Q_PROPERTY(bool recentGamesLoading READ recentGamesLoading NOTIFY recentGamesChanged)
	Q_PROPERTY(bool recentGamesLoaded READ recentGamesLoaded NOTIFY recentGamesChanged) // false again once a game has ended
	Q_PROPERTY(QString recentGamesError READ recentGamesError NOTIFY recentGamesChanged)
	Q_PROPERTY(bool moreRecentGames READ moreRecentGames NOTIFY recentGamesChanged)     // there may be older ones
	// LI-39: the server's bots that are online, free ones first: { name, level (1 to 5), playing, rated } each.
	Q_PROPERTY(QVariantList bots READ bots NOTIFY botsChanged)
	Q_PROPERTY(bool botsLoading READ botsLoading NOTIFY botsChanged)
	Q_PROPERTY(QString botsError READ botsError NOTIFY botsChanged) // the last load's; the list before it stays
	// LI-41: who is on the server now: { people, bots, games }; empty until it has said so, and after a load that failed.
	Q_PROPERTY(QVariantMap onlineNow READ onlineNow NOTIFY onlineNowChanged)
	Q_PROPERTY(bool tvLoading READ tvLoading NOTIFY tvLoadingChanged) // askTvGame() waits for its answer
	// BL-10: the challenges to the player waiting on Lichess, oldest first: id, url, challengerId,
	// challengerName, challengerRating (0: none), challengerProvisional, challengerTitle,
	// challengerText ("FM Speedy (2105?)"), timeControlText ("10+5", "3 days per move", "No clock"),
	// speed, rated, variant, variantName, ourSide ("white", "black", "random"), sideText ("You play Black",
	// "Random side"), canPlayHere (the Board API can play it), rematchOf.
	Q_PROPERTY(QVariantList incomingChallenges READ incomingChallenges NOTIFY incomingChallengesChanged)
	// The opponent's rematch offer the finished game's own bar shows (watchForRematch); "" for none.
	// The challenge bar leaves that one out.
	Q_PROPERTY(QString rematchOfferId READ rematchOfferId NOTIFY rematchOfferIdChanged)
	// LI-09: the real-time seek waiting for an opponent (startSeek): {} when none, else { limitSec,
	// incrementSec, speed ("rapid", "classical"), rated, variant, since (ms since the epoch), allowBots, anyClock }.
	// anyClock (startSpeedSeek): no clock of its own (0 and 0), any of its speed; speed "any": any at all.
	Q_PROPERTY(QVariantMap seek READ seekState NOTIFY seekChanged)
	Q_PROPERTY(bool seeking READ seeking NOTIFY seekChanged)
	// The seconds the seek has waited, counted here once for every view (the grid's tile, each page's
	// SeekIndicator): it changes once a second, only while seeking.
	Q_PROPERTY(int seekWaitedSec READ seekWaitedSec NOTIFY seekWaitedChanged)
	// LI-40: who else is waiting, up to three searches that nearly fit the waiting seek: { id, name, rating (0 none),
	// provisional, clock ("5+0"), speed, rated, botLevel (0 a person) }. Asked where the traits have seekWishes, 10 s into
	// a seek and every 3 s from then on. seekCanWiden: widenSeek() may be called. seekNearAction: what is under way,
	// the id being joined, "widen", or "".
	Q_PROPERTY(QVariantList seekNearby READ seekNearby NOTIFY seekNearbyChanged)
	Q_PROPERTY(bool seekCanWiden READ seekCanWiden NOTIFY seekNearbyChanged)
	Q_PROPERTY(QString seekNearAction READ seekNearAction NOTIFY seekNearbyChanged)
	// LI-18: its server, for QML (id, name, webHost, profileUrl, tokenHint, traits); another one when the
	// account's address changes (setServer, step 5b).
	Q_PROPERTY(OnlineServer* server READ serverObject NOTIFY serverChanged)

public:
	explicit OnlineClient(std::shared_ptr<OnlineServer> server, QObject* parent = nullptr);
	~OnlineClient() override;

	const OnlineServer& server() const { return *_server; }
	std::shared_ptr<OnlineServer> sharedServer() const { return _server; }
	OnlineServer* serverObject() const { return _server.get(); }
	// LI-18 step 5b: the same server at another address (a server whose address is the account's): what this
	// client had there goes (the game's stream, the seek, the token and all it brought, the last game); the
	// addresses are the new server's (also over setBaseUrl's). serverChanged.
	void setServer(std::shared_ptr<OnlineServer> server);

	void setToken(const QString& decryptedToken);
	void setUsername(const QString& username);
	QString username() const { return _username; }

	Q_INVOKABLE void validateToken(const QString& token);
	// GET /api/account with our token: emits accountFetched, or authExpired on a 401.
	void refreshAccount();
	// "perfs" of /api/account: { "blitz": { rating, games, prov }, ... } for the pools that have a rating
	// (bullet, blitz, rapid, classical, correspondence, chess960).
	static QVariantMap parseRatings(const QJsonObject& account);
	// Lichess's name of a variant key: "chess960" → "Chess960", "kingOfTheHill" → "King of the Hill".
	Q_INVOKABLE static QString variantName(const QString& variant);
	// A gameFull's variant ("standard" when none) and its start position: initialFen, "" for "startpos".
	static QString variantOf(const QJsonObject& gameFull);
	static QString startFenOf(const QJsonObject& gameFull);
	// color: our side, "white", "black" or "random". Lichess's open challenge has no colour of its
	// own: we take our seat when we accept it (waitForGameStart), and the friend gets the other link.
	// days > 0 (with minutes 0): a correspondence game with that many days per move. rated (LI-27): sent only
	// with a clock or days (unlimited is casual); a server may refuse it for a guest (rookrelay: 403).
	Q_INVOKABLE void createOpenChallenge(int minutes, int increment, const QString& color, const QString& variant,
	                                     int days = 0, bool rated = false);
	// A challenge to a named player: the only way to play Blitz from a Board API app (LI-02). Sent:
	// directChallengeSent; refused by Lichess (no such player): networkError. limitSec 0 with days 0:
	// unlimited. color: "white", "black" or "random". variant: "standard" or "chess960" (Lichess picks the position).
	// rated: as createOpenChallenge's. A rematch (createRematch) is rated as its game was, but a Chess960
	// rematch, which sends its position, is casual.
	Q_INVOKABLE void challengePlayer(const QString& username, int limitSec, int incrementSec, int days, const QString& color,
	                                 const QString& variant = QStringLiteral("standard"), bool rated = false);
	// LI-37: the last challenge to a named player stays on the server without us (no clock).
	Q_INVOKABLE bool directChallengeStays() const { return !_directKeepAlive; }
	// Stop waiting for it without withdrawing it (directChallengeLeft): its game, once accepted, is in ongoingGames.
	Q_INVOKABLE void leaveDirectChallenge();
	Q_INVOKABLE bool isUsername(const QString& text) const; // could be one on this server (OnlineServer::isUsername)
	// Lichess drops a challenge with a clock after 20 s unless a request keeps it alive. The others stay there for
	// two weeks. We wait for either (LI-37); a wait for one that stays can be left (leaveDirectChallenge).
	static bool needsKeepAlive(const RematchInfo& game) { return game.clockLimitSec > 0 || game.clockIncrementSec > 0; }
	// color: accept an open challenge as that side ("" = whatever Lichess gives). A challenge to the
	// player (incomingChallenges) stays listed until its game starts; if Lichess refuses it,
	// challengeAcceptFailed says why (otherwise networkError).
	Q_INVOKABLE void acceptChallenge(const QString& challengeId, const QString& color = {});
	// BL-16: the challenge acceptChallenge() is accepting, until its game starts (gameStarted), Lichess
	// refuses it (challengeAcceptFailed), its stream fails (networkError) or stopStream() drops it. Its
	// row stays in incomingChallenges meanwhile (also after Lichess's gameStart), so its Accept says so.
	QString acceptingChallengeId() const { return _acceptingId; }
	// "Join a game": a Lichess link or a game id. A player link (…?color=black, …/black) joins as
	// that side. False if it is neither a link nor an id.
	Q_INVOKABLE bool joinFromUrl(const QString& urlOrId);
	Q_INVOKABLE void streamGame(const QString& gameId);
	// LI-06: open the running game's stream again now; its gameFull tells what Lichess has (a move of
	// ours that got no answer). While the stream is lost it reconnects on its own.
	void resyncGame();
	// Tests: a fake server instead of lichess.org, and shorter waits: a stream is lost after
	// silenceMs without even a keep-alive line (Lichess sends one every 7 s), the first reconnect
	// comes after firstRetryMs (then twice as long each time, up to 15 s), a move without an answer
	// gives up after moveTimeoutMs, challenges not resent within settleMs of a reconnect are gone, and
	// an event stream Lichess refused (a 4xx but 401, e.g. 429) is tried again after refusedRetryMs.
	void setBaseUrl(const QString& url) { _baseUrl = url; }
	// LI-11: where the flair images are (the server's assetUrl(): lichess1.org); the tests' fake server instead.
	void setAssetBaseUrl(const QString& url) { _assetBaseUrl = url; }
	// A flair's image: <asset base>/assets/flair/img/<flair>.webp; "" for a name that isn't one
	// ("people.man-raising-hand": lowercase letters, digits, '.' and '-' only).
	QString flairUrl(const QString& flair) const;
	void setStreamTiming(int silenceMs, int firstRetryMs, int moveTimeoutMs, int settleMs = 3000,
	                     int refusedRetryMs = 60000);
	// LI-12: every request ends when nothing has come for this long (an inactivity timeout: the streams
	// live on Lichess's keep-alive lines, ~7 s apart). A move POST has its own (moveTimeoutMs), the
	// flairs' too. LichessAuth uses the same. Tests: shorter.
	static constexpr int RequestTimeoutMs = 30000;
	void setRequestTimeout(int ms) { _nam.setTransferTimeout(ms); }
	// A reply that timed out (Qt ends it as canceled, or TimeoutError in newer Qt). Only for one we haven't aborted ourselves: a
	// 401's abort (authenticationRequired) isn't one.
	static bool timedOut(const QNetworkReply* reply);
	// LI-38: a call the server refused, with its X-Request-Id: the server's log has the same id. Nothing without one.
	static void logRequestId(const QNetworkReply* reply);
	// "Lichess didn't answer": a request that timed out, in the server's name.
	QString noAnswerMessage() const { return QStringLiteral("%1 didn't answer").arg(_server->name()); }
	QString signInExpiredMessage() const { return QStringLiteral("%1 sign-in expired").arg(_server->name()); }

	// BL-10: the account's event stream (/api/stream/event), open and reconnecting until the token
	// changes: incoming challenges, the start of a game we wait for, rematch offers, games started or
	// ended elsewhere. Lichess allows one per token: everything here shares it. No-op without a token
	// or offline (screenshot mode).
	void startEventStream();
	bool eventStreamOpen() const { return _eventStream->isOpen(); }
	QVariantList incomingChallenges() const { return _incomingChallenges; }
	QString rematchOfferId() const { return _rematchOfferId; }
	// Lichess shows the challenger the reason: generic, later, tooFast, tooSlow, timeControl, rated,
	// casual, standard, variant, noBot, onlyBot.
	Q_INVOKABLE void declineChallenge(const QString& challengeId, const QString& reason = QStringLiteral("generic"));

	// LI-09 quick pairing: a public seek (POST /api/board/seek) for a random opponent. Real time
	// (limitSec / incrementSec; the Board API allows Rapid and Classical only, Lichess refuses the rest):
	// the seek lives while its request stays open, seekState() says so, and its game starts as any
	// (gameStarted), from the first gameStart of a lobby or pool game that isn't a known one and is of
	// the seek's speed, variant and rating (seekMatches; a rated seek's game may be casual, LI-35). days > 0 (limitSec 0): a correspondence seek,
	// left on Lichess (seekSent; the API can't cancel it). One seek at a time: a new one replaces the last.
	// Not while a real-time challenge of ours waits (one game at a time): refused. Refused or ended
	// unpaired: seekFailed. Offline (screenshot mode): the state only, nothing sent.
	// LI-40, only where the traits have seekWishes (POST /x/seek; elsewhere ignored): allowBots: a free bot takes the
	// seat when nobody comes; such a seek is casual, whatever `rated` says.
	Q_INVOKABLE void startSeek(int limitSec, int incrementSec, int days, bool rated, const QString& variant,
	                           bool allowBots = false);
	// LI-40, only there too (else refused): a real-time seek of standard chess with any clock of a speed: "bullet",
	// "blitz", "rapid", "classical" or "any".
	Q_INVOKABLE void startSpeedSeek(const QString& speed, bool rated, bool allowBots = false);
	// Closes the real-time seek's request: Lichess drops the seek. Also a game starting (streamGame; a
	// rejoin once its game is there, so a rejoin that fails keeps the seek), an accept (acceptChallenge,
	// acceptRematch), a real-time challenge of ours (createOpenChallenge, challengePlayer), another token
	// or none, ChessConnector::switchUser. Not stopStream(): a seek outlives leaving a game.
	Q_INVOKABLE void cancelSeek();
	QVariantMap seekState() const { return _seek; }
	bool seeking() const { return !_seek.isEmpty(); }
	int seekWaitedSec() const { return _seekWaitedSec; }
	// Screenshot scenes: the waited time shown, the same every run (the count stops).
	Q_INVOKABLE void fixSeekWaited(int seconds);
	// LI-40: play one of seekNearby: our seek ends with that game, which has the other's clock and rating. Refused (it is
	// gone): seekNearFailed, and the seek waits on.
	Q_INVOKABLE void joinNearSeek(const QString& id);
	// LI-40: the waiting seek takes every clock of its speed from now on (its state becomes a startSpeedSeek's).
	Q_INVOKABLE void widenSeek();
	QVariantList seekNearby() const { return _seekNearby; }
	bool seekCanWiden() const { return !_seekOwnId.isEmpty() && !_seek.value(QStringLiteral("anyClock")).toBool(); }
	QString seekNearAction() const { return _seekNearAction; }
	static QVariantList parseNearSeeks(const QJsonObject& answer); // { "nearMisses": [...] }
	Q_INVOKABLE void fixSeekNearby(const QVariantList& rows); // screenshot scenes: these, nothing asked
	void setSeekNearTiming(int firstMs, int againMs);         // tests: shorter waits
	// Lichess's speed of a clock: limit + 40 × increment seconds: "ultraBullet", "bullet", "blitz",
	// "rapid", "classical".
	Q_INVOKABLE static QString speedOf(int limitSec, int incrementSec);
	// A gameStart event's game ({ gameId, source, speed, variant, rated, hasMoved, … }) that is the
	// running seek's.
	bool isSeekGame(const QJsonObject& game) const;
	// Tests: Lichess closed the seek's request (paired or expired): Your games is asked quietly (not
	// the visible list's refresh) every pollMs for its game, given up after fallbackMs.
	void setSeekTiming(int fallbackMs, int pollMs);
	// A "challenge" event ({ challenge, compat }) as a row of incomingChallenges (canPlayHere: the server's).
	QVariantMap parseChallenge(const QJsonObject& challengeEvent) const;
	// One line of the event stream (tests feed lines here).
	void handleEventStreamLine(const QByteArray& line);
	// registerAsPlayer: POST /accept on our own open challenge first (needed for the Board API
	// stream of an open challenge; not possible for a challenge we sent to a user), as myColor.
	Q_INVOKABLE void waitForGameStart(const QString& gameId, bool registerAsPlayer = true, const QString& myColor = {});
	// After a restart: wait again for our own open challenge. We play the side the friend's link doesn't.
	Q_INVOKABLE void resumeOpenChallenge(const QString& gameId, const QString& friendUrl);

	// LI-04: GET /api/account/playing (real-time and correspondence games); no-op without a token.
	Q_INVOKABLE void refreshOngoingGames();
	// Back into one of them: its stream starts with gameFull (all moves), then gameStarted as for any game.
	// Until then rejoiningGameId() is the game's; a stream that ends first gives rejoinFailed (not
	// networkError), and stopStream() drops the rejoin quietly.
	Q_INVOKABLE void rejoinGame(const QString& gameId);
	QString rejoiningGameId() const { return _rejoiningGameId; }
	// LI-15: the player's finished games as the server exports them (GET /api/games/user/<name>, one JSON object per
	// game, SAN moves, lastFen), newest first, in pages of RecentGamesPage. loadRecentGames() asks for the first page
	// again (the list stays until its answer), loadMoreRecentGames() for the games before the last one. Kept until the
	// account changes; asked only when a page shows them (the server limits the export).
	static constexpr int RecentGamesPage = 10;
	Q_INVOKABLE void loadRecentGames();
	Q_INVOKABLE void loadMoreRecentGames();
	const QList<QJsonObject>& recentGames() const { return _recentGames; }
	bool recentGamesLoading() const { return _recentGamesReply != nullptr; }
	bool recentGamesLoaded() const { return _recentGamesLoaded; }
	QString recentGamesError() const { return _recentGamesError; }
	bool moreRecentGames() const { return _moreRecentGames; }
	void setRecentGames(const QList<QJsonObject>& games, bool more); // the tests, the screenshot scenes
	// LI-39: GET /x/bots, a public list; only where the server's traits have bots. No polling: a page asks when it opens.
	Q_INVOKABLE void loadBots();
	// Whether a rated game may be asked of this bot now (GET /api/user/<name>, "botRated"): its row's `rated`, false
	// until the server has said so.
	Q_INVOKABLE void askBotRated(const QString& name);
	QVariantList bots() const { return _bots; }
	bool botsLoading() const { return _botsReply != nullptr; }
	QString botsError() const { return _botsError; }
	static QVariantList parseBots(const QJsonObject& answer); // { "bots": [...] }
	// LI-41, only where the server's traits have tv; no polling. loadOnlineNow: GET /x/online, public. askTvGame: the game
	// its site shows first at this moment (GET /x/tv): tvGameFound with that game's page to watch, or tvFailed.
	Q_INVOKABLE void loadOnlineNow();
	Q_INVOKABLE void askTvGame();
	QVariantMap onlineNow() const { return _onlineNow; }
	bool tvLoading() const { return _tvReply != nullptr; }
	// LI-41, only where the traits have siteTheme, and with a token: the look of the server's site (GET /x/theme), as it
	// names it ("christmas"); "" until it has said so and without a token. A load that fails leaves the last one.
	void loadSiteTheme();
	QString siteTheme() const { return _siteTheme; }
	QVariantList ongoingGames() const { return _ongoingGames; }
	bool ongoingGamesLoading() const { return _ongoingGamesLoading; }
	// The list came from Lichess (or setOngoingGames) at least once for this account: while a refresh is in
	// flight, ongoingGames() is still the last list, not an empty one that hasn't loaded yet (BL-24).
	bool ongoingGamesLoaded() const { return _ongoingGamesLoaded; }
	bool isOngoingGame(const QString& gameId) const; // in ongoingGames()
	QString ongoingGamesError() const { return _ongoingGamesError; }
	void setOngoingGames(const QVariantList& games); // tests and screenshot scenes (no network), from C++
	// Screenshot mode: the refreshes the app starts on its own (refreshAccount, refreshOngoingGames)
	// do nothing, and our moves aren't posted (the premove scenes play one); the scenes' token is a
	// placeholder, and no scene creates or joins a game.
	void setOffline(bool offline) { _offline = offline; }
	// The rows of ongoingGames from the answer of /api/account/playing ({ "nowPlaying": [...] }).
	QVariantList parseOngoingGames(const QJsonObject& playing) const;
	// "45 s", "3 min", "47 h", "2 days"; "" for no clock (negative).
	static QString timeLeftText(int seconds);

	// Rematch the last game with colors swapped: a direct challenge to a registered opponent
	// (emits directChallengeSent), or a new open challenge for an anonymous one (emits
	// challengeCreated). Either way gameStarted follows once the opponent joins.
	void createRematch(); // via ChessConnector::rematch()
	bool canRematch() const { return _lastGame.valid && !_token.isEmpty(); }
	// LI-16: the last game was paired by our real-time seek (matched in the event stream or Your games while it
	// waited; a rejoin of it later isn't known as one). seekAgain(): the same seek again (startSeek: its clock, or
	// any clock of its speed as it was asked for (LI-40), its bots,
	// rating and variant; a Chess960 one gets a new position). Changes with canRematchChanged.
	bool canSeekAgain() const { return canRematch() && _lastGame.fromSeek; }
	void seekAgain(); // via ChessConnector::newOpponent()
	// After the game: listen for the opponent's rematch offer until stopStream(). Lichess sends it
	// on the event stream as a challenge to us (emits rematchOffered, then maybe rematchOfferCanceled).
	void watchForRematch();
	void acceptRematch();  // the offer's id is the new game's id: gameStarted follows
	void declineRematch();
	// A "challenge" event's challenge that is the opponent's rematch offer after lastGameId.
	static bool isRematchOffer(const QJsonObject& challenge, const QString& lastGameId, const QString& username);
	const RematchInfo& lastGame() const { return _lastGame; }
	// LI-07: the current game's players, from its gameFull (set before gameStarted); empty before one.
	const OnlinePlayer& gamePlayer(bool white) const { return white ? _white : _black; }
	// LI-14: the started game's gameFull as it came (id, rated, speed, clock, daysPerTurn, createdAt, the
	// players, …), set before gameStarted; {} once a refused game is dropped.
	const QJsonObject& currentGameFull() const { return _gameFull; }
	// LI-11: what /api/users says of the players' flairs (fetchPlayerFlairs), for the players of
	// gamePlayer() of the game that started; gamePlayersChanged says so.

	// Settings of the game described by a Board API "gameFull" stream line, from our side.
	static RematchInfo parseRematchInfo(const QJsonObject& gameFull, const QString& username);
	// endsGame: the move ends the game on our board (a mate): the player may leave before the server has it, and it is
	// still sent again after a 503 with Retry-After (LI-38).
	Q_INVOKABLE void postMove(const QString& gameId, const QString& uciMove, bool endsGame = false);
	// Our move is on our board and on its way (postMove() calls it; tests call it directly): the
	// stream's echo of it isn't the opponent's move.
	void trackSentMove(const QString& uciMove) { _sentMoves.append(uciMove); }
	Q_INVOKABLE void resign(const QString& gameId);
	Q_INVOKABLE void offerDraw(const QString& gameId, bool accept);
	Q_INVOKABLE void requestTakeback(const QString& gameId, bool accept);
	Q_INVOKABLE void abortGame(const QString& gameId);
	// LI-08: the game's chat (the Board API's room "player"). Both take the game's id and work after the game has
	// ended (the stream is closed then and currentGameId() is clear); stopStream() doesn't cancel them. sendChat cuts
	// the text to chatText() and sends nothing for an empty one; nothing at all without the server's chat trait.
	// A line that went: chatSent (the stream may echo it as a chatLine); one that didn't: chatFailed. fetchChat:
	// chatLoaded, or nothing when it fails (a chat that can't be read is not an error to show).
	static constexpr int ChatMaxLength = 140;
	// A line as the server keeps it: control characters (tab, line break) and "other symbols" (emoji, a chess piece,
	// a heart, a tick) are dropped (recorded on lichess.org, 2026-12-21); so are zero-width and direction marks; then
	// it is composed (NFC) and each run of white space made one space, trimmed (Viger Chess's, LI-30; on lichess.org
	// too, where inner spaces are kept: we send it already so). The same text must be what ChessConnector expects back
	// as the stream's echo, or our own line shows twice.
	static QString chatText(const QString& text);
	// LI-29: whether this account may chat: only once it is known not to be in kid mode (AppServices, from the
	// profile's account). While it may not, no chat is sent, asked for or given on: Lichess leaves that to the app.
	void setChatAllowed(bool allowed);
	bool chatAllowed() const { return _chatAllowed; }
	Q_INVOKABLE void sendChat(const QString& gameId, const QString& text);
	void fetchChat(const QString& gameId);
	void claimVictory(const QString& gameId); // allowed once opponentGone's countdown ends
	Q_INVOKABLE void stopStream();
	Q_INVOKABLE void cancelChallenge(const QString& challengeId); // challengeCanceled at once
	// LI-36: the app is closing (AppServices, aboutToQuit): a direct challenge with a clock still waiting is
	// cancelled, and this returns once the server has answered or after waitMs. Without the cancel Lichess keeps it
	// for about 20 s after the connection drops, and a game accepted then would start with nobody at the board.
	// One that stays on the server (directChallengeStays) and an open link are left there. No signal.
	void withdrawChallengeOnQuit(int waitMs = 2000);

	Q_INVOKABLE QString gameIdFromUrl(const QString& urlOrId) const; // the server's link, or a bare id

	static QString encryptToken(const QString& plaintext);
	static QString decryptToken(const QString& base64Ciphertext);
	static bool    resolveIsWhite(const QString& myColor, const QString& whiteId, const QString& username);

	QString currentGameId() const { return _currentGameId; }
	// Tests and the takeback scene: the game of the lines fed to handleGameStreamLine(), without a stream.
	void setCurrentGameId(const QString& gameId) { _currentGameId = gameId; }
	// The lichess-new-opponent scene (LI-16): the game fed next was paired by a seek, without the event stream.
	void setSeekGameId(const QString& gameId) { _seekGameId = gameId; }

	// One line of the Board API game stream (from _gameStream; tests feed lines here).
	// Returns false once the game has ended: the stream is closed, the rest not read.
	bool handleGameStreamLine(const QByteArray& line);
	// LI-20: a finished game's export (GET /game/export/<id>, JSON): emits gameRatingChanged and returns true
	// when both players' ratingDiff are in it; false otherwise (not computed yet, a casual game). Tests and the
	// lichess-result scene feed it.
	bool handleGameExport(const QString& gameId, const QByteArray& json);

signals:
	void serverChanged();
	void tokenValidated(bool ok, QString username);
	void accountFetched(QString username, QVariantMap ratings, bool kid); // kid: in kid mode (LI-29; not told: false)
	void chatAllowedChanged(); // LI-29
	void authExpired(); // Lichess answered 401 to a call made with our token
	void challengeCreated(QString gameId, QString joinUrl);
	// moves: the game's moves so far (UCI), e.g. of a game rejoined; empty for a new game. They are
	// the start's, not sent again with opponentMoveReceived (BL-18). variant: gameFull's ("standard",
	// "chess960", …: any, the receiver refuses what it can't play); startFen: its initialFen, "" for the
	// standard start (LI-01A).
	void gamePlayersChanged(); // LI-11: gamePlayer()'s flairs came (after gameStarted)
	void gameStarted(QString gameId, bool playingAsWhite, QString opponentName, QString opponentAvatarUrl, QStringList moves,
	                 QString variant, QString startFen);
	void opponentMoveReceived(QString uciMove); // the opponent's new move(s) after the start
	// The game's moves changed other than by new moves: an accepted takeback (a shorter list), a
	// move of ours that Lichess refused, or a list that disagrees with ours. All the moves, as Lichess has them.
	void moveListReplaced(QString uciMoves, bool moveRefused); // moveRefused: Lichess refused our move
	// LI-02: the game's clock, after gameStarted; correspondence: limitMs is the time for a move.
	void clockStarted(qint64 limitMs, qint64 incrementMs, bool correspondence);
	void clockUpdated(qint64 whiteMs, qint64 blackMs, bool whiteToMove, bool running); // Lichess's times
	// LI-26: the side to move has msLeft for the game's first move, else the server aborts the game (a state's
	// `expiration`); -1: no first move is awaited (both have moved). Not sent with the end: the last one stays. plies: the game's moves
	// then (0: White's first move awaited, 1: Black's).
	void firstMoveExpiration(qint64 msLeft, int plies);
	// LI-33: what the server would refuse us now, with every state of a game going on: a draw offer before the game
	// has drawFromPly half-moves (-1: no limit told), a second takeback request for the same move of ours. Viger
	// Chess's; Lichess tells neither (always -1, false).
	void offerLimits(int drawFromPly, bool takebackUsed);
	void gameEnded(QString status, QString winner);
	// LI-20: a rated game's rating changes, once the server has computed them (after gameEnded; never for a
	// casual or aborted game, nor when the server doesn't tell them). The ratings before are gameFull's.
	void gameRatingChanged(QString gameId, int whiteRatingDiff, int blackRatingDiff);
	void networkError(QString message);
	// LI-13: resign, abort, draw or takeback (also an answer to the opponent's offer) failed: refused, or no
	// answer. action: "resign", "abort", "draw", "takeback"; message: "Resign failed: <Lichess's reason>".
	void gameActionFailed(QString gameId, QString action, QString message);
	// LI-08: the opponent's (or the server's) line, from the game stream; ours, once its POST went (the stream may
	// echo it); the chat so far (fetchChat); a line that didn't go: "Chat failed: <reason>".
	void chatReceived(QString gameId, OnlineChatLine line);
	void chatSent(QString gameId, QString text);
	void chatLoaded(QString gameId, QList<OnlineChatLine> lines);
	void chatFailed(QString gameId, QString text, QString message);
	void rejoiningChanged();                          // rejoinGame() started, or ended (a game, a failure, stopStream)
	void acceptingChanged();                          // acceptingChallengeId() changed
	void rejoinFailed(QString gameId, QString message); // rejoinGame()'s stream ended before its game started
	void challengeCanceled();
	void directChallengeSent(QString challengeId, QString opponentName); // we wait for the answer
	void directChallengeLeft(QString opponentName); // leaveDirectChallenge(): it stays on Lichess, the game is in ongoingGames once accepted
	void challengeDeclined(QString opponentName);
	void canRematchChanged();
	void rematchOffered();
	void rematchOfferCanceled(); // withdrawn by the opponent
	// The opponent left (gone) or came back. claimWinInSeconds: when claimVictory() becomes
	// possible; -1 if Lichess didn't say.
	void opponentGone(bool gone, int claimWinInSeconds);
	// The opponent can no longer play (their account is gone: rookrelay's "opponentLeft"; Lichess sends none):
	// the game ends for us at forfeitAtMs (ms since 1970) unless it ends sooner; 0: the notice is taken back.
	void opponentLeft(qint64 forfeitAtMs);
	void drawOfferReceived();
	void takebackRequested();
	void ongoingGamesChanged();
	void recentGamesChanged();
	void botsChanged();
	void onlineNowChanged();
	void tvLoadingChanged();
	void tvGameFound(const QString& url);
	void tvFailed(const QString& message);
	void siteThemeChanged();
	void incomingChallengesChanged();
	void challengeReceived(QString challengeId); // BL-10: a new one (not one resent after a reconnect, nor the rematch bar's)
	void challengeAcceptFailed(QString challengeId, QString message); // BL-10: Lichess refused Accept
	void rematchOfferIdChanged();
	// LI-06: the running game's stream was lost (false; it reconnects on its own) or is back (true,
	// once its gameFull has handed over what changed: the moves follow through the gate).
	void gameConnectionChanged(bool connected);
	// LI-06: Lichess itself refused the stream (a 401, a game it no longer streams): no more
	// reconnects. networkError says why.
	void gameStreamStopped();
	void seekChanged();
	void seekWaitedChanged();
	void seekFailed(QString message); // LI-09: Lichess refused the seek, or ended it unpaired
	void seekSent(QString message);   // LI-09: a correspondence seek is on Lichess
	void seekNearbyChanged();
	void seekNearFailed(QString message); // LI-40: a join or widening was refused; the seek waits on

private:
	// LI-30: zero-width and direction marks, dropped by chatText: U+200B, U+200E/F, U+202A–E, U+2060–4, U+2066–9, U+FEFF.
	static bool isInvisibleMark(char32_t code);
	QNetworkRequest makeRequest(const QString& path) const;
	// An error reply's text: the body's {"error": …}, else Qt's; a timeout: noAnswerMessage().
	QString errorMessage(const QByteArray& body, const QNetworkReply* reply) const;
	void checkAuthExpired(QNetworkReply* reply, bool unauthorized);
	// LI-38: a move's POST; `again`: its second and last try, after a 503 with Retry-After.
	void sendMove(const QString& gameId, const QString& uciMove, bool endsGame, bool again);
	void sendMoveAfterLeaving(const QNetworkRequest& request, int delayMs); // the mate of a game that was left
	void dropUnplayedMove(); // the game ended on the server without the move we sent: our board takes it back
	void sendMoveAgain(); // _moveRetry's time is up
	void dropMoveRetry(); // the move isn't waiting any more: played, taken back, or its game left
	static int retryAfterMs(const QNetworkReply* reply); // a 503's Retry-After; -1: none (or not a wait for a move)
	void postGameAction(const QString& gameId, const QString& action, const QString& failed);
	bool startedGameHasChat() const; // LI-08: the server has chat, and neither player is the AI (Lichess: no chat there)
	void createOpenChallengeSec(int limitSec, int incrementSec, int days, const QString& color,
	                            const QString& variant, bool rated, const QString& startFen = {});
	void challengeUser(const RematchInfo& game, const QString& color);
	void handleDirectChallengeLine(const QByteArray& line);
	void stopDirectChallenge();
	void directChallengeRefused(bool declined); // declined, or canceled by the server: the wait is over
	void stopWaitingForDirectChallenge(); // stop probing for the game; keeps the reply
	void gameStreamEnded(QNetworkReply::NetworkError error, const QString& errorString, bool authExpired); // before gameFull
	void setRejoiningGameId(const QString& gameId);
	void setAcceptingId(const QString& challengeId);
	void stopAll(bool keepAccept); // stopStream(); keepAccept: streamGame() of the game being accepted
	void fetchPlayerFlairs(); // LI-11: POST /api/users for the game's players' flairs (one request a game)
	// LI-20: the game just ended (status: gameState's): when it was rated, its export for the rating changes,
	// asked again a few times while they aren't there yet (attempt 0, 1, 2: after 1, 2 and 4 s).
	void fetchRatingChange(const QString& status);
	void requestGameExport(const QString& gameId, int attempt);
	void gameStreamRefused(bool authExpired, int httpStatus); // mid-game: Lichess said no, no more reconnects
	bool resyncMoves(const QStringList& moves); // a gameFull after a reconnect; true: our move was lost
	void applyStreamMoves(const QStringList& moves); // a gameState's moves against ours
	void startClock(const QJsonObject& gameFull);
	void updateClock(const QJsonObject& state, bool gameOver); // a gameFull's state, or a gameState
	void updateOfferLimits(const QJsonObject& state); // LI-33: our side's
	void updateFirstMoveExpiration(const QJsonObject& state); // LI-26: the same states, not the one that ends it
	void replaceMoveList(const QStringList& moves, bool moveRefused = false);

	void handleRematchOffer(const QString& type, const QJsonObject& challenge);
	void addIncomingChallenge(const QJsonObject& challengeEvent);
	void removeIncomingChallenge(const QString& challengeId);
	void dropChallengesNotResent(); // after a reconnect: the ones Lichess didn't send again are gone
	bool isIncomingChallenge(const QString& challengeId) const;
	void setRematchOfferId(const QString& id);
	void checkGameReady();
	void stopProbe(); // abort the /api/board/game/stream probe of checkGameReady()
	void onGameStartDetected(const QString& gameId);
	void cancelOngoingGamesRefresh(); // drop the /api/account/playing request in flight
	void endSeek(bool notify);        // close the seek's request, stop its fallback; seekChanged if notify
	void runSeek(QVariantMap seek, int days); // startSeek and startSpeedSeek: seek as seekState(), without `since`
	void startSeekGame(const QString& gameId); // the seek is paired: its game
	// LI-40: a line of the seek's own answer, where the traits have seekWishes: {"gameId"} is its game, whatever its
	// speed, {"error"} the end without one. True when the seek is over.
	bool seekAnswered(const QByteArray& line);
	void seekRequestFinished(QNetworkReply* reply);
	void pollSeekGame();              // the fallback: Your games asked quietly for the seek's game
	bool findSeekGame(const QVariantList& games); // a game there is the seek's: it starts
	// One rule for a gameStart and a row of Your games: a game Lichess paired (lobby, pool), new (not
	// known when the seek began, nor on the board or being accepted, no move of ours yet), of the seek's
	// speed (not asked of a seek with any clock, LI-40), variant and rating (neither asked once a near seek is joined). An empty speed or a missing rating: not told, not against it. A casual game
	// is a rated seek's too (LI-35): a server may make it casual (Viger Chess, after 10 rated games between the
	// same two players in 24 hours: gameFull's "casualReason"), and none makes a casual seek's game rated.
	bool seekMatches(const QString& gameId, const QString& source, const QString& speed, const QString& variant,
	                 const QVariant& rated, bool hasMoved) const;
	bool challengeWaiting() const;    // ours, created and waiting for the opponent (the challenge dialog)
	void openGameStream(const QString& gameId); // streamGame() without ending the seek (a rejoin)
	void updateSeekWaited();
	void askSeekNearby();             // LI-40: GET /x/seek/near, then again after _seekNearAgainMs
	void postNearAction(const QString& action, const QString& path, const std::function<void(const QJsonObject&)>& done);

	std::shared_ptr<OnlineServer> _server; // first: the addresses below come from it
	QNetworkAccessManager _nam;
	QString               _token;
	QString               _username;
	QString               _baseUrl;          // the server's apiUrl(); setBaseUrl: the tests' fake
	QString               _assetBaseUrl;     // the server's assetUrl(); setAssetBaseUrl
	QString               _currentGameId;
	QString               _rejoiningGameId;   // rejoinGame(): until its gameStarted, a failure or stopStream()
	bool                  _playingAsWhite  = true;
	bool                  _lastOppDraw     = false;
	bool                  _lastOppTakeback = false;
	QString               _waitForGameId;
	QStringList           _lastMovesList;   // the moves the stream has shown
	QStringList           _sentMoves;       // ours, sent but not in the stream yet (our board has them)
	QStringList           _postsInFlight;   // ours whose POST has no answer yet (LI-06), or is to be sent again (LI-38)
	QTimer                _moveRetry;       // LI-38: _retryMove is sent again when it ends
	QString               _retryGameId;
	QString               _retryMove;
	bool                  _retryEndsGame = false;
	QNetworkRequest       _retryRequest;    // as it was first sent: the account may be another once the game is left
	OnlineStream* _gameStream       = nullptr; // the Board API game stream; reconnects once gameFull came (LI-06)
	OnlineStream* _eventStream      = nullptr; // BL-10: the account's events, open while there is a token
	bool           _eventStreamFresh = false;   // (re)opened: its first line marks it connected
	QVariantList   _incomingChallenges;
	QSet<QString>  _challengesResent;           // since the event stream came back
	QTimer         _challengesSettle;           // then drop the ones not resent
	QTimer         _ongoingRefresh;             // gameStart / gameFinish elsewhere: one refresh for a burst
	QTimer         _eventStreamRetry;           // Lichess refused the event stream (not a 401): try again later
	QString        _acceptingId;                // acceptingChallengeId(): its gameStart isn't "elsewhere"
	bool           _acceptedGameStarted = false; // Lichess's gameStart for it came: the row goes when the accept ends
	QNetworkReply* _probeReply       = nullptr;
	QNetworkReply* _openChallengeReply   = nullptr; // POST /api/challenge/open in flight
	QNetworkReply* _acceptReply          = nullptr; // acceptChallenge's POST in flight (then the stream)
	bool           _gameFullSeen         = false;   // the game stream has sent gameFull: the game is on
	int            _stops                = 0;       // stopAll() calls: a game refused in gameStarted stops it (LI-01A)
	bool           _hasClock             = false;   // this game has one: real time or correspondence
	bool           _correspondence       = false;
	int            _moveTimeoutMs        = 10000;
	QNetworkReply* _directChallengeReply = nullptr; // keepAliveStream: open while the challenge waits
	QString        _directOpponentName;             // who it was sent to
	bool           _directKeepAlive      = true;    // needsKeepAlive(): the challenge lives while the request is open
	QString        _directChallengeId;
	bool           _directChallengeAccepted = false;
	bool           _directChallengeDone     = false; // a {"done":...} line arrived
	QTimer         _pollTimer;
	RematchInfo    _lastGame;
	OnlinePlayer  _white, _black;               // the current game's players (LI-07)
	QJsonObject    _gameFull;                    // the current game's gameFull (LI-14)
	QNetworkReply* _flairReply = nullptr;        // fetchPlayerFlairs() in flight (LI-11)
	bool           _watchingForRematch = false; // keep the event stream open for the opponent's offer
	QString        _rematchOfferId;             // the opponent's offer we got; empty = none
	QVariantList   _ongoingGames;
	bool           _ongoingGamesLoading = false;
	bool           _ongoingGamesLoaded  = false;
	QString        _ongoingGamesError;
	QNetworkReply* _ongoingGamesReply = nullptr; // the refresh in flight: a newer one replaces it
	void requestRecentGames(bool more);
	void cancelRecentGames();
	QList<QJsonObject> _recentGames; // LI-15
	bool           _recentGamesLoaded = false;
	bool           _moreRecentGames   = false;
	bool           _gameEndedMeanwhile = false; // since the first page was asked for: its answer may lack that game
	QString        _recentGamesError;
	QNetworkReply* _recentGamesReply = nullptr;
	void setBotRated(const QString& name, bool rated);
	QVariantList   _bots; // LI-39
	QString        _botsError;
	QNetworkReply* _botsReply = nullptr;
	void setOnlineNow(const QVariantMap& now);
	void setSiteTheme(const QString& theme);
	void dropSiteReply(QNetworkReply*& reply); // its answer is not wanted any more
	QVariantMap    _onlineNow; // LI-41
	QNetworkReply* _onlineNowReply = nullptr;
	QNetworkReply* _tvReply = nullptr;
	QString        _siteTheme;
	QNetworkReply* _siteThemeReply = nullptr;
	bool           _offline = false;
	bool           _chatAllowed = false; // LI-29: not known yet is no
	// LI-09: the real-time seek.
	QVariantMap    _seek;                       // seekState()
	QNetworkReply* _seekReply = nullptr;        // POST /api/board/seek, open while the seek waits
	QSet<QString>  _seekGamesBefore;            // Your games when it began: not its game
	QVariantMap    _pairedSeek;                 // LI-40: the seek _seekGameId's game was paired with
	QString        _seekGameId;                 // LI-16: the game the last seek was paired with (its gameFull: fromSeek)
	bool           _seekClosedByLichess = false; // its request ended on Lichess's side: the fallback runs
	bool           _seekConnectionLost = false; // ended by the network, not Lichess: the fallback's message
	QNetworkReply* _seekPollReply = nullptr;    // the fallback's quiet GET /api/account/playing
	QTimer         _seekWaitedTick;             // seekWaitedSec while seeking
	int            _seekWaitedSec = 0;
	bool           _seekWaitedFixed = false;    // fixSeekWaited: screenshot scenes
	QTimer         _seekFallback;               // the fallback's end: no game came
	QTimer         _seekPoll;                   // the fallback's next look at Your games
	// LI-40: who else is waiting.
	QVariantList   _seekNearby;
	QString        _seekOwnId;                  // our seek's id there, once it has said it
	QString        _seekNearAction;             // seekNearAction()
	bool           _seekTakesAnyGame = false;   // a join or widening was sent: its game's speed and rating may be others
	QNetworkReply* _seekNearReply = nullptr;    // GET /x/seek/near
	QNetworkReply* _seekActionReply = nullptr;  // the join or widening
	QTimer         _seekNearTimer;
	int            _seekNearFirstMs = 10000;
	int            _seekNearAgainMs = 3000;     // the server's limit: not more often
};
