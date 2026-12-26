#include "stdafx.h"
#include "OnlineClient.h"

#include <QDateTime>
#include <QEventLoop>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>
#include <QRegularExpression>
#include <algorithm>

#include <utility>

#ifdef WIN32
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib, "Crypt32.lib")
#endif

OnlineClient::OnlineClient(std::shared_ptr<OnlineServer> server, QObject* parent)
    : QObject(parent)
    , _server(std::move(server))
    , _baseUrl(_server->apiUrl())
    , _assetBaseUrl(_server->assetUrl())
{
    _nam.setTransferTimeout(RequestTimeoutMs); // LI-12: Qt has none: a silent server would be waited for forever
    // Prevent Qt from intercepting 401 responses and overriding our Bearer token.
    connect(&_nam, &QNetworkAccessManager::authenticationRequired,
            this, [this](QNetworkReply* reply, QAuthenticator*) { checkAuthExpired(reply, true); reply->abort(); });
    connect(&_nam, &QNetworkAccessManager::finished,
            this, [this](QNetworkReply* reply) {
                logRequestId(reply);
                checkAuthExpired(reply, false);
            });

    _gameStream = new OnlineStream(_nam, QStringLiteral("stream"), this);
    _gameStream->setNoAnswerMessage(noAnswerMessage());
    connect(_gameStream, &OnlineStream::line, this, [this](const QByteArray& line) { handleGameStreamLine(line); });
    connect(_gameStream, &OnlineStream::connectionChanged, this, &OnlineClient::gameConnectionChanged);
    connect(_gameStream, &OnlineStream::stopped, this, &OnlineClient::gameStreamRefused);
    connect(_gameStream, &OnlineStream::ended, this, &OnlineClient::gameStreamEnded);

    _eventStream = new OnlineStream(_nam, QStringLiteral("event stream"), this);
    _eventStream->setNoAnswerMessage(noAnswerMessage());
    connect(_eventStream, &OnlineStream::line, this, [this](const QByteArray& line) {
        if (_eventStreamFresh) { // Lichess first sends all current challenges and games
            _eventStreamFresh = false;
            _eventStream->connected();
            _challengesResent.clear();
            _challengesSettle.start();
        }
        handleEventStreamLine(line);
    });
    connect(_eventStream, &OnlineStream::connectionChanged, this, [this](bool connected) {
        if (!connected)
            _eventStreamFresh = true;
    });
    // A 401 also reaches checkAuthExpired: the link expires, the token goes, and with it the stream.
    // Any other "no" (429: too many requests or streams) is tried again after a minute, as Lichess
    // asks after a 429.
    connect(_eventStream, &OnlineStream::stopped, this, [this](bool authExpired, int status) {
        qDebug() << "OnlineClient: event stream refused | HTTP" << status << "| sign-in expired:" << authExpired;
        if (!authExpired)
            _eventStreamRetry.start();
    });
    _eventStreamRetry.setSingleShot(true);
    _eventStreamRetry.setInterval(60000);
    connect(&_eventStreamRetry, &QTimer::timeout, this, &OnlineClient::startEventStream);
    _challengesSettle.setSingleShot(true);
    _challengesSettle.setInterval(3000);
    connect(&_challengesSettle, &QTimer::timeout, this, &OnlineClient::dropChallengesNotResent);
    _ongoingRefresh.setSingleShot(true);
    _ongoingRefresh.setInterval(500);
    connect(&_ongoingRefresh, &QTimer::timeout, this, &OnlineClient::refreshOngoingGames);

    // LI-09: Lichess closed the seek's request and no game came: it expired (or the game was missed
    // for longer than the fallback looks).
    _seekFallback.setSingleShot(true);
    _seekFallback.setInterval(5000);
    connect(&_seekFallback, &QTimer::timeout, this, [this]() {
        if (!seeking())
            return;
        qDebug() << "OnlineClient: the seek ended without a game";
        // The network dropped the request (not Lichess's clean end): the seek is gone with it.
        const QString message = _seekConnectionLost
            ? QStringLiteral("The connection to %1 was lost, and the seek with it. Try again.").arg(_server->name())
            : QStringLiteral("No opponent was found: %1 ended the seek.").arg(_server->name());
        endSeek(true);
        emit seekFailed(message);
    });
    _moveRetry.setSingleShot(true);
    _moveRetry.setTimerType(Qt::PreciseTimer); // not before the server's time
    connect(&_moveRetry, &QTimer::timeout, this, &OnlineClient::sendMoveAgain);
    _seekPoll.setSingleShot(true);
    _seekPoll.setInterval(1500);
    connect(&_seekPoll, &QTimer::timeout, this, &OnlineClient::pollSeekGame);
    _seekNearTimer.setSingleShot(true);
    _seekNearTimer.setTimerType(Qt::PreciseTimer); // not sooner than the server allows
    connect(&_seekNearTimer, &QTimer::timeout, this, &OnlineClient::askSeekNearby);
    _seekWaitedTick.setInterval(250); // seekWaitedChanged only when the second changes
    connect(&_seekWaitedTick, &QTimer::timeout, this, &OnlineClient::updateSeekWaited);
}

OnlineClient::~OnlineClient()
{
    endSeek(false); // closing the app drops the seek on Lichess
}

void OnlineClient::setSeekTiming(int fallbackMs, int pollMs)
{
    _seekFallback.setInterval(fallbackMs);
    _seekPoll.setInterval(pollMs);
}

void OnlineClient::setStreamTiming(int silenceMs, int firstRetryMs, int moveTimeoutMs, int settleMs,
                                    int refusedRetryMs)
{
    _gameStream->setTiming(silenceMs, firstRetryMs);
    _eventStream->setTiming(silenceMs, firstRetryMs);
    _moveTimeoutMs = moveTimeoutMs;
    _challengesSettle.setInterval(settleMs);
    _eventStreamRetry.setInterval(refusedRetryMs);
}

// Any call made with our token that Lichess answers with 401: the token was revoked or expired.
// validateToken() sends a different token, so it doesn't count.
// Both authenticationRequired and finished may see the same 401: reported once per reply.
void OnlineClient::checkAuthExpired(QNetworkReply* reply, bool unauthorized)
{
    if (_token.isEmpty() || reply->property("authExpiredReported").toBool()
        || reply->request().rawHeader("Authorization") != ("Bearer " + _token).toUtf8())
        return;
    if (unauthorized || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 401) {
        reply->setProperty("authExpiredReported", true);
        qDebug() << "OnlineClient: 401 for" << reply->url().path() << "- the token is no longer valid";
        emit authExpired();
    }
}

void OnlineClient::refreshAccount()
{
    if (_token.isEmpty() || _offline) return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/api/account")));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return; // a 401 is reported by checkAuthExpired
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) return;
        const QString username = doc.object().value(QStringLiteral("username")).toString();
        if (!username.isEmpty())
            emit accountFetched(username, parseRatings(doc.object()), doc.object().value(QStringLiteral("kid")).toBool());
    });
}

QVariantMap OnlineClient::parseRatings(const QJsonObject& account)
{
    QVariantMap ratings;
    const QJsonObject perfs = account.value(QStringLiteral("perfs")).toObject();
    for (const char* pool : { "bullet", "blitz", "rapid", "classical", "correspondence", "chess960" }) {
        const QJsonObject perf = perfs.value(QLatin1String(pool)).toObject();
        if (!perf.contains(QStringLiteral("rating")))
            continue;
        ratings.insert(QLatin1String(pool), QVariantMap{
            { QStringLiteral("rating"), perf.value(QStringLiteral("rating")).toInt() },
            { QStringLiteral("games"),  perf.value(QStringLiteral("games")).toInt() },
            { QStringLiteral("prov"),   perf.value(QStringLiteral("prov")).toBool() }, // provisional: few games
        });
    }
    return ratings;
}

// static
QString OnlineClient::variantName(const QString& variant)
{
    static const QHash<QString, QString> names{
        { QStringLiteral("standard"),      QStringLiteral("Standard") },
        { QStringLiteral("chess960"),      QStringLiteral("Chess960") },
        { QStringLiteral("crazyhouse"),    QStringLiteral("Crazyhouse") },
        { QStringLiteral("antichess"),     QStringLiteral("Antichess") },
        { QStringLiteral("atomic"),        QStringLiteral("Atomic") },
        { QStringLiteral("horde"),         QStringLiteral("Horde") },
        { QStringLiteral("kingOfTheHill"), QStringLiteral("King of the Hill") },
        { QStringLiteral("racingKings"),   QStringLiteral("Racing Kings") },
        { QStringLiteral("threeCheck"),    QStringLiteral("Three-check") },
        { QStringLiteral("fromPosition"),  QStringLiteral("From position") },
    };
    const auto it = names.constFind(variant);
    if (it != names.constEnd())
        return *it;
    return variant.isEmpty() ? QStringLiteral("Standard") : variant.left(1).toUpper() + variant.mid(1);
}

// static
QString OnlineClient::variantOf(const QJsonObject& gameFull)
{
    // "variant" is { "key": "chess960", ... }; a plain string is accepted too.
    const QJsonValue value = gameFull.value(QStringLiteral("variant"));
    const QString key = value.isObject() ? value.toObject().value(QStringLiteral("key")).toString() : value.toString();
    return key.isEmpty() ? QStringLiteral("standard") : key;
}

// static
QString OnlineClient::startFenOf(const QJsonObject& gameFull)
{
    const QString fen = gameFull.value(QStringLiteral("initialFen")).toString();
    return fen == QLatin1String("startpos") ? QString() : fen;
}

void OnlineClient::setToken(const QString& decryptedToken)
{
    const bool changed = _token != decryptedToken;
    _token = decryptedToken;
    qDebug() << "OnlineClient: token" << (_token.isEmpty() ? "cleared" : QString("set(%1 chars)").arg(_token.size()));
    emit canRematchChanged();
    if (changed) {
        endSeek(true);       // the seek was the other account's (LI-09)
        dropSiteReply(_siteThemeReply); // LI-41: asked again for a new token
        setSiteTheme({});
        setOngoingGames({}); // another account (or none): its games are not ours
        _ongoingGamesLoaded = false; // and this account's haven't come yet
        cancelRecentGames();
        _recentGames.clear();
        _moreRecentGames = false;
        _recentGamesLoaded = false; // all of it before the signal: QML asks again when it sees false
        _recentGamesError.clear();
        emit recentGamesChanged();
        _eventStream->close(); // its events too; main.cpp opens it again for a new token
        _eventStreamRetry.stop();
        _challengesSettle.stop();
        if (!_incomingChallenges.isEmpty()) {
            _incomingChallenges.clear();
            emit incomingChallengesChanged();
        }
    }
}

void OnlineClient::setServer(std::shared_ptr<OnlineServer> server)
{
    if (!server || server == _server)
        return;
    stopStream();
    setToken({});
    _username.clear();
    _lastGame = RematchInfo();
    _seekGameId.clear();
    // The old server lives until the event loop runs again: QML bound to it moves to the new one first (serverChanged).
    QTimer::singleShot(0, this, [old = std::exchange(_server, std::move(server))]() {});
    _baseUrl = _server->apiUrl();
    _assetBaseUrl = _server->assetUrl();
    if (auto* old = std::exchange(_botsReply, nullptr)) // before abort(): its finished handler runs inside abort()
        old->abort();
    _bots.clear(); // the other address's
    _botsError.clear();
    emit botsChanged();
    dropSiteReply(_onlineNowReply);
    setOnlineNow({});
    if (_tvReply) {
        dropSiteReply(_tvReply);
        emit tvLoadingChanged();
    }
    _gameStream->setNoAnswerMessage(noAnswerMessage());
    _eventStream->setNoAnswerMessage(noAnswerMessage());
    qDebug() << "OnlineClient:" << _server->id() << "at" << _baseUrl;
    emit canRematchChanged();
    emit serverChanged();
}

void OnlineClient::cancelOngoingGamesRefresh()
{
    if (_ongoingGamesReply) {
        auto* old = _ongoingGamesReply;
        _ongoingGamesReply = nullptr; // before abort(): its finished handler runs inside abort()
        old->abort();
    }
}

void OnlineClient::refreshOngoingGames()
{
    if (_token.isEmpty() || _offline) return;
    cancelOngoingGamesRefresh();
    _ongoingGamesLoading = true;
    _ongoingGamesError.clear();
    emit ongoingGamesChanged();

    auto* reply = _nam.get(makeRequest(QStringLiteral("/api/account/playing?nb=50")));
    _ongoingGamesReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _ongoingGamesReply)
            return; // replaced by a newer refresh, or the account changed
        _ongoingGamesReply = nullptr;
        _ongoingGamesLoading = false;

        const QByteArray raw = reply->readAll();
        const auto doc = QJsonDocument::fromJson(raw);
        if (reply->error() != QNetworkReply::NoError || !doc.isObject()) {
            // The list is kept. A 401 (the handler for Lichess's auth challenge aborts the reply,
            // hence "canceled") is reported by checkAuthExpired: the profile's token is then
            // dropped, which clears the list (setToken).
            const bool unauthorized = reply->property("authExpiredReported").toBool()
                || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 401;
            _ongoingGamesError = unauthorized ? signInExpiredMessage()
                : reply->error() != QNetworkReply::NoError ? errorMessage(raw, reply)
                : QStringLiteral("Invalid response");
            qDebug() << "OnlineClient: ongoing games failed:" << _ongoingGamesError;
        } else {
            _ongoingGames = parseOngoingGames(doc.object());
            _ongoingGamesLoaded = true;
            _ongoingGamesError.clear();
            qDebug() << "OnlineClient: ongoing games:" << _ongoingGames.size();
            for (const auto& game : _ongoingGames) {
                const auto row = game.toMap();
                qDebug() << "  " << row.value("gameId").toString() << row.value("speed").toString()
                         << row.value("source").toString() << row.value("variant").toString()
                         << "vs" << row.value("opponentName").toString()
                         << (row.value("isMyTurn").toBool() ? "my turn" : "their turn")
                         << row.value("timeLeftText").toString()
                         << (row.value("canPlayHere").toBool() ? "" : "(not playable here)");
            }
        }
        emit ongoingGamesChanged();
    });
}

void OnlineClient::setOngoingGames(const QVariantList& games)
{
    cancelOngoingGamesRefresh(); // its answer would replace these
    _ongoingGames = games;
    _ongoingGamesLoading = false;
    _ongoingGamesLoaded = true;
    _ongoingGamesError.clear();
    emit ongoingGamesChanged();
}

void OnlineClient::cancelRecentGames()
{
    if (auto* old = std::exchange(_recentGamesReply, nullptr)) // before abort(): its finished handler runs inside abort()
        old->abort();
}

void OnlineClient::setRecentGames(const QList<QJsonObject>& games, bool more)
{
    cancelRecentGames();
    _recentGames = games;
    _moreRecentGames = more;
    _recentGamesLoaded = true;
    _recentGamesError.clear();
    emit recentGamesChanged();
}

void OnlineClient::loadRecentGames()
{
    requestRecentGames(false);
}

void OnlineClient::loadMoreRecentGames()
{
    if (_moreRecentGames && !_recentGamesReply)
        requestRecentGames(true);
}

void OnlineClient::requestRecentGames(bool more)
{
    if (_token.isEmpty() || _username.isEmpty() || _offline)
        return;
    cancelRecentGames();
    _recentGamesError.clear();
    if (!more)
        _gameEndedMeanwhile = false;

    QString path = QStringLiteral("/api/games/user/%1?max=%2&finished=true&moves=true&tags=false&lastFen=true")
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(_username))).arg(RecentGamesPage);
    if (more && !_recentGames.isEmpty())
        path += QStringLiteral("&until=%1").arg(_recentGames.last().value(QStringLiteral("createdAt")).toInteger() - 1);
    QNetworkRequest req = makeRequest(path);
    req.setRawHeader("Accept", "application/x-ndjson");
    auto* reply = _nam.get(req);
    _recentGamesReply = reply;
    emit recentGamesChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply, more]() {
        reply->deleteLater();
        if (reply != _recentGamesReply)
            return; // replaced by a newer one, or the account changed
        _recentGamesReply = nullptr;

        const QByteArray raw = reply->readAll();
        QList<QJsonObject> page;
        bool valid = true;
        for (const QByteArray& line : raw.split('\n')) {
            if (line.trimmed().isEmpty())
                continue;
            const auto game = QJsonDocument::fromJson(line);
            if (game.isObject() && game.object().contains(QStringLiteral("createdAt")))
                page.append(game.object());
            else
                valid = false;
        }
        if (reply->error() != QNetworkReply::NoError || (!valid && page.isEmpty())) {
            // The list is kept. A 401 is reported by checkAuthExpired, as for the ongoing games.
            const bool unauthorized = reply->property("authExpiredReported").toBool()
                || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 401;
            _recentGamesError = unauthorized ? signInExpiredMessage()
                : reply->error() != QNetworkReply::NoError ? errorMessage(raw, reply)
                : QStringLiteral("Invalid response");
            qDebug() << "OnlineClient: recent games failed:" << _recentGamesError;
        } else {
            _recentGames = more ? _recentGames + page : page;
            _moreRecentGames = page.size() == RecentGamesPage; // a full page: there may be older ones
            if (!more) // the older ones don't make a list whole that lacks the newest
                _recentGamesLoaded = !_gameEndedMeanwhile;
            qDebug() << "OnlineClient: recent games:" << page.size() << "of" << _recentGames.size();
        }
        emit recentGamesChanged();
    });
}

// static
QVariantList OnlineClient::parseBots(const QJsonObject& answer)
{
    QVariantList bots;
    for (const QJsonValue& value : answer.value(QStringLiteral("bots")).toArray()) {
        const QJsonObject bot = value.toObject();
        const QString name = bot.value(QStringLiteral("name")).toString();
        if (!name.isEmpty())
            bots.append(QVariantMap{ { QStringLiteral("name"), name },
                                     { QStringLiteral("level"), bot.value(QStringLiteral("botLevel")).toInt() },
                                     { QStringLiteral("playing"), bot.value(QStringLiteral("playing")).toBool() },
                                     { QStringLiteral("rated"), false } });
    }
    return bots;
}

void OnlineClient::loadBots()
{
    if (_offline || _botsReply || !_server->traits().bots())
        return;
    _botsError.clear();
    auto* reply = _nam.get(makeRequest(QStringLiteral("/x/bots")));
    _botsReply = reply;
    emit botsChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _botsReply)
            return; // another server now
        _botsReply = nullptr;
        const QByteArray raw = reply->readAll();
        const auto doc = QJsonDocument::fromJson(raw);
        if (reply->error() != QNetworkReply::NoError || !doc.object().value(QStringLiteral("bots")).isArray()) {
            _botsError = reply->error() != QNetworkReply::NoError ? errorMessage(raw, reply)
                                                                  : QStringLiteral("Invalid response");
            qDebug() << "OnlineClient: bots failed:" << _botsError;
        } else {
            QStringList rated; // what askBotRated() has found out stays
            for (const QVariant& bot : std::as_const(_bots))
                if (bot.toMap().value(QStringLiteral("rated")).toBool())
                    rated.append(bot.toMap().value(QStringLiteral("name")).toString());
            _bots = parseBots(doc.object());
            for (const QString& name : std::as_const(rated))
                setBotRated(name, true);
            qDebug() << "OnlineClient: bots:" << _bots.size();
        }
        emit botsChanged();
    });
}

void OnlineClient::setBotRated(const QString& name, bool rated)
{
    for (QVariant& row : _bots) {
        QVariantMap bot = row.toMap();
        if (bot.value(QStringLiteral("name")).toString() == name) {
            bot.insert(QStringLiteral("rated"), rated);
            row = bot;
        }
    }
}

void OnlineClient::askBotRated(const QString& name)
{
    if (_offline || !_server->traits().bots() || !isUsername(name)) // it goes into the URL
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/api/user/") + QString::fromLatin1(QUrl::toPercentEncoding(name))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, name, server = _server.get()]() {
        reply->deleteLater();
        if (server != _server.get())
            return;
        setBotRated(name, reply->error() == QNetworkReply::NoError
                    && QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("botRated")).toBool());
        emit botsChanged();
    });
}

void OnlineClient::dropSiteReply(QNetworkReply*& reply)
{
    if (auto* old = std::exchange(reply, nullptr)) // before abort(): its finished handler runs inside abort()
        old->abort();
}

void OnlineClient::setOnlineNow(const QVariantMap& now)
{
    if (_onlineNow == now)
        return;
    _onlineNow = now;
    emit onlineNowChanged();
}

void OnlineClient::loadOnlineNow()
{
    if (_offline || _onlineNowReply || !_server->traits().tv())
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/x/online")));
    _onlineNowReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _onlineNowReply)
            return; // another server now
        _onlineNowReply = nullptr;
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonObject online = answer.value(QStringLiteral("online")).toObject();
        if (reply->error() != QNetworkReply::NoError || !online.value(QStringLiteral("people")).isDouble()) {
            qDebug() << "OnlineClient: who is online failed:" << reply->error();
            return setOnlineNow({}); // old numbers would be wrong ones
        }
        setOnlineNow({ { QStringLiteral("people"), online.value(QStringLiteral("people")).toInt() },
                       { QStringLiteral("bots"), online.value(QStringLiteral("bots")).toInt() },
                       { QStringLiteral("games"), answer.value(QStringLiteral("games")).toInt() } });
    });
}

void OnlineClient::askTvGame()
{
    if (_offline || _tvReply || !_server->traits().tv())
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/x/tv")));
    _tvReply = reply;
    emit tvLoadingChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _tvReply)
            return; // another server now
        _tvReply = nullptr;
        emit tvLoadingChanged();
        const QByteArray raw = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString message = errorMessage(raw, reply);
            qDebug() << "OnlineClient: tv failed:" << message;
            emit tvFailed(message);
            return;
        }
        const QString id = QJsonDocument::fromJson(raw).object().value(QStringLiteral("featured")).toObject()
                               .value(QStringLiteral("id")).toString();
        static const QRegularExpression idShape(QStringLiteral("^[A-Za-z0-9_-]+$")); // it goes into a link
        if (idShape.match(id).hasMatch())
            emit tvGameFound(_server->gameUrl(id) + QStringLiteral("?tv"));
        else
            emit tvFailed(QStringLiteral("No game is being played there now."));
    });
}

void OnlineClient::setSiteTheme(const QString& theme)
{
    if (_siteTheme == theme)
        return;
    _siteTheme = theme;
    emit siteThemeChanged();
}

void OnlineClient::loadSiteTheme()
{
    if (_offline || _siteThemeReply || _token.isEmpty() || !_server->traits().siteTheme())
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/x/theme")));
    _siteThemeReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _siteThemeReply)
            return; // another account or server now
        _siteThemeReply = nullptr;
        const QString theme = reply->error() != QNetworkReply::NoError ? QString()
            : QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("theme")).toString();
        qDebug() << "OnlineClient: the site's theme:" << (theme.isEmpty() ? QStringLiteral("no answer") : theme);
        if (!theme.isEmpty()) // no answer: the look it had stays
            setSiteTheme(theme);
    });
}

bool OnlineClient::isOngoingGame(const QString& gameId) const
{
    return std::any_of(_ongoingGames.cbegin(), _ongoingGames.cend(), [&](const QVariant& game) {
        return game.toMap().value(QStringLiteral("gameId")).toString() == gameId;
    });
}

// Like "Join a game", it replaces whatever stream or challenge wait is running: it is offered only
// outside a game (the Online page).
void OnlineClient::rejoinGame(const QString& gameId)
{
    if (gameId.isEmpty())
        return;
    qDebug() << "OnlineClient: rejoin" << gameId;
    // Stops whatever ran, an earlier rejoin too. Not the seek (LI-09): it ends once this game is
    // there (gameStarted), so a rejoin that fails leaves it waiting.
    openGameStream(gameId);
    setRejoiningGameId(gameId);
}

void OnlineClient::setAcceptingId(const QString& challengeId)
{
    if (_acceptingId == challengeId)
        return;
    const QString previous = _acceptingId;
    const bool started = _acceptedGameStarted;
    _acceptingId = challengeId;
    _acceptedGameStarted = false;
    if (started)
        removeIncomingChallenge(previous); // its game began: the challenge is gone on Lichess
    emit acceptingChanged();
}

void OnlineClient::setRejoiningGameId(const QString& gameId)
{
    if (_rejoiningGameId == gameId)
        return;
    _rejoiningGameId = gameId;
    emit rejoiningChanged();
}

// static
// Rounded down, like a clock, but never by more than about half: hours up to two days, seconds up to
// two minutes ("47 h", not "1 day"; "119 s", not "1 min").
QString OnlineClient::timeLeftText(int seconds)
{
    if (seconds < 0)
        return {};
    if (seconds < 120)
        return QStringLiteral("%1 s").arg(seconds);
    if (seconds < 2 * 3600)
        return QStringLiteral("%1 min").arg(seconds / 60);
    if (seconds < 2 * 86400)
        return QStringLiteral("%1 h").arg(seconds / 3600);
    return QStringLiteral("%1 days").arg(seconds / 86400);
}

QVariantList OnlineClient::parseOngoingGames(const QJsonObject& playing) const
{
    QVariantList games;
    for (const auto& item : playing.value(QStringLiteral("nowPlaying")).toArray()) {
        const QJsonObject game = item.toObject();
        const QString gameId = game.value(QStringLiteral("gameId")).toString();
        if (gameId.isEmpty())
            continue;

        const QJsonObject opponent = game.value(QStringLiteral("opponent")).toObject();
        const bool isAi = opponent.contains(QStringLiteral("ai"));
        QString opponentName = opponent.value(QStringLiteral("username")).toString();
        if (isAi)
            opponentName = QStringLiteral("%1 AI level %2").arg(_server->name()).arg(opponent.value(QStringLiteral("ai")).toInt());
        else if (opponentName.isEmpty())
            opponentName = QStringLiteral("Anonymous");

        const QString variant = variantOf(game);

        const QJsonValue secondsValue = game.value(QStringLiteral("secondsLeft"));
        const int secondsLeft = secondsValue.isDouble() ? secondsValue.toInt() : -1; // none: no clock
        const QString speed  = game.value(QStringLiteral("speed")).toString();
        const QString source = game.value(QStringLiteral("source")).toString();

        games.append(QVariantMap{
            { QStringLiteral("gameId"),         gameId },
            { QStringLiteral("color"),          game.value(QStringLiteral("color")).toString() },
            { QStringLiteral("opponentName"),   opponentName },
            { QStringLiteral("opponentRating"), opponent.value(QStringLiteral("rating")).toInt() }, // 0: none
            { QStringLiteral("opponentIsAi"),   isAi },
            { QStringLiteral("isMyTurn"),       game.value(QStringLiteral("isMyTurn")).toBool() },
            { QStringLiteral("secondsLeft"),    secondsLeft },
            { QStringLiteral("timeLeftText"),   timeLeftText(secondsLeft) },
            { QStringLiteral("speed"),          speed },
            { QStringLiteral("source"),         source },
            { QStringLiteral("variant"),        variant },
            { QStringLiteral("variantName"),    variantName(variant) },
            { QStringLiteral("canPlayHere"),    _server->canPlay(speed, source, variant) },
            { QStringLiteral("lastMove"),       game.value(QStringLiteral("lastMove")).toString() },
            { QStringLiteral("fen"),            game.value(QStringLiteral("fen")).toString() },
            { QStringLiteral("rated"),          game.value(QStringLiteral("rated")).toBool() },
            { QStringLiteral("hasMoved"),       game.value(QStringLiteral("hasMoved")).toBool() }, // the player's
        });
    }
    return games;
}

void OnlineClient::setUsername(const QString& username)
{
    _username = username.toLower(); // Lichess IDs are always lowercase
}

QNetworkRequest OnlineClient::makeRequest(const QString& path) const
{
    qDebug() << "OnlineClient: >>" << path
             << "| token:" << (_token.isEmpty() ? "MISSING" : QString("set(%1 chars)").arg(_token.size()));
    QNetworkRequest req(QUrl(_baseUrl + path));
    if (!_token.isEmpty())
        req.setRawHeader("Authorization", ("Bearer " + _token).toUtf8());
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    return req;
}

void OnlineClient::validateToken(const QString& token)
{
    QNetworkRequest req(QUrl(_baseUrl + "/api/account"));
    req.setRawHeader("Authorization", ("Bearer " + token).toUtf8());
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

    auto* reply = _nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, token]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit tokenValidated(false, {});
            return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        if (doc.isNull() || !doc.isObject()) {
            emit tokenValidated(false, {});
            return;
        }
        const QString username = doc.object().value(QStringLiteral("username")).toString();
        emit tokenValidated(!username.isEmpty(), username);
    });
}

// static
bool OnlineClient::timedOut(const QNetworkReply* reply)
{
    const auto error = reply->error();
    return (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError)
        && !reply->property("authExpiredReported").toBool()
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 401;
}

// static
void OnlineClient::logRequestId(const QNetworkReply* reply)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray id = reply->rawHeader("X-Request-Id");
    if (status >= 400 && !id.isEmpty())
        qDebug().noquote() << "OnlineClient:" << reply->url().path() << "failed | HTTP" << status
                           << "| X-Request-Id:" << QString::fromLatin1(id.left(100));
}

// The Board API's error bodies are {"error":"..."}; fall back to Qt's message. A reply that timed out: Qt's
// says "Operation canceled", which reads as if we had stopped it.
QString OnlineClient::errorMessage(const QByteArray& body, const QNetworkReply* reply) const
{
    if (timedOut(reply))
        return noAnswerMessage();
    const auto doc = QJsonDocument::fromJson(body);
    const QJsonValue error = doc.isObject() ? doc.object().value(QStringLiteral("error")) : QJsonValue();
    QString apiError = error.toString();
    if (apiError.isEmpty() && error.isObject()) { // a refused form: {"error": {"text": ["Maximum length is 140"]}}
        for (const QJsonValue& field : error.toObject()) {
            const QJsonValue first = field.isArray() ? field.toArray().first() : field;
            if (!first.toString().isEmpty()) {
                apiError = first.toString();
                break;
            }
        }
    }
    return apiError.isEmpty() ? reply->errorString() : apiError;
}

// Real-time clock, correspondence days, or neither (unlimited).
static void addTimeControl(QUrlQuery& body, int limitSec, int incrementSec, int days)
{
    if (limitSec > 0 || incrementSec > 0) {
        body.addQueryItem(QStringLiteral("clock.limit"),     QString::number(limitSec));
        body.addQueryItem(QStringLiteral("clock.increment"), QString::number(incrementSec));
    }
    else if (days > 0) {
        body.addQueryItem(QStringLiteral("days"), QString::number(days));
    }
}

// LI-27: "rated", true only with a clock or days and without a position of our own (Lichess: a fen is casual only).
static void addRated(QUrlQuery& body, bool rated, int limitSec, int incrementSec, int days, const QString& startFen)
{
    const bool timed = limitSec > 0 || incrementSec > 0 || days > 0;
    body.addQueryItem(QStringLiteral("rated"), rated && timed && startFen.isEmpty() ? QStringLiteral("true")
                                                                                    : QStringLiteral("false"));
}

void OnlineClient::createOpenChallenge(int minutes, int increment, const QString& color, const QString& variant,
                                        int days, bool rated)
{
    createOpenChallengeSec(minutes * 60, minutes > 0 ? increment : 0, minutes > 0 ? 0 : days, color, variant, rated);
}

void OnlineClient::createOpenChallengeSec(int limitSec, int incrementSec, int days, const QString& color,
                                           const QString& variant, bool rated, const QString& startFen)
{
    if (limitSec > 0 || incrementSec > 0)
        cancelSeek(); // LI-09: one real-time game at a time; the challenge is the player's newer choice
    QUrlQuery body;
    addTimeControl(body, limitSec, incrementSec, days);
    addRated(body, rated, limitSec, incrementSec, days, startFen);
    // No "color" here: /api/challenge/open has none (Lichess answers "color":"random" and picks a
    // finalColor). Our side is taken when we accept it below.
    body.addQueryItem(QStringLiteral("variant"), variant);
    if (!startFen.isEmpty())
        body.addQueryItem(QStringLiteral("fen"), startFen); // a Chess960 rematch: the same position (casual only)

    if (_openChallengeReply) {
        auto* previous = _openChallengeReply;
        _openChallengeReply = nullptr;
        previous->abort();
    }
    auto* reply = _nam.post(makeRequest(QStringLiteral("/api/challenge/open")),
                            body.toString(QUrl::FullyEncoded).toUtf8());
    // Kept so stopStream() can drop a request still in flight (e.g. the user left the game).
    _openChallengeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, color]() {
        reply->deleteLater();
        if (reply != _openChallengeReply)
            return; // aborted by stopStream() or replaced
        _openChallengeReply = nullptr;

        const QByteArray raw = reply->readAll();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qDebug() << "OnlineClient: createOpenChallenge HTTP" << httpStatus << raw.left(500);

        if (reply->error() != QNetworkReply::NoError) {
            emit networkError(errorMessage(raw, reply));
            return;
        }

        const auto doc = QJsonDocument::fromJson(raw);
        if (doc.isNull() || !doc.isObject()) { emit networkError(QStringLiteral("Invalid response")); return; }

        const QJsonObject root = doc.object();

        // Lichess returns application-level errors as {"error":"..."} with HTTP 200
        const QString apiError = root.value(QStringLiteral("error")).toString();
        if (!apiError.isEmpty()) { emit networkError(apiError); return; }

        const QString gameId = root.value(QStringLiteral("id")).toString();
        if (gameId.isEmpty()) { emit networkError(QStringLiteral("No game ID in response")); return; }

        // All URL fields are at the root level of the response.
        // Give the friend the URL for their side:
        //   creator=white → friend plays black → urlBlack
        //   creator=black → friend plays white → urlWhite
        //   random        → base url (random assignment)
        QString joinUrl;
        if (color == QLatin1String("white"))
            joinUrl = root.value(QStringLiteral("urlBlack")).toString();
        else if (color == QLatin1String("black"))
            joinUrl = root.value(QStringLiteral("urlWhite")).toString();
        if (joinUrl.isEmpty())
            joinUrl = root.value(QStringLiteral("url")).toString();

        _currentGameId = gameId;
        emit challengeCreated(gameId, joinUrl);
        waitForGameStart(gameId, true, color);
    });
}

// challengeCanceled at once, not on Lichess's answer: the challenge is ours to drop, and whatever comes
// next must not find it still waiting (LI-17: the Online page, opened meanwhile, resumed the saved one).
void OnlineClient::cancelChallenge(const QString& challengeId)
{
    stopStream();
    auto* reply = _nam.post(
        makeRequest(QStringLiteral("/api/challenge/") + challengeId + QStringLiteral("/cancel")),
        QByteArray());
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    emit challengeCanceled();
}

void OnlineClient::withdrawChallengeOnQuit(int waitMs)
{
    // The request is open only while a challenge with a clock waits; once accepted, the game is on.
    if (_offline || !_directChallengeReply || !_directKeepAlive || _directChallengeId.isEmpty() || _directChallengeDone)
        return;
    const QString challengeId = _directChallengeId;
    stopStream();
    auto* reply = _nam.post(
        makeRequest(QStringLiteral("/api/challenge/") + challengeId + QStringLiteral("/cancel")),
        QByteArray());
    // The app's event loop has ended: this one sends the request.
    QEventLoop loop;
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(waitMs, &loop, &QEventLoop::quit);
    loop.exec(QEventLoop::ExcludeUserInputEvents);
    qDebug() << "OnlineClient: closing, challenge" << challengeId << "withdrawn:" << reply->isFinished()
             << "| error:" << reply->error();
    delete reply;
}

// The accept URL; for an open challenge "?color=" takes that side (only white or black are valid).
static QString acceptPath(const QString& challengeId, const QString& color)
{
    QString path = QStringLiteral("/api/challenge/") + challengeId + QStringLiteral("/accept");
    if (color == QLatin1String("white") || color == QLatin1String("black"))
        path += QStringLiteral("?color=") + color;
    return path;
}

bool OnlineClient::joinFromUrl(const QString& urlOrId)
{
    const QString gameId = gameIdFromUrl(urlOrId);
    if (gameId.isEmpty())
        return false;
    acceptChallenge(gameId, _server->colorFromUrl(urlOrId));
    return true;
}

void OnlineClient::resumeOpenChallenge(const QString& gameId, const QString& friendUrl)
{
    const QString friendColor = _server->colorFromUrl(friendUrl);
    const QString myColor = friendColor == QLatin1String("white") ? QStringLiteral("black")
                          : friendColor == QLatin1String("black") ? QStringLiteral("white")
                          : QString();
    waitForGameStart(gameId, true, myColor);
}

void OnlineClient::acceptChallenge(const QString& challengeId, const QString& color)
{
    cancelSeek(); // LI-09: one game at a time; before the POST, so no seek pairs meanwhile
    // BL-10: a challenge to the player stays listed until its game starts (gameStart removes it):
    // if Lichess refuses, it's still there to decline.
    const bool incoming = isIncomingChallenge(challengeId);
    if (_acceptReply) {
        auto* previous = _acceptReply;
        _acceptReply = nullptr;
        previous->abort();
    }
    setAcceptingId(challengeId); // replaces an earlier one
    auto* reply = _nam.post(makeRequest(acceptPath(challengeId, color)), QByteArray());
    // Kept so stopStream() can drop it (Back on the Online page before Lichess answered).
    _acceptReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, challengeId, incoming]() {
        reply->deleteLater();
        if (reply != _acceptReply)
            return; // stopped or replaced (stopStream() or the new accept took its state over): no game must start
        _acceptReply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        qDebug() << "OnlineClient: accept" << challengeId
                 << "| HTTP" << status << "| error:" << reply->error()
                 << "| body:" << body.left(200);
        // A 404 is fine for a link or an id: the game has started already (a rejoin), the stream
        // follows. Anything else that failed: Lichess's own reason (e.g. a challenge for someone else).
        const bool authExpired = reply->property("authExpiredReported").toBool() || status == 401;
        // A challenge to the player that is gone (canceled meanwhile) also answers 404: not a game.
        if (incoming && status == 404) {
            setAcceptingId({});
            removeIncomingChallenge(challengeId);
            emit challengeAcceptFailed(challengeId, QStringLiteral("the challenge is no longer there"));
            return;
        }
        if (authExpired || (reply->error() != QNetworkReply::NoError && status != 404)) {
            const QString message = authExpired ? signInExpiredMessage() : errorMessage(body, reply);
            setAcceptingId({});
            if (incoming)
                emit challengeAcceptFailed(challengeId, message);
            else
                emit networkError(message);
            return;
        }
        streamGame(challengeId);
    });
}

void OnlineClient::waitForGameStart(const QString& gameId, bool registerAsPlayer, const QString& myColor)
{
    _pollTimer.stop();
    _waitForGameId = gameId;

    // Must call accept to register the creator as a Board API player; without it
    // the board-game stream endpoint returns 404 even after the opponent joins.
    // It also picks our side: without a colour Lichess gives us its random finalColor.
    if (registerAsPlayer) {
        auto* reg = _nam.post(makeRequest(acceptPath(gameId, myColor)), QByteArray());
        connect(reg, &QNetworkReply::finished, this, [reg]() { reg->deleteLater(); });
    }

    startEventStream(); // open already while there is a token: the gameStart comes on it

    // The fallback, in case the gameStart is missed (e.g. the event stream is reconnecting).
    connect(&_pollTimer, &QTimer::timeout, this, &OnlineClient::checkGameReady,
            Qt::UniqueConnection);
    _pollTimer.start(3000);
}

void OnlineClient::startEventStream()
{
    if (_token.isEmpty() || _offline || _eventStream->isOpen())
        return;
    QNetworkRequest req = makeRequest(QStringLiteral("/api/stream/event"));
    req.setRawHeader("Accept", "application/x-ndjson");
    _eventStreamFresh = true;
    _eventStream->open(req);
    _eventStream->setReconnect(true); // from the start: there is no "game" to establish it
}

void OnlineClient::handleEventStreamLine(const QByteArray& line)
{
    if (line.isEmpty())
        return; // keep-alive
    const auto doc = QJsonDocument::fromJson(line);
    if (doc.isNull() || !doc.isObject())
        return;
    const QJsonObject obj  = doc.object();
    const QString     type = obj.value(QStringLiteral("type")).toString();

    if (type == QLatin1String("gameStart") || type == QLatin1String("gameFinish")) {
        const QJsonObject game = obj.value(QStringLiteral("game")).toObject();
        const QString gameId = game.contains(QStringLiteral("gameId"))
            ? game.value(QStringLiteral("gameId")).toString() : game.value(QStringLiteral("id")).toString();
        qDebug() << "OnlineClient: event stream" << type << gameId << "| waiting for:" << _waitForGameId;
        if (type == QLatin1String("gameFinish")) { // LI-15: the list lacks this one now, maybe the answer under way too
            _gameEndedMeanwhile = true;
            if (std::exchange(_recentGamesLoaded, false))
                emit recentGamesChanged();
        }
        if (type == QLatin1String("gameStart")) {
            // An accepted challenge's game has its id. The one being accepted stays listed until its
            // game is on the board (its Accept shows "Accepting…"; BL-16): setAcceptingId removes it.
            if (gameId == _acceptingId)
                _acceptedGameStarted = true;
            else
                removeIncomingChallenge(gameId);
            if (!_waitForGameId.isEmpty() && gameId == _waitForGameId) {
                onGameStartDetected(gameId);
                return;
            }
            if (seeking()) {
                qDebug() << "OnlineClient: gameStart while seeking:" << line; // what a seek's game carries (LI-09)
                if (isSeekGame(game)) {
                    startSeekGame(gameId);
                    return;
                }
            }
        }
        // A game started or ended elsewhere: Your games (LI-04). Not a gameStart of a game already listed:
        // Lichess sends one for every game going on when the stream opens, and the list has them (BL-24).
        const bool known = type == QLatin1String("gameStart") && isOngoingGame(gameId);
        if (gameId != _currentGameId && gameId != _acceptingId && !known)
            _ongoingRefresh.start();
        return;
    }

    const QJsonObject challenge = obj.value(QStringLiteral("challenge")).toObject();
    if (type == QLatin1String("challenge")) {
        handleRematchOffer(type, challenge);
        addIncomingChallenge(obj);
    } else if (type == QLatin1String("challengeCanceled") || type == QLatin1String("challengeDeclined")) {
        if (type == QLatin1String("challengeCanceled"))
            handleRematchOffer(type, challenge);
        const QString id = challenge.value(QStringLiteral("id")).toString();
        removeIncomingChallenge(id);
        // LI-37: ours without a clock has no open request to end with "done": only this says it is over.
        if (!_directKeepAlive && !id.isEmpty() && id == _directChallengeId)
            directChallengeRefused(type == QLatin1String("challengeDeclined"));
    }
}

// Only challenges to us: the stream shows ours too (direction "out"; the flows that sent them track them).
void OnlineClient::addIncomingChallenge(const QJsonObject& challengeEvent)
{
    const QJsonObject challenge = challengeEvent.value(QStringLiteral("challenge")).toObject();
    const QString direction = challenge.value(QStringLiteral("direction")).toString();
    const QString challengerId = challenge.value(QStringLiteral("challenger")).toObject()
                                     .value(QStringLiteral("id")).toString();
    const QString destId = challenge.value(QStringLiteral("destUser")).toObject()
                               .value(QStringLiteral("id")).toString();
    const bool incoming = direction == QLatin1String("in")
        || (direction.isEmpty() && !_username.isEmpty() && destId == _username);
    if (!incoming || (!_username.isEmpty() && challengerId == _username))
        return;
    const QVariantMap row = parseChallenge(challengeEvent);
    const QString id = row.value(QStringLiteral("id")).toString();
    if (id.isEmpty())
        return;
    _challengesResent.insert(id);
    for (auto& existing : _incomingChallenges) {
        if (existing.toMap().value(QStringLiteral("id")).toString() == id) {
            if (existing.toMap() != row) { // resent after a reconnect, usually unchanged: not a new one
                existing = row;
                emit incomingChallengesChanged();
            }
            return;
        }
    }
    qDebug() << "OnlineClient: challenge from" << row.value(QStringLiteral("challengerName")).toString()
             << row.value(QStringLiteral("timeControlText")).toString() << "|" << id;
    _incomingChallenges.append(row);
    emit incomingChallengesChanged();
    if (id != _rematchOfferId) // the finished game's rematch bar is its notice
        emit challengeReceived(id);
}

bool OnlineClient::isIncomingChallenge(const QString& challengeId) const
{
    return std::any_of(_incomingChallenges.begin(), _incomingChallenges.end(), [&](const QVariant& row) {
        return row.toMap().value(QStringLiteral("id")).toString() == challengeId;
    });
}

void OnlineClient::setRematchOfferId(const QString& id)
{
    if (_rematchOfferId == id)
        return;
    _rematchOfferId = id;
    emit rematchOfferIdChanged();
}

void OnlineClient::removeIncomingChallenge(const QString& challengeId)
{
    for (int i = 0; i < _incomingChallenges.size(); ++i) {
        if (_incomingChallenges[i].toMap().value(QStringLiteral("id")).toString() == challengeId) {
            _incomingChallenges.removeAt(i);
            emit incomingChallengesChanged();
            return;
        }
    }
}

// Lichess sends all current challenges when the stream opens: one canceled while we were away
// isn't among them, and its challengeCanceled was missed.
void OnlineClient::dropChallengesNotResent()
{
    QVariantList kept;
    for (const auto& row : _incomingChallenges)
        if (_challengesResent.contains(row.toMap().value(QStringLiteral("id")).toString()))
            kept.append(row);
    if (kept.size() == _incomingChallenges.size())
        return;
    qDebug() << "OnlineClient:" << _incomingChallenges.size() - kept.size() << "challenges gone while away";
    _incomingChallenges = kept;
    emit incomingChallengesChanged();
}

QVariantMap OnlineClient::parseChallenge(const QJsonObject& challengeEvent) const
{
    const QJsonObject challenge  = challengeEvent.value(QStringLiteral("challenge")).toObject();
    const QJsonObject challenger = challenge.value(QStringLiteral("challenger")).toObject();
    const QJsonObject clock      = challenge.value(QStringLiteral("timeControl")).toObject();
    const QString clockType = clock.value(QStringLiteral("type")).toString();

    QString timeControlText = QStringLiteral("No clock");
    if (clockType == QLatin1String("clock")) {
        timeControlText = clock.value(QStringLiteral("show")).toString();
        if (timeControlText.isEmpty()) {
            const int limit = clock.value(QStringLiteral("limit")).toInt();
            timeControlText = QStringLiteral("%1+%2").arg(limit % 60 ? QString::number(limit / 60.0) : QString::number(limit / 60))
                                                     .arg(clock.value(QStringLiteral("increment")).toInt());
        }
    } else if (clockType == QLatin1String("correspondence")) {
        const int days = clock.value(QStringLiteral("daysPerTurn")).toInt();
        timeControlText = days == 1 ? QStringLiteral("1 day per move") : QStringLiteral("%1 days per move").arg(days);
    }

    // The challenger's side choice; we play the other one.
    const QString color = challenge.value(QStringLiteral("color")).toString();
    const QString ourSide = color == QLatin1String("white") ? QStringLiteral("black")
                          : color == QLatin1String("black") ? QStringLiteral("white")
                                                            : QStringLiteral("random");

    const QString speed   = challenge.value(QStringLiteral("speed")).toString();
    const QString variant = challenge.value(QStringLiteral("variant")).toObject()
                                .value(QStringLiteral("key")).toString(QStringLiteral("standard"));
    // Lichess says whether the Board API can play it; without that, by the speeds it plays: a
    // challenge to us is a direct one ("friend"), so Blitz too.
    const QJsonObject compat = challengeEvent.value(QStringLiteral("compat")).toObject();
    const bool canPlayHere = compat.contains(QStringLiteral("board"))
        ? compat.value(QStringLiteral("board")).toBool() && _server->playsVariant(variant)
        : _server->canPlay(speed, QStringLiteral("friend"), variant);

    // As the bar and the Online page show them.
    const QString title = challenger.value(QStringLiteral("title")).toString();
    const int rating = challenger.value(QStringLiteral("rating")).toInt();
    const bool provisional = challenger.value(QStringLiteral("provisional")).toBool();
    const QString challengerText = (title.isEmpty() ? QString() : title + QLatin1Char(' '))
        + challenger.value(QStringLiteral("name")).toString()
        + (rating > 0 ? QStringLiteral(" (%1%2)").arg(rating).arg(provisional ? QStringLiteral("?") : QString()) : QString());
    const QString sideText = ourSide == QLatin1String("white") ? QStringLiteral("You play White")
                           : ourSide == QLatin1String("black") ? QStringLiteral("You play Black")
                                                               : QStringLiteral("Random side");

    return QVariantMap{
        { QStringLiteral("id"),                    challenge.value(QStringLiteral("id")).toString() },
        { QStringLiteral("url"),                   challenge.value(QStringLiteral("url")).toString() },
        { QStringLiteral("challengerId"),          challenger.value(QStringLiteral("id")).toString() },
        { QStringLiteral("challengerName"),        challenger.value(QStringLiteral("name")).toString() },
        { QStringLiteral("challengerRating"),      rating },
        { QStringLiteral("challengerProvisional"), provisional },
        { QStringLiteral("challengerTitle"),       title },
        { QStringLiteral("challengerText"),        challengerText },
        { QStringLiteral("timeControlText"),       timeControlText },
        { QStringLiteral("speed"),                 speed },
        { QStringLiteral("rated"),                 challenge.value(QStringLiteral("rated")).toBool() },
        { QStringLiteral("variant"),               variant },
        { QStringLiteral("variantName"),           variantName(variant) },
        { QStringLiteral("ourSide"),               ourSide },
        { QStringLiteral("sideText"),              sideText },
        { QStringLiteral("canPlayHere"),           canPlayHere },
        { QStringLiteral("rematchOf"),             challenge.value(QStringLiteral("rematchOf")).toString() },
    };
}

void OnlineClient::declineChallenge(const QString& challengeId, const QString& reason)
{
    if (challengeId.isEmpty())
        return;
    removeIncomingChallenge(challengeId);
    QUrlQuery body;
    body.addQueryItem(QStringLiteral("reason"), reason);
    auto* reply = _nam.post(makeRequest(QStringLiteral("/api/challenge/") + challengeId + QStringLiteral("/decline")),
                            body.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply, challengeId]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qDebug() << "OnlineClient: decline" << challengeId << "| HTTP" << status;
        // A 404: the challenger canceled it meanwhile, which is as good.
        if (reply->error() != QNetworkReply::NoError && status != 404)
            emit networkError(QStringLiteral("Decline failed: ") + errorMessage(reply->readAll(), reply));
    });
}

// static
QString OnlineClient::speedOf(int limitSec, int incrementSec)
{
    const int estimate = limitSec + 40 * incrementSec; // Lichess's Speed: the clock's estimated game time
    return estimate < 30   ? QStringLiteral("ultraBullet")
         : estimate < 180  ? QStringLiteral("bullet")
         : estimate < 480  ? QStringLiteral("blitz")
         : estimate < 1500 ? QStringLiteral("rapid")
                           : QStringLiteral("classical");
}

void OnlineClient::startSeek(int limitSec, int incrementSec, int days, bool rated, const QString& variant, bool allowBots)
{
    const bool bots = allowBots && days <= 0 && _server->traits().seekWishes();
    runSeek({
        { QStringLiteral("limitSec"),     limitSec },
        { QStringLiteral("incrementSec"), incrementSec },
        { QStringLiteral("speed"),        speedOf(limitSec, incrementSec) },
        { QStringLiteral("rated"),        rated && !bots },
        { QStringLiteral("variant"),      variant },
        { QStringLiteral("allowBots"),    bots },
        { QStringLiteral("anyClock"),     false },
    }, days);
}

void OnlineClient::startSpeedSeek(const QString& speed, bool rated, bool allowBots)
{
    if (!_server->traits().seekWishes()) {
        emit seekFailed(QStringLiteral("%1 pairs by a clock only").arg(_server->name()));
        return;
    }
    runSeek({
        { QStringLiteral("limitSec"),     0 },
        { QStringLiteral("incrementSec"), 0 },
        { QStringLiteral("speed"),        speed },
        { QStringLiteral("rated"),        rated && !allowBots },
        { QStringLiteral("variant"),      QStringLiteral("standard") },
        { QStringLiteral("allowBots"),    allowBots },
        { QStringLiteral("anyClock"),     true },
    }, 0);
}

void OnlineClient::runSeek(QVariantMap seek, int days)
{
    const int  limitSec     = seek.value(QStringLiteral("limitSec")).toInt();
    const int  incrementSec = seek.value(QStringLiteral("incrementSec")).toInt();
    const bool anyClock     = seek.value(QStringLiteral("anyClock")).toBool();
    const bool allowBots    = seek.value(QStringLiteral("allowBots")).toBool();
    const bool wasSeeking = seeking();
    endSeek(false); // one seek at a time
    emit seekNearbyChanged();
    const bool realTime = anyClock || limitSec > 0 || incrementSec > 0;
    auto fail = [this, wasSeeking](const QString& message) {
        if (wasSeeking)
            emit seekChanged();
        emit seekFailed(message);
    };
    if (!realTime && days <= 0) {
        fail(QStringLiteral("A seek needs a clock or days per move"));
        return;
    }
    if (_token.isEmpty() && !_offline) {
        fail(QStringLiteral("Not signed in to %1").arg(_server->name()));
        return;
    }
    if (realTime && challengeWaiting()) { // one real-time game at a time: either could start
        fail(QStringLiteral("A challenge of yours is waiting: cancel it first"));
        return;
    }

    QUrlQuery body;
    if (anyClock) {
        body.addQueryItem(QStringLiteral("speed"), seek.value(QStringLiteral("speed")).toString());
    } else if (realTime) {
        // Minutes; a custom clock can be a fraction of one (½ + 12 is Rapid).
        body.addQueryItem(QStringLiteral("time"), limitSec % 60 ? QString::number(limitSec / 60.0)
                                                                : QString::number(limitSec / 60));
        body.addQueryItem(QStringLiteral("increment"), QString::number(incrementSec));
    } else {
        body.addQueryItem(QStringLiteral("days"), QString::number(days));
    }
    body.addQueryItem(QStringLiteral("rated"), seek.value(QStringLiteral("rated")).toBool() ? QStringLiteral("true")
                                                                                              : QStringLiteral("false"));
    // LI-40: what the Board API's seek doesn't have goes to the server's own path, which has no variant.
    const bool wishes = anyClock || allowBots;
    if (allowBots)
        body.addQueryItem(QStringLiteral("allowBots"), QStringLiteral("true"));
    if (!wishes)
        body.addQueryItem(QStringLiteral("variant"), seek.value(QStringLiteral("variant")).toString());
    qDebug() << "OnlineClient: seek" << body.toString();

    if (realTime) {
        seek.insert(QStringLiteral("since"), QDateTime::currentMSecsSinceEpoch());
        _seek = seek;
        // A game that is there already isn't the seek's. Your games may not have loaded yet (or failed):
        // seekMatches also refuses a game with a move of ours, which a new one hasn't.
        for (const auto& game : _ongoingGames)
            _seekGamesBefore.insert(game.toMap().value(QStringLiteral("gameId")).toString());
        _seekWaitedSec = 0;
        _seekWaitedTick.start();
        emit seekChanged();
        emit seekWaitedChanged();
    } else if (wasSeeking) {
        emit seekChanged();
    }
    if (_offline)
        return; // screenshot mode: the waiting state, nothing sent

    startEventStream(); // open already while there is a token: the seek's game comes on it
    QNetworkRequest req = makeRequest(wishes ? QStringLiteral("/x/seek") : QStringLiteral("/api/board/seek"));
    req.setRawHeader("Accept", "application/x-ndjson"); // /x/seek without it: silence while it waits
    auto* reply = _nam.post(req, body.toString(QUrl::FullyEncoded).toUtf8());

    if (!realTime) {
        // Correspondence: Lichess answers at once with the seek's id; it stays there until someone
        // takes it, and the API has no call to cancel it.
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            const QByteArray raw = reply->readAll();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            qDebug() << "OnlineClient: correspondence seek | HTTP" << status << raw.left(300);
            if (reply->error() != QNetworkReply::NoError) {
                emit seekFailed(status == 429 ? _server->seekRateLimitMessage()
                                              : errorMessage(raw, reply));
                return;
            }
            emit seekSent(QStringLiteral("Your seek is on %1. When someone takes it, the game shows in Your games. "
                                         "Only %2 can cancel it.").arg(_server->name(), QUrl(_server->webUrl()).host()));
        });
        return;
    }

    _seekReply = reply;
    if (_server->traits().seekWishes())
        _seekNearTimer.start(_seekNearFirstMs);
    // The answer is keep-alive lines while the seek waits: read and dropped, but for the last one of a server
    // that names the game there (seekAnswered). An error's body is read once, when it has finished.
    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (reply != _seekReply || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400)
            return;
        if (!_server->traits().seekWishes()) {
            reply->readAll();
            return;
        }
        while (reply == _seekReply && reply->canReadLine())
            if (seekAnswered(reply->readLine()))
                return;
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { seekRequestFinished(reply); });
}

void OnlineClient::startSeekGame(const QString& gameId)
{
    _seekGameId = gameId; // LI-16: its gameFull says fromSeek
    _pairedSeek = _seek;
    onGameStartDetected(gameId);
}

bool OnlineClient::seekAnswered(const QByteArray& line)
{
    if (!seeking() || !_server->traits().seekWishes())
        return false;
    const QJsonObject answer = QJsonDocument::fromJson(line).object(); // {} for a keep-alive's empty line
    const QString gameId = answer.value(QStringLiteral("gameId")).toString();
    const QString error  = answer.value(QStringLiteral("error")).toString();
    if (!gameId.isEmpty()) {
        qDebug() << "OnlineClient: the seek's game, from its own answer:" << gameId;
        startSeekGame(gameId);
        return true;
    }
    if (!error.isEmpty()) {
        qDebug() << "OnlineClient: the seek ended without a game:" << error;
        endSeek(true);
        emit seekFailed(error);
        return true;
    }
    return false;
}

void OnlineClient::seekRequestFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != _seekReply)
        return; // canceled or replaced by us
    _seekReply = nullptr;

    const QByteArray raw = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    qDebug() << "OnlineClient: seek request ended | HTTP" << status << "| error:" << reply->error() << raw.left(300);

    const bool authExpired = reply->property("authExpiredReported").toBool() || status == 401;
    if (authExpired || status >= 400 || status == 0) {
        const QString message = authExpired ? signInExpiredMessage()
                              : status == 429 ? _server->seekRateLimitMessage()
                              : errorMessage(raw, reply);
        endSeek(true);
        emit seekFailed(message);
        return;
    }
    if (seekAnswered(raw)) // a last line without its line end
        return;
    // Lichess closed it: the seek was taken or expired. Its game comes as a gameStart; in case that
    // was missed (the event stream reconnecting), Your games tells: a new real-time game there. A
    // network error after the headers (the connection dropped): the same look, since Lichess may have
    // paired it as the connection went; no game, and it is said as a lost connection.
    _seekClosedByLichess = true;
    _seekConnectionLost = reply->error() != QNetworkReply::NoError;
    _seekFallback.start();
    pollSeekGame();
}

// Not refreshOngoingGames(): that one is the visible list's (its loading state, a refresh the player
// started), and it would flicker on the Online page every poll.
void OnlineClient::pollSeekGame()
{
    if (!seeking() || _seekPollReply || _token.isEmpty())
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/api/account/playing?nb=50")));
    _seekPollReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _seekPollReply)
            return; // the seek ended meanwhile
        _seekPollReply = nullptr;
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        if (reply->error() == QNetworkReply::NoError && doc.isObject()
            && findSeekGame(parseOngoingGames(doc.object())))
            return;
        if (seeking())
            _seekPoll.start(); // not there yet: ask again, until the fallback gives up
    });
}

bool OnlineClient::findSeekGame(const QVariantList& games)
{
    if (!seeking())
        return false;
    for (const auto& game : games) {
        const QVariantMap row = game.toMap();
        const QString gameId = row.value(QStringLiteral("gameId")).toString();
        if (!seekMatches(gameId, row.value(QStringLiteral("source")).toString(),
                         row.value(QStringLiteral("speed")).toString(), row.value(QStringLiteral("variant")).toString(),
                         row.value(QStringLiteral("rated")), row.value(QStringLiteral("hasMoved")).toBool()))
            continue;
        qDebug() << "OnlineClient: the seek's game, from Your games:" << gameId;
        startSeekGame(gameId);
        return true;
    }
    return false;
}

// Lichess pairs a seek in its lobby (source "lobby"), or a pool player with it ("pool"); a challenge's
// game is "friend" or "api". Not a game known before: going on when the seek began (the event stream
// sends a gameStart for each of those when it reconnects), the one on the board, or one being accepted.
bool OnlineClient::isSeekGame(const QJsonObject& game) const
{
    if (!seeking())
        return false;
    const QString gameId = game.contains(QStringLiteral("gameId"))
        ? game.value(QStringLiteral("gameId")).toString() : game.value(QStringLiteral("id")).toString();
    const QJsonValue rated = game.value(QStringLiteral("rated"));
    return seekMatches(gameId, game.value(QStringLiteral("source")).toString(),
                       game.value(QStringLiteral("speed")).toString(), variantOf(game),
                       rated.isBool() ? QVariant(rated.toBool()) : QVariant(),
                       game.value(QStringLiteral("hasMoved")).toBool());
}

bool OnlineClient::seekMatches(const QString& gameId, const QString& source, const QString& speed,
                                const QString& variant, const QVariant& rated, bool hasMoved) const
{
    if (!seeking() || gameId.isEmpty() || (source != QLatin1String("lobby") && source != QLatin1String("pool")))
        return false;
    if (_seekGamesBefore.contains(gameId) || gameId == _currentGameId || gameId == _acceptingId
        || gameId == _waitForGameId)
        return false;
    if (hasMoved) // a game going on (its gameStart resent when the event stream reconnects)
        return false;
    if (!speed.isEmpty() && !_seekTakesAnyGame && !_seek.value(QStringLiteral("anyClock")).toBool() && speed != _seek.value(QStringLiteral("speed")).toString())
        return false;
    if (variant != _seek.value(QStringLiteral("variant")).toString())
        return false;
    return !rated.isValid() || !rated.toBool() || _seekTakesAnyGame || _seek.value(QStringLiteral("rated")).toBool();
}

bool OnlineClient::challengeWaiting() const
{
    return _openChallengeReply || !_waitForGameId.isEmpty() || (_directChallengeReply && _directKeepAlive);
}

void OnlineClient::fixSeekWaited(int seconds)
{
    _seekWaitedFixed = true;
    _seekWaitedTick.stop();
    _seekWaitedSec = seconds;
    emit seekWaitedChanged();
}

void OnlineClient::updateSeekWaited()
{
    if (!seeking() || _seekWaitedFixed)
        return;
    const qint64 since = _seek.value(QStringLiteral("since")).toLongLong();
    const int waited = int(qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - since) / 1000));
    if (waited == _seekWaitedSec)
        return;
    _seekWaitedSec = waited;
    emit seekWaitedChanged();
}

void OnlineClient::setSeekNearTiming(int firstMs, int againMs)
{
    _seekNearFirstMs = firstMs;
    _seekNearAgainMs = againMs;
}

// static
QVariantList OnlineClient::parseNearSeeks(const QJsonObject& answer)
{
    QVariantList rows;
    for (const QJsonValue& value : answer.value(QStringLiteral("nearMisses")).toArray()) {
        const QJsonObject other = value.toObject();
        const QString id = other.value(QStringLiteral("id")).toString();
        if (id.isEmpty())
            continue;
        rows.append(QVariantMap{
            { QStringLiteral("id"),          id },
            { QStringLiteral("name"),        other.value(QStringLiteral("name")).toString() },
            { QStringLiteral("rating"),      other.value(QStringLiteral("rating")).toInt() }, // null: a guest
            { QStringLiteral("provisional"), other.value(QStringLiteral("provisional")).toBool() },
            { QStringLiteral("clock"),       other.value(QStringLiteral("clock")).toString() },
            { QStringLiteral("speed"),       other.value(QStringLiteral("speed")).toString() },
            { QStringLiteral("rated"),       other.value(QStringLiteral("rated")).toBool() },
            { QStringLiteral("botLevel"),    other.value(QStringLiteral("botLevel")).toInt() },
        });
    }
    return rows;
}

void OnlineClient::fixSeekNearby(const QVariantList& rows)
{
    _seekNearTimer.stop();
    _seekNearby = rows;
    _seekOwnId = QStringLiteral("scene");
    emit seekNearbyChanged();
}

void OnlineClient::askSeekNearby()
{
    if (!seeking() || _seekNearReply)
        return;
    if (_seekActionReply) { // its answer changes the list
        _seekNearTimer.start(_seekNearAgainMs);
        return;
    }
    auto* reply = _nam.get(makeRequest(QStringLiteral("/x/seek/near")));
    _seekNearReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != _seekNearReply)
            return; // the seek ended meanwhile
        _seekNearReply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const bool answered = reply->error() == QNetworkReply::NoError && doc.isObject();
        const bool refused = status >= 400 && status < 500 && status != 408 && status != 429;
        if (_seekActionReply || (!answered && !refused)) {
            _seekNearTimer.start(_seekNearAgainMs); // an old list, or none this time (too many requests, a restart)
            return;
        }
        // A server without it (404), or no seek of ours waiting there any more: no more questions.
        const QString ownId = doc.object().value(QStringLiteral("search")).toString();
        const QVariantList rows = answered && !ownId.isEmpty() ? parseNearSeeks(doc.object()) : QVariantList();
        if (!answered)
            qDebug() << "OnlineClient: who else is waiting: refused | HTTP" << status;
        if (rows != _seekNearby || ownId != _seekOwnId) {
            _seekNearby = rows;
            _seekOwnId = ownId;
            emit seekNearbyChanged();
        }
        if (!ownId.isEmpty())
            _seekNearTimer.start(_seekNearAgainMs);
    });
}

void OnlineClient::joinNearSeek(const QString& id)
{
    if (id.isEmpty())
        return;
    postNearAction(id, QStringLiteral("/x/seek/") + QString::fromLatin1(QUrl::toPercentEncoding(id)) + QStringLiteral("/join"),
                   [this](const QJsonObject& answer) {
        const QString gameId = answer.value(QStringLiteral("gameId")).toString();
        if (!gameId.isEmpty()) // else the seek's own answer names it
            startSeekGame(gameId);
    });
}

void OnlineClient::widenSeek()
{
    if (!seekCanWiden())
        return;
    postNearAction(QStringLiteral("widen"), QStringLiteral("/x/seek/") + QString::fromLatin1(QUrl::toPercentEncoding(_seekOwnId))
                   + QStringLiteral("/widen"), [this](const QJsonObject&) {
        _seek.insert(QStringLiteral("anyClock"), true);
        _seek.insert(QStringLiteral("limitSec"), 0);
        _seek.insert(QStringLiteral("incrementSec"), 0);
        _seekNearby.clear(); // those of its speed fit now
        emit seekChanged();
        emit seekNearbyChanged();
    });
}

// One at a time. The seek may end before the answer (its own answer, or a gameStart, names the game first): endSeek
// drops the reply then.
void OnlineClient::postNearAction(const QString& action, const QString& path,
                                  const std::function<void(const QJsonObject&)>& done)
{
    if (!seeking() || _seekActionReply || _offline)
        return;
    qDebug() << "OnlineClient: near seek:" << action;
    auto* reply = _nam.post(makeRequest(path), QByteArray());
    _seekActionReply = reply;
    _seekNearAction = action;
    _seekTakesAnyGame = true;
    emit seekNearbyChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply, action, done]() {
        reply->deleteLater();
        if (reply != _seekActionReply)
            return;
        _seekActionReply = nullptr;
        _seekNearAction.clear();
        const QByteArray raw = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qDebug() << "OnlineClient: near seek:" << action << "| HTTP" << status << raw.left(300);
        if (reply->error() == QNetworkReply::NoError) {
            emit seekNearbyChanged();
            done(QJsonDocument::fromJson(raw).object());
            return;
        }
        // Without an answer it may have been done all the same: its game is still taken then.
        if (status >= 400) {
            _seekTakesAnyGame = false;
            _seekNearby.removeIf([&](const QVariant& row) { return row.toMap().value(QStringLiteral("id")).toString() == action; });
        }
        emit seekNearbyChanged();
        emit seekNearFailed(errorMessage(raw, reply));
    });
}

void OnlineClient::cancelSeek()
{
    if (!seeking() && !_seekReply)
        return;
    qDebug() << "OnlineClient: seek canceled";
    endSeek(true);
}

void OnlineClient::endSeek(bool notify)
{
    _seekFallback.stop();
    _seekPoll.stop();
    _seekWaitedTick.stop();
    _seekWaitedFixed = false;
    _seekClosedByLichess = false;
    _seekConnectionLost = false;
    _seekGamesBefore.clear();
    _seekNearTimer.stop();
    _seekTakesAnyGame = false;
    const bool hadNearby = !_seekNearby.isEmpty() || !_seekOwnId.isEmpty() || !_seekNearAction.isEmpty();
    _seekNearby.clear();
    _seekOwnId.clear();
    _seekNearAction.clear();
    for (QNetworkReply** pending : { &_seekNearReply, &_seekActionReply })
        if (auto* reply = std::exchange(*pending, nullptr)) // before abort(): its finished handler must ignore it
            reply->abort();
    if (_seekPollReply) {
        auto* reply = _seekPollReply;
        _seekPollReply = nullptr; // before abort(): its finished handler must ignore it
        reply->abort();
    }
    if (_seekReply) {
        auto* reply = _seekReply;
        _seekReply = nullptr; // before abort(): its finished handler must ignore it
        reply->abort();       // closing the request drops the seek on Lichess
    }
    if (_seek.isEmpty())
        return;
    _seek.clear();
    _seekWaitedSec = 0;
    if (notify) {
        emit seekChanged();
        emit seekWaitedChanged();
        if (hadNearby)
            emit seekNearbyChanged();
    }
}

void OnlineClient::checkGameReady()
{
    if (_waitForGameId.isEmpty()) {
        _pollTimer.stop();
        return;
    }

    // Abort any still-in-flight probe before launching a new one.
    stopProbe();

    qDebug() << "OnlineClient: polling stream" << _waitForGameId;

    QNetworkRequest req = makeRequest(
        QStringLiteral("/api/board/game/stream/") + _waitForGameId);
    req.setRawHeader("Accept", "application/x-ndjson");

    _probeReply = _nam.get(req);
    auto* probe = _probeReply;

    connect(probe, &QNetworkReply::metaDataChanged, this, [this, probe]() {
        if (probe != _probeReply) return; // stale
        const int status = probe->attribute(
            QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) return;
        qDebug() << "OnlineClient: stream probe HTTP" << status;
        _probeReply = nullptr;
        probe->abort();
        probe->deleteLater();
        if (status == 200 && !_waitForGameId.isEmpty()) {
            const QString id = _waitForGameId;
            onGameStartDetected(id);
        }
    });

    connect(probe, &QNetworkReply::errorOccurred, this,
            [this, probe](QNetworkReply::NetworkError code) {
                qDebug() << "OnlineClient: stream probe error" << code;
                if (_probeReply == probe) _probeReply = nullptr;
                probe->deleteLater();
            });
}

void OnlineClient::stopProbe()
{
    if (_probeReply) {
        auto* probe = _probeReply;
        _probeReply = nullptr; // before abort(): its errorOccurred handler runs inside abort()
        probe->abort();
        probe->deleteLater();
    }
}

void OnlineClient::onGameStartDetected(const QString& gameId)
{
    _pollTimer.stop();
    _waitForGameId.clear();
    streamGame(gameId);
}

void OnlineClient::streamGame(const QString& gameId)
{
    endSeek(true); // LI-09: a game starts (the seek's, or any other): the seek is over
    openGameStream(gameId);
}

void OnlineClient::openGameStream(const QString& gameId)
{
    stopAll(gameId == _acceptingId); // an accepted challenge's game: still accepting until it starts
    _currentGameId   = gameId;
    _lastMovesList.clear();
    _sentMoves.clear();
    _lastOppDraw     = false;
    _lastOppTakeback = false;
    _gameFullSeen    = false;
    QNetworkRequest req = makeRequest(QStringLiteral("/api/board/game/stream/") + gameId);
    req.setRawHeader("Accept", "application/x-ndjson");
    _gameStream->open(req); // established (reconnects) once its gameFull has come
}

// Ended without a game: whoever waits for gameStarted (the Online page) must hear about it. A stream
// stopStream() dropped never comes here (OnlineStream ignores a reply it dropped); one that timed out
// does, with "Lichess didn't answer" (LI-12).
void OnlineClient::gameStreamEnded(QNetworkReply::NetworkError error, const QString& errorString, bool authExpired)
{
    const QString message = authExpired ? signInExpiredMessage()
                          : error == QNetworkReply::NoError ? QStringLiteral("%1 closed the game before it started").arg(_server->name())
                          : errorString;
    // A rejoin's failure is its own: not taken for another request's error (BL-17 review).
    const QString rejoining = _rejoiningGameId;
    if (!rejoining.isEmpty()) {
        setRejoiningGameId({});
        emit rejoinFailed(rejoining, message);
        return;
    }
    setAcceptingId({}); // an accepted challenge's game didn't come: its Accept is over too
    emit networkError(message);
}

// Mid-game, Lichess's own "no" (4xx: the sign-in expired, a game it doesn't stream any more) won't
// change by asking again (LI-06).
void OnlineClient::gameStreamRefused(bool authExpired, int httpStatus)
{
    const QString message = authExpired
        ? signInExpiredMessage()
        : QStringLiteral("%1 stopped sending this game (HTTP %2)").arg(_server->name()).arg(httpStatus);
    qDebug() << "OnlineClient: game stream not reconnected:" << message;
    emit gameStreamStopped();
    emit networkError(message);
}

void OnlineClient::resyncGame()
{
    if (_currentGameId.isEmpty() || !_gameFullSeen)
        return;
    _gameStream->reopen(); // not while a reconnect is on its way anyway, nor after the game's end
}

bool OnlineClient::handleGameStreamLine(const QByteArray& line)
{
    if (line.isEmpty()) return true;

    const auto doc = QJsonDocument::fromJson(line);
    if (doc.isNull() || !doc.isObject()) return true;

    const QJsonObject obj  = doc.object();
    const QString     type = obj.value(QStringLiteral("type")).toString();

    if (type == QLatin1String("gameFull")) {
        const bool resync = _gameFullSeen; // LI-06: the stream is back (or resyncGame): the same game
        _gameFullSeen = true;
        _gameStream->setReconnect(true);
        const QJsonObject white = obj.value(QStringLiteral("white")).toObject();
        const QJsonObject black = obj.value(QStringLiteral("black")).toObject();
        const QJsonObject state = obj.value(QStringLiteral("state")).toObject();

        const QString myColor  = obj.value(QStringLiteral("myColor")).toString();
        const QString whiteId  = white.value(QStringLiteral("id")).toString();
        const bool    isWhite  = resolveIsWhite(myColor, whiteId, _username);
        _playingAsWhite = isWhite;
        qDebug() << "OnlineClient: playing as" << (isWhite ? "white" : "black")
                 << "| myColor=" << myColor << "| whiteId=" << whiteId << "| username=" << _username;

        const QStringList moves = state.value(QStringLiteral("moves")).toString()
                                      .split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (resync) {
            // The moves first, then "connected", then a lost move's message (it must stay on screen).
            const bool lost = resyncMoves(moves);
            _gameStream->connected();
            if (lost)
                emit networkError(QStringLiteral("Your move didn't reach %1. Play it again.").arg(_server->name()));
            if (startedGameHasChat())
                fetchChat(_currentGameId); // LI-08: what was said while the stream was away
        } else {
            _lastGame = parseRematchInfo(obj, _username);
            _lastGame.fromSeek = !_seekGameId.isEmpty() && _lastGame.gameId == _seekGameId; // LI-16
            if (_lastGame.fromSeek)
                _lastGame.seek = _pairedSeek;
            _gameFull = obj; // LI-14: what the game was (rated, speed, clock, created), for its record here
            _white = OnlinePlayer::fromJson(white); // LI-07: both cards show the Lichess players
            _black = OnlinePlayer::fromJson(black);
            emit canRematchChanged();

            const QString opponentName      = (isWhite ? _black : _white).name();
            const QString opponentAvatarUrl = {}; // Lichess doesn't provide avatar in stream

            // The moves played before we joined (a rejoin) come with the start (BL-18): the board
            // shows the game's position from its first frame, not the start position and then a
            // resync of every move.
            _lastMovesList = moves;
            _sentMoves.clear();
            setRejoiningGameId({}); // a rejoin has its game
            setAcceptingId({});     // so has an accepted challenge (its row goes)
            endSeek(true);          // LI-09: a rejoined game is there: the seek is over (one game at a time)
            const int stops = _stops;
            emit gameStarted(_currentGameId, isWhite, opponentName, opponentAvatarUrl, moves,
                             variantOf(obj), startFenOf(obj));
            if (_stops != stops) {
                // Refused (LI-01A: a variant Chess++ doesn't play): the receiver stopped the stream.
                // Nothing of this game (its clock, its end, a rematch) may reach the game on the board.
                _lastGame = {};
                _gameFull = {};
                emit canRematchChanged();
                return false;
            }
            startClock(obj);
            fetchPlayerFlairs();
            if (startedGameHasChat())
                fetchChat(_currentGameId); // LI-08: a rejoined game's chat so far (BL-18)
        }

        // Streaming a game that has already ended: Lichess sends only gameFull, then closes.
        const QString status = state.value(QStringLiteral("status")).toString();
        const bool ended = !status.isEmpty() && status != QLatin1String("started")
                && status != QLatin1String("created");
        if (ended)
            dropUnplayedMove();
        updateClock(state, ended);
        if (!ended) // an abort's reason needs the countdown as it was (ChessConnector::onOnlineGameEnded)
            updateFirstMoveExpiration(state);
        if (!ended)
            updateOfferLimits(state);
        if (ended) {
            _gameStream->close(); // the rest isn't read, and its end isn't a lost connection
            fetchRatingChange(status); // before gameEnded: its receiver stops the stream (the game's id)
            emit gameEnded(status, state.value(QStringLiteral("winner")).toString());
            return false;
        }

    } else if (type == QLatin1String("opponentGone")) {
        const bool gone = obj.value(QStringLiteral("gone")).toBool();
        const int  claimIn = obj.contains(QStringLiteral("claimWinInSeconds"))
            ? obj.value(QStringLiteral("claimWinInSeconds")).toInt() : -1;
        emit opponentGone(gone, claimIn);

    } else if (type == QLatin1String("opponentLeft")) { // LI-18 step 5, the connection doc's C4: not Lichess's
        const QJsonValue at = obj.value(QStringLiteral("forfeitAt"));
        emit opponentLeft(at.isDouble() ? at.toInteger() : 0); // null: taken back

    } else if (type == QLatin1String("chatLine")) { // LI-08: only the players' room (the app doesn't watch games)
        const QString text = obj.value(QStringLiteral("text")).toString();
        if (_chatAllowed && obj.value(QStringLiteral("room")).toString() == QLatin1String("player") && !text.isEmpty())
            emit chatReceived(_currentGameId, OnlineChatLine(obj.value(QStringLiteral("username")).toString(), text,
                                                             obj.value(QStringLiteral("color")).toString()));

    } else if (type == QLatin1String("gameState")) {
        const QString moves  = obj.value(QStringLiteral("moves")).toString();
        const QString status = obj.value(QStringLiteral("status")).toString();

        // The state that ends the game also carries its last move (e.g. the opponent's mate):
        // the move first, then the end.
        applyStreamMoves(moves.split(QLatin1Char(' '), Qt::SkipEmptyParts));

        const bool ended = status != QLatin1String("started") && !status.isEmpty();
        if (ended)
            dropUnplayedMove();
        updateClock(obj, ended);
        if (!ended) // an abort's reason needs the countdown as it was (ChessConnector::onOnlineGameEnded)
            updateFirstMoveExpiration(obj);
        if (!ended)
            updateOfferLimits(obj);
        if (ended) {
            _gameStream->close(); // the rest isn't read, and its end isn't a lost connection
            const QString winner = obj.value(QStringLiteral("winner")).toString();
            fetchRatingChange(status); // before gameEnded: its receiver stops the stream (the game's id)
            emit gameEnded(status, winner);
            return false;
        }

        const bool oppDraw = _playingAsWhite
            ? obj.value(QStringLiteral("bdraw")).toBool()
            : obj.value(QStringLiteral("wdraw")).toBool();
        const bool oppTakeback = _playingAsWhite
            ? obj.value(QStringLiteral("btakeback")).toBool()
            : obj.value(QStringLiteral("wtakeback")).toBool();
        if (oppDraw     && !_lastOppDraw)     emit drawOfferReceived();
        if (oppTakeback && !_lastOppTakeback) emit takebackRequested();
        _lastOppDraw     = oppDraw;
        _lastOppTakeback = oppTakeback;
    }
    return true;
}

void OnlineClient::startClock(const QJsonObject& gameFull)
{
    const QJsonObject clock = gameFull.value(QStringLiteral("clock")).toObject();
    const int days = gameFull.value(QStringLiteral("daysPerTurn")).toInt();
    _correspondence = clock.isEmpty() && days > 0;
    _hasClock = _correspondence || !clock.isEmpty();
    if (_correspondence)
        emit clockStarted(days * 24 * 3600 * 1000LL, 0, true);
    else if (_hasClock)
        emit clockStarted(clock.value(QStringLiteral("initial")).toInteger(),
                          clock.value(QStringLiteral("increment")).toInteger(), false);
}

// Without a clock Lichess still sends wtime and btime: the largest int. A real-time clock runs once
// both sides have moved, a correspondence one from the start, but not while the state says
// "clockPaused" (rookrelay after a restart, until both players are back; the connection doc's C4). A
// state without our sent move yet (e.g. an offer came first) is older than our board, where the clock
// has switched already.
void OnlineClient::updateClock(const QJsonObject& state, bool gameOver)
{
    if (!_hasClock || !state.contains(QStringLiteral("wtime")) || (!gameOver && !_sentMoves.isEmpty()))
        return;
    const int plies = int(_lastMovesList.size());
    emit clockUpdated(state.value(QStringLiteral("wtime")).toInteger(), state.value(QStringLiteral("btime")).toInteger(),
                      plies % 2 == 0, !gameOver && !state.value(QStringLiteral("clockPaused")).toBool()
                                      && (_correspondence || plies >= 2));
}

// LI-26: while a first move is awaited the state has Lichess's "expiration": {"idleMillis": 65,
// "millisToMove": 30000}, the time the side to move had and how much of it is gone. The server decides the
// time (rookrelay may give more than Lichess's 30 s): never a fixed one here.
void OnlineClient::updateFirstMoveExpiration(const QJsonObject& state)
{
    const QJsonObject expiration = state.value(QStringLiteral("expiration")).toObject();
    if (!expiration.contains(QStringLiteral("millisToMove"))) {
        emit firstMoveExpiration(-1, int(_lastMovesList.size()));
        return;
    }
    const qint64 left = expiration.value(QStringLiteral("millisToMove")).toInteger()
                      - expiration.value(QStringLiteral("idleMillis")).toInteger();
    emit firstMoveExpiration(qMax<qint64>(0, left), int(_lastMovesList.size()));
}

// LI-33: Viger Chess's own fields, there only while they limit the side.
void OnlineClient::updateOfferLimits(const QJsonObject& state)
{
    const QJsonValue drawFrom = state.value(_playingAsWhite ? QStringLiteral("wdrawFrom") : QStringLiteral("bdrawFrom"));
    const QJsonValue takeback = state.value(_playingAsWhite ? QStringLiteral("wtakebackUsed") : QStringLiteral("btakebackUsed"));
    emit offerLimits(drawFrom.toInt(-1), takeback.toBool());
}

// The moves of a gameState: new ones are the opponent's, or the echo of ours (_sentMoves). A list
// that is shorter than ours (an accepted takeback) or differs from it replaces ours.
void OnlineClient::applyStreamMoves(const QStringList& moves)
{
    const int seen = int(_lastMovesList.size());
    if (moves.size() < seen || moves.mid(0, seen) != _lastMovesList) {
        replaceMoveList(moves);
        return;
    }
    QStringList added = moves.mid(seen);
    while (!added.isEmpty() && !_sentMoves.isEmpty() && added.first() == _sentMoves.first()) {
        added.removeFirst();
        if (_sentMoves.takeFirst() == _retryMove)
            dropMoveRetry(); // its first try was played after all
    }
    if (!added.isEmpty() && !_sentMoves.isEmpty()) { // Lichess has another move than the one we sent
        replaceMoveList(moves);
        return;
    }
    // A state without our sent move yet (e.g. an offer came first) just waits for its echo.
    _lastMovesList = moves;
    for (const auto& move : added)
        emit opponentMoveReceived(move);
}

// After a reconnect (or resyncGame): Lichess's moves against ours. Ours plus maybe the opponent's new
// ones: as for a gameState. Without a move we sent: if its POST is still on its way, Lichess may
// play it yet (its answer or the stream tells); otherwise it never got there: our board takes it
// back, and the player plays it again (returns true).
bool OnlineClient::resyncMoves(const QStringList& moves)
{
    const QStringList ours = _lastMovesList + _sentMoves;
    if (moves.mid(0, ours.size()) == ours) {
        applyStreamMoves(moves);
        return false;
    }
    const bool missing = !_sentMoves.isEmpty() && moves == _lastMovesList;
    if (missing && std::any_of(_sentMoves.begin(), _sentMoves.end(),
                               [this](const QString& move) { return _postsInFlight.contains(move); })) {
        qDebug() << "OnlineClient: resync before our move's POST has an answer: waiting for it";
        return false;
    }
    replaceMoveList(moves, missing);
    return missing;
}

void OnlineClient::replaceMoveList(const QStringList& moves, bool moveRefused)
{
    qDebug() << "OnlineClient: move list replaced; ours:" << (_lastMovesList + _sentMoves).join(QLatin1Char(' '))
             << "| Lichess:" << moves.join(QLatin1Char(' '));
    _lastMovesList = moves;
    dropMoveRetry();
    _sentMoves.clear();
    emit moveListReplaced(moves.join(QLatin1Char(' ')), moveRefused);
}

// LI-38: a game may end (the opponent resigns, a flag falls) while our move waits to be sent again.
void OnlineClient::dropUnplayedMove()
{
    if (_server->traits().retryAfter() && !_sentMoves.isEmpty())
        replaceMoveList(_lastMovesList, true);
}

void OnlineClient::postMove(const QString& gameId, const QString& uciMove, bool endsGame)
{
    trackSentMove(uciMove);
    if (_offline)
        return; // screenshot mode: the scene's stream says what Lichess made of it
    sendMove(gameId, uciMove, endsGame, false);
}

void OnlineClient::sendMove(const QString& gameId, const QString& uciMove, bool endsGame, bool again)
{
    QNetworkRequest req = makeRequest(QStringLiteral("/api/board/game/") + gameId
                                      + QStringLiteral("/move/") + uciMove);
    req.setTransferTimeout(_moveTimeoutMs);
    auto* reply = _nam.post(req, QByteArray());
    _postsInFlight.append(uciMove);

    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, uciMove, endsGame, again]() {
        reply->deleteLater();
        _postsInFlight.removeOne(uciMove);
        if (reply->error() == QNetworkReply::NoError)
            return;
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool pending = gameId == _currentGameId && _sentMoves.contains(uciMove);
        if (httpStatus < 400) {
            // No answer (a timeout, the connection gone), or none that says no: Lichess may have
            // played it or not. The stream anew tells (LI-06), and says so if it never got there.
            qDebug() << "OnlineClient: move" << uciMove << "got no clear answer: HTTP" << httpStatus << reply->errorString();
            if (pending)
                resyncGame();
            return;
        }
        if (again) {
            // LI-38: the first try may have been played after all, and this one refused for it: the move
            // stays, and the stream anew tells.
            qDebug() << "OnlineClient: move" << uciMove << "refused the second time: HTTP" << httpStatus;
            if (pending)
                resyncGame();
            return;
        }
        const bool restarts = httpStatus == 503 && _server->traits().retryAfter();
        const int retryMs = restarts ? retryAfterMs(reply) : -1;
        if (pending && retryMs >= 0) {
            qDebug() << "OnlineClient: move" << uciMove << "is sent again in" << retryMs << "ms";
            _retryGameId = gameId;
            _retryMove = uciMove;
            _retryEndsGame = endsGame;
            _retryRequest = reply->request();
            _postsInFlight.append(uciMove); // a resync meanwhile waits for it
            _moveRetry.start(retryMs);
            return;
        }
        if (endsGame && retryMs >= 0 && gameId != _currentGameId) { // left before this answer
            sendMoveAfterLeaving(reply->request(), retryMs);
            return;
        }
        // LI-38: such a server's 503 says why ("The server is stopping.").
        emit networkError(QStringLiteral("Move failed: ")
                          + (restarts ? errorMessage(reply->readAll(), reply) : reply->errorString()));
        // Lichess answered that it didn't play it: our board takes it back (if the stream hasn't
        // shown it meanwhile).
        if (pending)
            replaceMoveList(_lastMovesList, true);
    });
}

void OnlineClient::sendMoveAgain()
{
    const QString gameId = _retryGameId;
    const QString move = _retryMove;
    const bool endsGame = _retryEndsGame;
    dropMoveRetry();
    if (!move.isEmpty() && gameId == _currentGameId && _sentMoves.contains(move))
        sendMove(gameId, move, endsGame, true);
}

// The game is over on our board and gone from here: nobody watches its stream. Without the move the server
// would count it as lost on time.
void OnlineClient::sendMoveAfterLeaving(const QNetworkRequest& request, int delayMs)
{
    QTimer::singleShot(delayMs, Qt::PreciseTimer, this, [this, request]() {
        auto* reply = _nam.post(request, QByteArray());
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError)
                return;
            const QString reason = errorMessage(reply->readAll(), reply);
            qDebug() << "OnlineClient: the last move of a left game failed:" << reply->url().path() << "|" << reason;
            emit networkError(QStringLiteral("Your last move may not have reached %1: %2").arg(_server->name(), reason));
        });
    });
}

void OnlineClient::dropMoveRetry()
{
    _moveRetry.stop();
    if (!_retryMove.isEmpty())
        _postsInFlight.removeOne(_retryMove);
    _retryGameId.clear();
    _retryMove.clear();
    _retryEndsGame = false;
    _retryRequest = {};
}

// static
int OnlineClient::retryAfterMs(const QNetworkReply* reply)
{
    bool isNumber = false;
    const int seconds = reply->rawHeader("Retry-After").trimmed().toInt(&isNumber);
    // The player's clock runs: a longer wait than half a minute is told as a refusal.
    return isNumber && seconds >= 0 && seconds <= 30 ? seconds * 1000 : -1;
}

// LI-13: Lichess refused it (a 4xx / 5xx) or didn't answer: gameActionFailed, with Lichess's reason. Its
// success needs nothing: the game stream says what it changed.
void OnlineClient::postGameAction(const QString& gameId, const QString& action, const QString& failed)
{
    if (_offline)
        return; // screenshot mode: nothing is posted
    auto* reply = _nam.post(makeRequest(QStringLiteral("/api/board/game/") + gameId + QLatin1Char('/') + action),
                            QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, action, failed]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool authExpired = reply->property("authExpiredReported").toBool() || status == 401;
        const QString reason = authExpired ? signInExpiredMessage()
                                           : errorMessage(reply->readAll(), reply);
        qDebug() << "OnlineClient:" << action << "failed for" << gameId << "| HTTP" << status << "|" << reason;
        emit gameActionFailed(gameId, action.section(QLatin1Char('/'), 0, 0), failed + QStringLiteral(": ") + reason);
    });
}

void OnlineClient::resign(const QString& gameId)
{
    postGameAction(gameId, QStringLiteral("resign"), QStringLiteral("Resign failed"));
}

void OnlineClient::offerDraw(const QString& gameId, bool accept)
{
    postGameAction(gameId, accept ? QStringLiteral("draw/yes") : QStringLiteral("draw/no"),
                   accept ? QStringLiteral("Draw failed") : QStringLiteral("Declining the draw failed"));
}

void OnlineClient::requestTakeback(const QString& gameId, bool accept)
{
    postGameAction(gameId, accept ? QStringLiteral("takeback/yes") : QStringLiteral("takeback/no"),
                   accept ? QStringLiteral("Takeback failed") : QStringLiteral("Declining the takeback failed"));
}

void OnlineClient::abortGame(const QString& gameId)
{
    postGameAction(gameId, QStringLiteral("abort"), QStringLiteral("Abort failed"));
}

void OnlineClient::claimVictory(const QString& gameId)
{
    // On success the game stream sends gameState with status "timeout" → gameEnded.
    auto* reply = _nam.post(
        makeRequest(QStringLiteral("/api/board/game/") + gameId + QStringLiteral("/claim-victory")),
        QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            emit networkError(QStringLiteral("Claim victory failed: ")
                              + errorMessage(reply->readAll(), reply));
    });
}

// LI-08 -------------------------------------------------------------------------------------------------
// static
QString OnlineChatLine::sideOf(const QString& color)
{
    return color == QLatin1String("white") || color == QLatin1String("black") ? color : QString();
}

QList<OnlineChatLine> OnlineChatLine::fromJson(const QByteArray& body)
{
    QList<OnlineChatLine> lines;
    const auto doc = QJsonDocument::fromJson(body);
    if (!doc.isArray())
        return lines;
    for (const QJsonValue& value : doc.array()) {
        const QJsonObject line = value.toObject();
        const QString text = line.value(QStringLiteral("text")).toString();
        if (text.isEmpty())
            continue;
        const QJsonValue user = line.value(QStringLiteral("user"));
        // A name, as Lichess writes it; tolerate a user object too.
        lines.append(OnlineChatLine(user.isObject() ? user.toObject().value(QStringLiteral("name")).toString()
                                                    : user.toString(), text, line.value(QStringLiteral("color")).toString()));
    }
    return lines;
}

bool OnlineClient::startedGameHasChat() const
{
    return _server->traits().chat() && !_offline && !_white.isAi() && !_black.isAi();
}

// static
bool OnlineClient::isInvisibleMark(char32_t code)
{
    return code == 0x200B || code == 0x200E || code == 0x200F || (code >= 0x202A && code <= 0x202E)
        || (code >= 0x2060 && code <= 0x2064) || (code >= 0x2066 && code <= 0x2069) || code == 0xFEFF;
}

QString OnlineClient::chatText(const QString& text)
{
    QString kept;
    for (const char32_t code : text.toUcs4()) {
        const QChar::Category category = QChar::category(code);
        if (category != QChar::Other_Control && category != QChar::Symbol_Other && !isInvisibleMark(code))
            kept += QString::fromUcs4(&code, 1);
    }
    // LI-30: as Viger Chess keeps it (its update doc's U3), on every server: composed letters, one space for a run.
    QString line = kept.normalized(QString::NormalizationForm_C).simplified().left(ChatMaxLength);
    if (!line.isEmpty() && line.back().isHighSurrogate())
        line.chop(1); // not half of a pair
    return line.trimmed();
}

void OnlineClient::setChatAllowed(bool allowed)
{
    if (allowed == _chatAllowed)
        return;
    _chatAllowed = allowed;
    emit chatAllowedChanged();
}

void OnlineClient::sendChat(const QString& gameId, const QString& text)
{
    const QString line = chatText(text);
    if (line.isEmpty() || gameId.isEmpty() || _offline || !_chatAllowed || !_server->traits().chat())
        return;
    const QByteArray body = "room=player&text=" + QUrl::toPercentEncoding(line); // a space is %20, a plus %2B
    auto* reply = _nam.post(makeRequest(QStringLiteral("/api/board/game/") + gameId + QStringLiteral("/chat")), body);
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, line]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            emit chatSent(gameId, line);
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool authExpired = reply->property("authExpiredReported").toBool() || status == 401;
        const QString reason = authExpired ? signInExpiredMessage()
                             : status == 429 ? QStringLiteral("you are sending too fast")
                             : errorMessage(reply->readAll(), reply);
        qDebug() << "OnlineClient: chat failed for" << gameId << "| HTTP" << status << "|" << reason;
        emit chatFailed(gameId, line, QStringLiteral("Chat failed: ") + reason);
    });
}

void OnlineClient::fetchChat(const QString& gameId)
{
    if (gameId.isEmpty() || _offline || !_chatAllowed || !_server->traits().chat())
        return;
    auto* reply = _nam.get(makeRequest(QStringLiteral("/api/board/game/") + gameId + QStringLiteral("/chat")));
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError && _chatAllowed) // LI-29: not turned off meanwhile
            emit chatLoaded(gameId, OnlineChatLine::fromJson(reply->readAll()));
    });
}

void OnlineClient::createRematch()
{
    if (!canRematch()) {
        emit networkError(QStringLiteral("There is no %1 game to rematch").arg(_server->name()));
        return;
    }
    const QString color = _lastGame.playedAsWhite ? QStringLiteral("black") : QStringLiteral("white");
    if (_lastGame.opponentId.isEmpty())
        createOpenChallengeSec(_lastGame.clockLimitSec, _lastGame.clockIncrementSec, _lastGame.days,
                               color, _lastGame.variant, _lastGame.rated, _lastGame.startFen);
    else
        challengeUser(_lastGame, color);
}

void OnlineClient::seekAgain()
{
    if (!canSeekAgain()) {
        emit seekFailed(QStringLiteral("There is no quick pairing game to repeat"));
        return;
    }
    // As it was asked for, whatever game it met: one the server made casual (casualReason, LI-35), any clock, or a near
    // seek joined (LI-40).
    const QVariantMap seek = _lastGame.seek;
    if (seek.isEmpty()) { // not known: the lichess-new-opponent scene
        startSeek(_lastGame.clockLimitSec, _lastGame.clockIncrementSec, 0, _lastGame.rated, _lastGame.variant);
        return;
    }
    const bool rated     = seek.value(QStringLiteral("rated")).toBool();
    const bool allowBots = seek.value(QStringLiteral("allowBots")).toBool();
    if (seek.value(QStringLiteral("anyClock")).toBool())
        startSpeedSeek(seek.value(QStringLiteral("speed")).toString(), rated, allowBots);
    else
        startSeek(seek.value(QStringLiteral("limitSec")).toInt(), seek.value(QStringLiteral("incrementSec")).toInt(), 0,
                  rated, seek.value(QStringLiteral("variant")).toString(), allowBots);
}

void OnlineClient::challengePlayer(const QString& username, int limitSec, int incrementSec, int days, const QString& color,
                                    const QString& variant, bool rated)
{
    if (!isUsername(username)) { // it goes into the URL
        emit networkError(QStringLiteral("That isn't a %1 username").arg(_server->name()));
        return;
    }
    RematchInfo game;
    game.opponentId        = username;
    game.opponentName      = username;
    game.clockLimitSec     = limitSec;
    game.clockIncrementSec = incrementSec;
    game.days              = days;
    game.variant           = variant;
    game.rated             = rated;
    challengeUser(game, color);
}

bool OnlineClient::isUsername(const QString& text) const
{
    // /api/challenge/open and /api/challenge/ai are other calls.
    return _server->isUsername(text) && text != QLatin1String("open") && text != QLatin1String("ai");
}

void OnlineClient::challengeUser(const RematchInfo& game, const QString& color)
{
    stopDirectChallenge();
    _directOpponentName = game.opponentName;

    QUrlQuery body;
    addTimeControl(body, game.clockLimitSec, game.clockIncrementSec, game.days);
    addRated(body, game.rated, game.clockLimitSec, game.clockIncrementSec, game.days, game.startFen);
    body.addQueryItem(QStringLiteral("color"),   color);
    body.addQueryItem(QStringLiteral("variant"), game.variant);
    if (!game.startFen.isEmpty())
        body.addQueryItem(QStringLiteral("fen"), game.startFen); // a Chess960 rematch: the same position (casual only)
    // With keepAliveStream the challenge lives while this request is open, and the server ends it
    // with {"done":"accepted"|...}.
    _directKeepAlive = needsKeepAlive(game);
    if (_directKeepAlive) {
        body.addQueryItem(QStringLiteral("keepAliveStream"), QStringLiteral("true"));
        cancelSeek(); // LI-09: as createOpenChallengeSec
    }

    // Escaped: a name may have letters outside ASCII (LI-34).
    QNetworkRequest req = makeRequest(QStringLiteral("/api/challenge/")
                                      + QString::fromLatin1(QUrl::toPercentEncoding(game.opponentId)));
    req.setRawHeader("Accept", "application/x-ndjson");
    _directChallengeAccepted = false;
    _directChallengeDone     = false;
    _directChallengeReply = _nam.post(req, body.toString(QUrl::FullyEncoded).toUtf8());
    auto* reply = _directChallengeReply;

    auto httpFailed = [reply]() {
        return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400;
    };

    connect(reply, &QNetworkReply::readyRead, this, [this, reply, httpFailed]() {
        if (reply != _directChallengeReply || httpFailed())
            return; // an error body is read once, in finished()
        while (reply->canReadLine())
            handleDirectChallengeLine(reply->readLine().trimmed());
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, httpFailed]() {
        reply->deleteLater();
        if (reply != _directChallengeReply)
            return; // replaced or stopped by us
        _directChallengeReply = nullptr;

        const QByteArray rest = reply->readAll().trimmed();
        qDebug() << "OnlineClient: challenge stream finished | HTTP"
                 << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
                 << "| error:" << reply->error() << "|" << rest.left(300);

        if (httpFailed()) {
            stopWaitingForDirectChallenge();
            emit networkError(QStringLiteral("Challenge failed: ") + errorMessage(rest, reply));
            return;
        }
        if (reply->error() == QNetworkReply::NoError)
            for (const QByteArray& line : rest.split('\n'))
                handleDirectChallengeLine(line.trimmed());

        // Once accepted, the game exists: however the stream ended, waitForGameStart()
        // finds it. Without a final {"done":...} the challenge is gone (connection lost,
        // or closed early), so stop waiting instead of showing "Waiting…" forever.
        if (_directChallengeAccepted || _directChallengeDone)
            return;
        const bool wasSent = !_directChallengeId.isEmpty();
        stopWaitingForDirectChallenge();
        if (wasSent && reply->error() == QNetworkReply::NoError)
            emit challengeCanceled();
        else
            emit networkError(QStringLiteral("Challenge failed: ")
                              + (reply->error() == QNetworkReply::NoError
                                 ? QStringLiteral("no response from %1").arg(_server->name())
                                 : errorMessage(rest, reply)));
    });
}

void OnlineClient::handleDirectChallengeLine(const QByteArray& line)
{
    if (line.isEmpty())
        return; // keep-alive
    qDebug() << "OnlineClient: challenge stream line:" << line.left(300);

    const auto doc = QJsonDocument::fromJson(line);
    if (!doc.isObject())
        return;
    const QJsonObject obj = doc.object();

    const QString done = obj.value(QStringLiteral("done")).toString();
    if (!done.isEmpty()) {
        _directChallengeDone = true;
        if (done == QLatin1String("accepted")) {
            _directChallengeAccepted = true;
            checkGameReady(); // waitForGameStart() is running; probe now instead of in 3 s
            return;
        }
        // Declined, or canceled on the server side (e.g. expired). Our own cancel goes
        // through cancelChallenge(), which stops this stream before the server answers.
        directChallengeRefused(done == QLatin1String("declined"));
        return;
    }

    // First line: the created challenge (older API versions wrap it in "challenge").
    const QJsonObject challenge = obj.contains(QStringLiteral("challenge"))
        ? obj.value(QStringLiteral("challenge")).toObject() : obj;
    const QString id = challenge.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || !_directChallengeId.isEmpty())
        return;

    // The game id is the challenge id. We are the challenger, so there is nothing to accept.
    _directChallengeId = id;
    if (!_directKeepAlive)
        _directChallengeDone = true; // this request ends now, the challenge doesn't
    _currentGameId     = id;
    emit directChallengeSent(id, _directOpponentName);
    waitForGameStart(id, false);
}

void OnlineClient::directChallengeRefused(bool declined)
{
    stopWaitingForDirectChallenge();
    if (declined)
        emit challengeDeclined(_directOpponentName);
    else
        emit challengeCanceled();
}

void OnlineClient::leaveDirectChallenge()
{
    if (_directKeepAlive || _directChallengeId.isEmpty())
        return; // one with a clock lives only while we wait
    if (_currentGameId == _directChallengeId)
        _currentGameId.clear(); // its gameStart is "elsewhere" from now on: Your games
    stopWaitingForDirectChallenge();
    stopProbe();
    emit directChallengeLeft(_directOpponentName);
}

void OnlineClient::stopWaitingForDirectChallenge()
{
    _pollTimer.stop();
    _waitForGameId.clear();
    _directChallengeId.clear();
}

void OnlineClient::watchForRematch()
{
    if (!canRematch() || _lastGame.opponentId.isEmpty() || _lastGame.gameId.isEmpty())
        return; // an anonymous opponent can't offer one
    _watchingForRematch = true;
    setRematchOfferId({});
    startEventStream(); // open already while there is a token
}

// Lichess shows the opponent's rematch offer as a challenge to us: its id is the next game's id,
// rematchOf the finished game. Not stored: it reaches only an event stream open at the time.
// static
bool OnlineClient::isRematchOffer(const QJsonObject& challenge, const QString& lastGameId,
                                   const QString& username)
{
    const QString challenger = challenge.value(QStringLiteral("challenger")).toObject()
                                   .value(QStringLiteral("id")).toString();
    return !lastGameId.isEmpty()
        && challenge.value(QStringLiteral("rematchOf")).toString() == lastGameId
        && !challenge.value(QStringLiteral("id")).toString().isEmpty()
        && (username.isEmpty() || challenger != username); // the stream shows our own offers too
}

void OnlineClient::handleRematchOffer(const QString& type, const QJsonObject& challenge)
{
    if (!_watchingForRematch)
        return;
    const QString id = challenge.value(QStringLiteral("id")).toString();
    if (type == QLatin1String("challengeCanceled")) {
        if (!id.isEmpty() && id == _rematchOfferId) {
            setRematchOfferId({});
            emit rematchOfferCanceled();
        }
        return;
    }
    if (!isRematchOffer(challenge, _lastGame.gameId, _username))
        return;
    qDebug() << "OnlineClient: rematch offered" << id << "| rematch of" << _lastGame.gameId;
    setRematchOfferId(id);
    emit rematchOffered();
}

void OnlineClient::acceptRematch()
{
    const QString id = _rematchOfferId;
    if (id.isEmpty())
        return;
    cancelSeek(); // LI-09: as acceptChallenge
    stopStream(); // also withdraws our own rematch challenge, if one waits
    auto* reply = _nam.post(
        makeRequest(QStringLiteral("/api/challenge/") + id + QStringLiteral("/accept")),
        QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply, id]() {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        qDebug() << "OnlineClient: accept rematch" << id << "| HTTP"
                 << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
                 << "| body:" << body.left(200);
        if (reply->error() == QNetworkReply::NoError)
            return;
        if (_waitForGameId == id) {
            _pollTimer.stop();
            _waitForGameId.clear();
        }
        emit networkError(QStringLiteral("Rematch failed: ") + errorMessage(body, reply));
    });
    waitForGameStart(id, false); // the new game has the offer's id
}

void OnlineClient::declineRematch()
{
    if (_rematchOfferId.isEmpty())
        return;
    declineChallenge(_rematchOfferId); // also removes it from incomingChallenges
    setRematchOfferId({});
}

void OnlineClient::stopDirectChallenge()
{
    if (_directChallengeReply) {
        auto* reply = _directChallengeReply;
        _directChallengeReply = nullptr; // before abort(): its finished() handler must ignore it
        reply->abort();                  // closing the stream ends the challenge on Lichess, about 20 s later (LI-36)
    }
    _directChallengeId.clear();
}

// static
RematchInfo OnlineClient::parseRematchInfo(const QJsonObject& gameFull, const QString& username)
{
    RematchInfo info;
    info.gameId = gameFull.value(QStringLiteral("id")).toString();
    const QJsonObject white = gameFull.value(QStringLiteral("white")).toObject();
    const QJsonObject black = gameFull.value(QStringLiteral("black")).toObject();
    info.playedAsWhite = resolveIsWhite(gameFull.value(QStringLiteral("myColor")).toString(),
                                        white.value(QStringLiteral("id")).toString(), username);

    const QJsonObject opponent = info.playedAsWhite ? black : white;
    if (opponent.contains(QStringLiteral("aiLevel")))
        return info; // Lichess AI, not a person: no rematch

    // An anonymous player has no "id".
    info.opponentId   = opponent.value(QStringLiteral("id")).toString();
    info.opponentName = opponent.value(QStringLiteral("name")).toString();
    if (info.opponentName.isEmpty())
        info.opponentName = info.opponentId.isEmpty() ? QStringLiteral("Anonymous") : info.opponentId;

    const QJsonObject clock = gameFull.value(QStringLiteral("clock")).toObject();
    if (!clock.isEmpty()) {
        info.clockLimitSec     = clock.value(QStringLiteral("initial")).toInt() / 1000;
        info.clockIncrementSec = clock.value(QStringLiteral("increment")).toInt() / 1000;
    }
    else {
        info.days = gameFull.value(QStringLiteral("daysPerTurn")).toInt();
    }

    info.rated   = gameFull.value(QStringLiteral("rated")).toBool();
    if (!info.rated)
        info.casualReason = gameFull.value(QStringLiteral("casualReason")).toString();
    info.variant = variantOf(gameFull);
    if (info.variant == QLatin1String("chess960"))
        info.startFen = startFenOf(gameFull); // the owner's choice: a Chess960 rematch keeps the position (LI-01A)

    info.valid = true;
    return info;
}

void OnlineClient::stopStream()
{
    stopAll(false);
}

void OnlineClient::stopAll(bool keepAccept)
{
    ++_stops;
    setRejoiningGameId({}); // dropped, not failed: no rejoinFailed
    if (!keepAccept)
        setAcceptingId({}); // dropped: no challengeAcceptFailed
    _watchingForRematch = false;
    setRematchOfferId({});
    stopDirectChallenge();
    if (_openChallengeReply) {
        auto* reply = _openChallengeReply;
        _openChallengeReply = nullptr; // its finished() handler must ignore it
        reply->abort();
    }
    if (_acceptReply) {
        auto* reply = _acceptReply;
        _acceptReply = nullptr; // its finished() handler must not start the stream
        reply->abort();
    }
    _pollTimer.stop();
    stopProbe();
    if (_flairReply) {
        auto* reply = _flairReply;
        _flairReply = nullptr; // its finished() handler must ignore it
        reply->abort();
    }
    _waitForGameId.clear(); // the event stream stays: it belongs to the account, not to a game
    _gameStream->close();
    if (_moveRetry.isActive() && _retryEndsGame)
        sendMoveAfterLeaving(_retryRequest, _moveRetry.remainingTime());
    dropMoveRetry();
    _postsInFlight.clear();
    _currentGameId.clear();
    _lastMovesList.clear();
    _sentMoves.clear();
}

QString OnlineClient::gameIdFromUrl(const QString& urlOrId) const
{
    return _server->gameIdFromUrl(urlOrId);
}

QString OnlineClient::flairUrl(const QString& flair) const
{
    static const QRegularExpression name(QStringLiteral("^[a-z0-9][a-z0-9.-]*$"));
    if (!name.match(flair).hasMatch() || flair.contains(QLatin1String("..")))
        return {};
    return _assetBaseUrl + QStringLiteral("/assets/flair/img/") + flair + QStringLiteral(".webp");
}

// LI-11: the players' flairs aren't in gameFull: one POST /api/users with both ids (the AI has none) once
// the game has started. Only decoration: a failure is logged, the cards keep the standard avatar.
void OnlineClient::fetchPlayerFlairs()
{
    QStringList ids;
    for (const OnlinePlayer* player : { &_white, &_black })
        if (!player->id().isEmpty())
            ids << player->id();
    if (ids.isEmpty() || _offline)
        return;
    if (_flairReply) {
        auto* old = _flairReply;
        _flairReply = nullptr;
        old->abort();
    }
    QNetworkRequest req = makeRequest(QStringLiteral("/api/users"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/plain"));
    req.setTransferTimeout(10000);
    auto* reply = _nam.post(req, ids.join(QLatin1Char(',')).toUtf8());
    _flairReply = reply;
    const QString gameId = _currentGameId;
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId]() {
        reply->deleteLater();
        if (reply != _flairReply)
            return; // the game was left, or another started
        _flairReply = nullptr;
        if (gameId != _currentGameId)
            return;
        const QByteArray raw = reply->readAll();
        const auto doc = QJsonDocument::fromJson(raw);
        if (reply->error() != QNetworkReply::NoError || !doc.isArray()) {
            qDebug() << "OnlineClient: players' flairs not read:" << errorMessage(raw, reply);
            return;
        }
        bool changed = false;
        for (const QJsonValue& value : doc.array()) {
            const QJsonObject user = value.toObject();
            const QString id = user.value(QStringLiteral("id")).toString();
            const QString url = flairUrl(user.value(QStringLiteral("flair")).toString());
            for (OnlinePlayer* player : { &_white, &_black })
                if (!id.isEmpty() && player->id() == id && player->flairUrl() != url) {
                    player->setFlairUrl(url);
                    changed = true;
                }
        }
        qDebug() << "OnlineClient: players' flairs:" << _white.flairUrl() << "|" << _black.flairUrl();
        if (changed)
            emit gamePlayersChanged();
    });
}

// LI-20: the Board API's stream doesn't carry a rated game's rating changes; the game's export does, once
// Lichess has computed them, which can take a moment after the end. Not for a casual game, nor one aborted
// or never started (no change). Not stopped by stopStream(): the change is the finished game's, wanted
// also when the player has left it (its kept record).
void OnlineClient::fetchRatingChange(const QString& status)
{
    if (_offline || _currentGameId.isEmpty() || !_gameFull.value(QStringLiteral("rated")).toBool()
            || status == QLatin1String("aborted") || status == QLatin1String("noStart"))
        return;
    requestGameExport(_currentGameId, 0);
}

void OnlineClient::requestGameExport(const QString& gameId, int attempt)
{
    QTimer::singleShot(1000 << attempt, this, [this, gameId, attempt]() {
        QNetworkRequest req = makeRequest(QStringLiteral("/game/export/") + gameId
            + QStringLiteral("?moves=false&clocks=false&evals=false&opening=false"));
        req.setRawHeader("Accept", "application/json");
        req.setTransferTimeout(10000);
        auto* reply = _nam.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, attempt]() {
            reply->deleteLater();
            const QByteArray raw = reply->readAll();
            if (reply->error() == QNetworkReply::NoError && handleGameExport(gameId, raw))
                return;
            if (reply->error() != QNetworkReply::NoError)
                qDebug() << "OnlineClient: the game's export not read:" << gameId << errorMessage(raw, reply);
            if (attempt < 2)
                requestGameExport(gameId, attempt + 1);
            else
                qDebug() << "OnlineClient: no rating change for" << gameId;
        });
    });
}

bool OnlineClient::handleGameExport(const QString& gameId, const QByteArray& json)
{
    const QJsonObject players = QJsonDocument::fromJson(json).object().value(QStringLiteral("players")).toObject();
    const QJsonObject white = players.value(QStringLiteral("white")).toObject();
    const QJsonObject black = players.value(QStringLiteral("black")).toObject();
    const QString diff = QStringLiteral("ratingDiff");
    if (!white.value(diff).isDouble() || !black.value(diff).isDouble())
        return false;
    const int whiteDiff = white.value(diff).toInt();
    const int blackDiff = black.value(diff).toInt();
    qDebug() << "OnlineClient: rating change of" << gameId << ": white" << whiteDiff << "| black" << blackDiff;
    emit gameRatingChanged(gameId, whiteDiff, blackDiff);
    return true;
}

// static
OnlinePlayer OnlinePlayer::fromJson(const QJsonObject& player)
{
    OnlinePlayer p;
    p._id          = player.value(QStringLiteral("id")).toString();
    p._name        = player.value(QStringLiteral("name")).toString();
    p._title       = player.value(QStringLiteral("title")).toString(); // null when none
    p._rating      = player.value(QStringLiteral("rating")).toInt();
    p._provisional = player.value(QStringLiteral("provisional")).toBool();
    p._aiLevel     = player.value(QStringLiteral("aiLevel")).toInt();
    p._profile     = player.value(QStringLiteral("profile")).toBool();
    p._flairUrl    = player.value(QStringLiteral("flairUrl")).toString(); // not in gameFull: a kept game's (LI-14)
    if (const QJsonValue diff = player.value(QStringLiteral("ratingDiff")); diff.isDouble())
        p.setRatingDiff(diff.toInt()); // not in gameFull either: a kept game's (LI-20), named as the export names it
    return p;
}

QJsonObject OnlinePlayer::toJson() const
{
    QJsonObject o;
    if (!_id.isEmpty())       o[QStringLiteral("id")]          = _id;
    if (!_name.isEmpty())     o[QStringLiteral("name")]        = _name;
    if (!_title.isEmpty())    o[QStringLiteral("title")]       = _title;
    if (_rating > 0)          o[QStringLiteral("rating")]      = _rating;
    if (_provisional)         o[QStringLiteral("provisional")] = true;
    if (_aiLevel > 0)         o[QStringLiteral("aiLevel")]     = _aiLevel;
    if (_profile)             o[QStringLiteral("profile")]     = true;
    if (!_flairUrl.isEmpty()) o[QStringLiteral("flairUrl")]    = _flairUrl;
    if (_hasRatingDiff)       o[QStringLiteral("ratingDiff")]  = _ratingDiff;
    return o;
}

QString OnlinePlayer::name() const
{
    if (_name.isEmpty() && isAi())
        return QStringLiteral("Stockfish level %1").arg(_aiLevel); // as lichess.org names it
    return _name;
}

QString OnlinePlayer::ratingText() const
{
    if (_rating <= 0)
        return {};
    return QString::number(_rating) + (_provisional ? QStringLiteral("?") : QString());
}

// static
bool OnlineClient::resolveIsWhite(const QString& myColor, const QString& whiteId, const QString& username)
{
    if (!myColor.isEmpty())
        return myColor == QLatin1String("white");
    if (!username.isEmpty())
        return whiteId == username; // Lichess IDs and stored username are both lowercase
    return true; // last resort: unknown color, assume white
}

// static
QString OnlineClient::encryptToken(const QString& plaintext)
{
#ifdef WIN32
    const QByteArray utf8 = plaintext.toUtf8();
    DATA_BLOB dataIn;
    dataIn.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(utf8.data()));
    dataIn.cbData = static_cast<DWORD>(utf8.size());

    DATA_BLOB dataOut{};
    if (!CryptProtectData(&dataIn, nullptr, nullptr, nullptr, nullptr, 0, &dataOut))
        return {};

    const QByteArray encrypted(reinterpret_cast<const char*>(dataOut.pbData),
                                static_cast<int>(dataOut.cbData));
    LocalFree(dataOut.pbData);
    return QString::fromLatin1(encrypted.toBase64());
#else
    return QString::fromLatin1(plaintext.toUtf8().toBase64());
#endif
}

// static
QString OnlineClient::decryptToken(const QString& base64Ciphertext)
{
    if (base64Ciphertext.isEmpty()) return {};
#ifdef WIN32
    const QByteArray cipher = QByteArray::fromBase64(base64Ciphertext.toLatin1());
    DATA_BLOB dataIn;
    dataIn.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(cipher.data()));
    dataIn.cbData = static_cast<DWORD>(cipher.size());

    DATA_BLOB dataOut{};
    if (!CryptUnprotectData(&dataIn, nullptr, nullptr, nullptr, nullptr, 0, &dataOut))
        return {};

    const QString result = QString::fromUtf8(
        reinterpret_cast<const char*>(dataOut.pbData),
        static_cast<int>(dataOut.cbData));
    LocalFree(dataOut.pbData);
    return result;
#else
    return QString::fromUtf8(QByteArray::fromBase64(base64Ciphertext.toLatin1()));
#endif
}
