#include "stdafx.h"
#include "UserManager.h"
#include "AppConfig.h"
#include "AvatarProvider.h"
#include "OnlineAuth.h"
#include "gamelibrary.h"
#include "gamesignature.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUuid>

static const QString kExportFormat = QStringLiteral("chessplusplus-profile");
// The per-user files an export carries (AppConfig::autoSaveFilePath / savedGameFilePath).
// The profile's files in an export. BL-20: its games are one signed file each (games/<id>.json, gameFiles())
// and its rating rating.json; games.json is the games library of BL-19 (version 1 exports, migrated by
// GameLibrary when the profile loads), and the two binary saves those of older exports.
static const QStringList kProfileFiles = { QStringLiteral("rating.json"), QStringLiteral("games.json"),
                                           QStringLiteral("chess.autosave"), QStringLiteral("chess.save") };

// An export's name of a game file: games/<id>.json, the id as GameLibrary names its files. Nothing
// else under games/ is written on import.
static bool isGameFileName(const QString& name)
{
    static const QString prefix = QStringLiteral("games/"), suffix = QStringLiteral(".json");
    return name.startsWith(prefix) && name.endsWith(suffix)
        && GameLibrary::isFileId(name.mid(prefix.size(), name.size() - prefix.size() - suffix.size()));
}

UserManager::UserManager(QObject* parent)
    : QObject(parent)
{
    load();
}

QString UserManager::usersFilePath()
{
    return AppConfig::appDataDir() + "/users.json";
}

QString UserManager::backupFilePath(int n)
{
    return AppConfig::appDataDir() + QStringLiteral("/backups/users-%1.json").arg(n);
}

// Without creating it (AppConfig's save paths do).
static QString userDir(const QString& userId)
{
    return AppConfig::appDataDir() + "/users/" + userId;
}

static QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

static QJsonObject parseObject(const QByteArray& json)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    return err.error == QJsonParseError::NoError && doc.isObject() ? doc.object() : QJsonObject();
}

// A profile's statistics in users.json (or a backup, an export) fit their signature.
static bool statsVerify(const QJsonObject& user)
{
    return GameSignature::verify(GameSignature::Kind::Statistics, user.value(QStringLiteral("stats")).toObject(),
                                 user.value(QStringLiteral("statsSig")).toString());
}

// What load() accepts as users.json: an object with a "users" array.
static bool isUsersFile(const QByteArray& json)
{
    return parseObject(json).value(QStringLiteral("users")).isArray();
}

// "Today", "Yesterday", "Oct 12", "Oct 12, 2025"; "" = never.
static QString dayText(const QDate& day)
{
    if (!day.isValid()) return {};
    const QDate today = QDate::currentDate();
    if (day == today)             return QStringLiteral("Today");
    if (day == today.addDays(-1)) return QStringLiteral("Yesterday");
    return day.toString(day.year() == today.year() ? QStringLiteral("MMM d") : QStringLiteral("MMM d, yyyy"));
}

bool UserManager::hasUsers()    const { return !_users.isEmpty(); }
int  UserManager::userCount()   const { return _users.size(); }

QString UserManager::activeUserName() const
{
    const auto* u = activeUser();
    return u ? u->name : QString();
}

QString UserManager::activeUserAvatar() const
{
    const auto* u = activeUser();
    return u ? u->avatarName : QStringLiteral("wizard");
}

QString UserManager::nameOf(const QString& userId) const
{
    const auto* u = userById(userId);
    return u ? u->name : QString();
}

QString UserManager::avatarOf(const QString& userId) const
{
    const auto* u = userById(userId);
    return u ? u->avatarName : QString();
}

QVariantList UserManager::users() const
{
    QVariantList result;
    for (const auto& u : _users) {
        QVariantMap m;
        m[QStringLiteral("id")]        = u.id;
        m[QStringLiteral("name")]      = u.name;
        m[QStringLiteral("avatarName")] = u.avatarName;
        m[QStringLiteral("avatarUrl")]  = "qrc:/app/pics/avatars/" + u.avatarName + ".png";
        QVariantList accounts; // the picker's badges: { server, username }
        for (const Account& a : u.accounts)
            accounts << QVariantMap{ { QStringLiteral("server"), a.server }, { QStringLiteral("username"), a.username } };
        m[QStringLiteral("accounts")]   = accounts;
        m[QStringLiteral("lastPlayed")]      = dayText(u.lastPlayed);
        result << m;
    }
    return result;
}

static UserManager::Record sumOf(const QMap<QString, UserManager::Record>& stats)
{
    UserManager::Record total;
    for (const auto& r : stats) {
        total.games  += r.games;
        total.wins   += r.wins;
        total.draws  += r.draws;
        total.losses += r.losses;
    }
    return total;
}

int UserManager::gamesPlayed() const
{
    const auto* u = activeUser();
    return u ? sumOf(u->stats).games : 0;
}

QVariantMap UserManager::totals() const
{
    const auto* u = activeUser();
    const Record t = u ? sumOf(u->stats) : Record{};
    return { { QStringLiteral("games"), t.games }, { QStringLiteral("wins"), t.wins },
             { QStringLiteral("draws"), t.draws }, { QStringLiteral("losses"), t.losses } };
}

// The active profile's records, in display order: the robot by level, its characters by name, people by name, Guest, the online
// servers (key: the server's id, "lichess"; kind "online"), older games. Each: { kind, level, name, games, wins,
// draws, losses }.
QVariantList UserManager::statistics() const
{
    const auto* u = activeUser();
    if (!u) return {};

    static const QStringList kindOrder = { "computer", "character", "user", "guest", "online", "earlier" };
    struct Row { int kindIndex; int level; QString name; QVariantMap map; };
    QList<Row> rows;
    for (auto it = u->stats.cbegin(); it != u->stats.cend(); ++it) {
        QString kind = it.key().section(':', 0, 0);
        if (!kindOrder.contains(kind))
            kind = QStringLiteral("online"); // an online server's games: "lichess" (LI-18 step 4)
        const QString arg  = it.key().section(':', 1);
        const int level = kind == QLatin1String("computer") ? arg.toInt() : 0;
        QString name = it->opponentName;
        if (kind == QLatin1String("user") && !nameOf(arg).isEmpty())
            name = nameOf(arg); // renamed since
        const Record& r = *it;
        rows.append({ (int)kindOrder.indexOf(kind), level, name, {
            { QStringLiteral("kind"), kind }, { QStringLiteral("level"), level },
            { QStringLiteral("name"), name }, { QStringLiteral("games"), r.games },
            { QStringLiteral("wins"), r.wins }, { QStringLiteral("draws"), r.draws },
            { QStringLiteral("losses"), r.losses } } });
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.kindIndex != b.kindIndex) return a.kindIndex < b.kindIndex;
        if (a.level != b.level) return a.level < b.level;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    QVariantList result;
    for (const auto& row : rows)
        result << row.map;
    return result;
}

QMap<QString, UserManager::Record> UserManager::statsOf(const QString& userId) const
{
    const auto* u = userById(userId);
    return u ? u->stats : QMap<QString, Record>{};
}

QVariantMap UserManager::lastImport() const
{
    return _lastImport;
}

QVariantList UserManager::takeRestoredStatistics()
{
    return std::exchange(_restoredStatistics, {});
}

bool    UserManager::hasPendingChallenge()  const { const auto* u = activeUser(); return u && !u->pendingChallengeId.isEmpty(); }
QString UserManager::pendingChallengeId()   const { const auto* u = activeUser(); return u ? u->pendingChallengeId   : QString(); }
QString UserManager::pendingChallengeUrl()  const { const auto* u = activeUser(); return u ? u->pendingChallengeUrl  : QString(); }

QString UserManager::statsCreatedDate() const
{
    const auto* u = activeUser();
    return u ? u->createdDate.toString("MMMM d, yyyy") : QString();
}

void UserManager::createUser(const QString& name, const QString& avatarName)
{
    User u;
    u.id          = QUuid::createUuid().toString(QUuid::WithoutBraces);
    u.name        = name.trimmed();
    u.avatarName  = avatarName;
    u.createdDate = QDate::currentDate();
    _users.append(u);
    save();
    emit usersChanged();
    login(u.id);
}

void UserManager::login(const QString& userId)
{
    if (!userById(userId)) return;
    cancelLink(); // a late browser sign-in must not switch or link another profile
    _activeUserId = userId;
    _isLoggedIn   = true;
    save();
    emit activeUserChanged();
    emit statsChanged();
    emit accountsChanged();
    emit pendingChallengeChanged();
}

void UserManager::logout()
{
    cancelLink();
    _isLoggedIn = false;
    // _activeUserId kept so the profile list can highlight the last user
    emit activeUserChanged();
    emit statsChanged();
}

void UserManager::updateProfile(const QString& name, const QString& avatarName)
{
    auto* u = activeUser();
    if (!u) return;
    u->name       = name.trimmed();
    u->avatarName = avatarName;
    save();
    emit activeUserChanged();
    emit usersChanged();
}

void UserManager::deleteUser(const QString& userId)
{
    const auto it = std::find_if(_users.begin(), _users.end(), [&](const User& u) { return u.id == userId; });
    if (it == _users.end()) return;
    const bool wasActive = userId == _activeUserId;
    if (wasActive) {
        cancelLink();
        _isLoggedIn = false;
        _activeUserId.clear();
    }
    _users.erase(it);
    QDir(userDir(userId)).removeRecursively();
    save();
    emit usersChanged();
    if (wasActive) {
        emit activeUserChanged();
        emit statsChanged();
        emit accountsChanged();
        emit pendingChallengeChanged();
    }
}

UserManager::GameSaveInfo UserManager::autoSaveInfo() const
{
    const auto* u = activeUser();
    return u ? u->autoSave : GameSaveInfo{};
}

void UserManager::setAutoSaveInfo(const GameSaveInfo& info)
{
    auto* u = activeUser();
    if (!u) return;
    u->autoSave   = info;
    u->lastPlayed = QDate::currentDate();
    save();
    emit usersChanged(); // last played
}

UserManager::GameSaveInfo UserManager::savedGameInfo() const
{
    const auto* u = activeUser();
    return u ? u->savedGame : GameSaveInfo{};
}

void UserManager::setSavedGameInfo(const GameSaveInfo& info)
{
    auto* u = activeUser();
    if (!u) return;
    u->savedGame = info;
    save();
}

// ── Online accounts (LI-18) ───────────────────────────────────────────────

UserManager::Account* UserManager::accountOf(User& user, const QString& serverId)
{
    for (Account& a : user.accounts)
        if (a.server == serverId)
            return &a;
    return nullptr;
}

const UserManager::Account* UserManager::accountOf(const User& user, const QString& serverId)
{
    for (const Account& a : user.accounts)
        if (a.server == serverId)
            return &a;
    return nullptr;
}

const UserManager::Account* UserManager::activeAccount(const QString& serverId) const
{
    const User* u = activeUser();
    return u ? accountOf(*u, serverId) : nullptr;
}

// static
QVariantMap UserManager::accountToMap(const Account* a, const QString& serverId)
{
    const bool connected = a && a->connected();
    return {
        { QStringLiteral("server"),         serverId },
        { QStringLiteral("address"),        a ? a->address : QString() },
        { QStringLiteral("username"),       a ? a->username : QString() },
        { QStringLiteral("kind"),           a ? a->kind : QString() },
        { QStringLiteral("linked"),         a != nullptr },
        { QStringLiteral("connected"),      connected },
        { QStringLiteral("needsReconnect"), a && !a->username.isEmpty() && !connected },
        { QStringLiteral("ratings"),        a ? a->ratings : QVariantMap() },
        { QStringLiteral("kid"),            a && a->kid.value_or(false) },
    };
}

QVariantList UserManager::accounts() const
{
    QVariantList result;
    if (const User* u = activeUser())
        for (const Account& a : u->accounts)
            result << accountToMap(&a, a.server);
    return result;
}

QVariantMap UserManager::currentAccount() const
{
    return accountToMap(activeAccount(_currentServer), _currentServer);
}

bool UserManager::accountConnected(const QString& serverId) const
{
    const Account* a = activeAccount(serverId);
    return a && a->connected();
}

bool UserManager::accountMayChat(const QString& serverId) const
{
    const Account* a = activeAccount(serverId);
    return a && !a->kid.value_or(true);
}

QString UserManager::accountUsername(const QString& serverId) const
{
    const Account* a = activeAccount(serverId);
    return a ? a->username : QString();
}

QString UserManager::accountAddress(const QString& serverId) const
{
    const Account* a = activeAccount(serverId);
    return a ? a->address : QString();
}

QString UserManager::accountTokenEncrypted(const QString& serverId) const
{
    const Account* a = activeAccount(serverId);
    return a ? a->tokenEncrypted : QString();
}

QString UserManager::accountToken(const QString& serverId, const QString& address)
{
    const Account* a = activeAccount(serverId);
    if (!a || !a->connected() || a->address != address)
        return {};
    const QString token = OnlineClient::decryptToken(a->tokenEncrypted);
    if (token.isEmpty()) {
        qWarning() << "UserManager: the" << serverId << "sign-in of" << activeUserId()
                   << "can't be decrypted here (linked on another PC or Windows account): reconnect";
        // Expired now (accountConnected() says so at once), but written and told once the caller is done:
        // the one asking (AppServices::updateTokens, on accountsChanged) isn't run again inside itself.
        accountOf(*activeUser(), serverId)->expired = true;
        QMetaObject::invokeMethod(this, [this]() {
            save();
            emit accountsChanged();
        }, Qt::QueuedConnection);
    }
    return token;
}

void UserManager::saveAccount(const QString& serverId, const QString& address, const QString& plainToken,
                              const QString& username, const QString& kind)
{
    auto* u = activeUser();
    if (!u || serverId.isEmpty()) return;
    Account* a = accountOf(*u, serverId);
    if (!a) {
        u->accounts.append(Account{});
        a = &u->accounts.last();
        a->server = serverId;
    }
    const bool another = a->username.compare(username, Qt::CaseInsensitive) != 0 || a->address != address;
    if (another) { // the ratings and the kid mode were another account's
        a->ratings.clear();
        a->kid.reset();
    }
    a->address        = address;
    a->tokenEncrypted = OnlineClient::encryptToken(plainToken);
    a->username       = username;
    a->kind           = kind;
    a->expired        = false;
    // The waiting challenge was the last account's (made on the current server): the new one can't resume it.
    const bool dropChallenge = another && serverId == _currentServer && dropPendingChallenge(*u);
    save();
    emit accountsChanged();
    emit usersChanged(); // the profile picker's account badge
    if (dropChallenge)
        emit pendingChallengeChanged();
}

void UserManager::setAccountState(const QString& serverId, const QString& username, const QVariantMap& ratings, bool kid)
{
    auto* u = activeUser();
    Account* a = u ? accountOf(*u, serverId) : nullptr;
    if (!a || a->username.compare(username, Qt::CaseInsensitive) != 0) return;
    if (a->ratings == ratings && a->username == username && a->kid == kid) return;
    a->username = username; // the server's spelling of the name
    a->ratings  = ratings;
    a->kid      = kid;
    save();
    emit accountsChanged();
}

void UserManager::setAccountExpired(const QString& serverId)
{
    auto* u = activeUser();
    Account* a = u ? accountOf(*u, serverId) : nullptr;
    if (!a || a->tokenEncrypted.isEmpty() || a->expired) return;
    a->expired = true;
    save();
    emit accountsChanged();
    emit accountExpired(serverId); // the window says so, whatever page is open (LI-24)
}

void UserManager::unlinkAccount(const QString& serverId)
{
    auto* u = activeUser();
    if (!u || !accountOf(*u, serverId)) return;
    if (_auth && _authServer == serverId)
        cancelLink();
    u->accounts.removeIf([&](const Account& a) { return a.server == serverId; });
    // The waiting challenge (made on the current server) goes with its account: a later one can't resume it.
    const bool dropChallenge = serverId == _currentServer && dropPendingChallenge(*u);
    save();
    emit accountsChanged();
    emit usersChanged();
    if (dropChallenge)
        emit pendingChallengeChanged();
}

// static
bool UserManager::dropPendingChallenge(User& user)
{
    if (user.pendingChallengeId.isEmpty() && user.pendingChallengeUrl.isEmpty())
        return false;
    user.pendingChallengeId.clear();
    user.pendingChallengeUrl.clear();
    return true;
}

void UserManager::setOnlineServers(const QList<std::shared_ptr<OnlineServer>>& servers)
{
    _servers.clear();
    for (const auto& server : servers)
        if (server)
            _servers.insert(server->id(), server);
}

void UserManager::setCurrentServer(const QString& serverId)
{
    if (_currentServer == serverId) return;
    _currentServer = serverId;
    emit accountsChanged(); // currentAccount
}

std::shared_ptr<OnlineServer> UserManager::serverFor(const QString& serverId, const QString& address) const
{
    if (_serverSource)
        return _serverSource(serverId, address);
    const std::shared_ptr<OnlineServer> server = _servers.value(serverId);
    if (server && (address.isEmpty() || OnlineServer::normalAddress(address) == server->apiUrl()))
        return server;
    return {};
}

bool UserManager::startAuth(const QString& serverId, bool newUser, const QString& address)
{
    cancelLink();
    if (!address.trimmed().isEmpty() && OnlineServer::normalAddress(address).isEmpty()) {
        emit linkFailed(serverId, QStringLiteral("\"%1\" isn't a server address, such as http://192.168.1.20:3000").arg(address.trimmed()));
        return false;
    }
    const std::shared_ptr<OnlineServer> server = serverFor(serverId, address.trimmed());
    if (!server) {
        emit linkFailed(serverId, QStringLiteral("Online play isn't available"));
        return false;
    }
    _authServer  = serverId;
    _authAddress = server->apiUrl(); // the token is bound to the address it was checked at
    _authNewUser = newUser;
    _auth = server->createAuth(this);

    connect(_auth, &OnlineAuth::loginSucceeded, this, [this](const QString& token, const QString& username, const QString& kind) {
        const QString serverId = _authServer, address = _authAddress;
        const bool newUser = _authNewUser;
        finishAuth();
        if (newUser) {
            // Signed in with an account a profile is already linked to on that server: that profile. Not a
            // guest: a new one, whatever its name.
            const bool guest = kind == QLatin1String("guest");
            const auto it = guest ? _users.cend() : std::find_if(_users.cbegin(), _users.cend(), [&](const User& u) {
                const Account* a = accountOf(u, serverId);
                return a && a->address == address && a->username.compare(username, Qt::CaseInsensitive) == 0;
            });
            if (it != _users.cend()) {
                login(it->id);
            } else {
                const auto& avatars = AvatarProvider::avatarNames();
                createUser(uniqueName(username), avatars[QRandomGenerator::global()->bounded((int)avatars.size())]);
            }
        }
        saveAccount(serverId, address, token, username, kind.isEmpty() ? QStringLiteral("user") : kind);
    });
    connect(_auth, &OnlineAuth::loginFailed, this, [this](const QString& error) {
        qDebug() << "[OnlineAuth] sign-in failed:" << error;
        const QString serverId = _authServer;
        finishAuth();
        emit linkFailed(serverId, error);
    });
    emit linkingChanged();
    return true;
}

void UserManager::finishAuth()
{
    if (!_auth) return;
    _auth->cancel();
    _auth->deleteLater();
    _auth = nullptr;
    emit linkingChanged();
}

void UserManager::linkAccount(const QString& serverId, const QString& method, const QString& token, const QString& address)
{
    if (!activeUser()) return;
    if (method == QLatin1String("token") && token.trimmed().isEmpty()) return;
    if (startAuth(serverId, false, address))
        startMethod(method, token);
}

void UserManager::createUserWithAccount(const QString& serverId, const QString& method, const QString& address)
{
    if (startAuth(serverId, true, address))
        startMethod(method, {});
}

void UserManager::startMethod(const QString& method, const QString& token)
{
    if (method == QLatin1String("token"))
        _auth->useToken(token.trimmed());
    else if (method == QLatin1String("guest"))
        _auth->startGuest();
    else
        _auth->startLogin();
}

void UserManager::cancelLink()
{
    finishAuth();
}

// static
QJsonArray UserManager::accountsToJson(const QList<Account>& accounts, bool withTokens)
{
    QJsonArray array;
    for (const Account& a : accounts) {
        QJsonObject obj;
        obj[QStringLiteral("server")]   = a.server;
        obj[QStringLiteral("address")]  = a.address;
        obj[QStringLiteral("username")] = a.username;
        obj[QStringLiteral("kind")]     = a.kind;
        if (!a.ratings.isEmpty())
            obj[QStringLiteral("ratings")] = QJsonObject::fromVariantMap(a.ratings);
        if (withTokens) {
            obj[QStringLiteral("token")] = a.tokenEncrypted;
            if (a.expired)
                obj[QStringLiteral("expired")] = true;
            if (a.kid) // LI-29: not into an export
                obj[QStringLiteral("kid")] = *a.kid;
        }
        array.append(obj);
    }
    return array;
}

// static
QList<UserManager::Account> UserManager::accountsFromJson(const QJsonObject& user)
{
    QList<Account> accounts;
    for (const auto& value : user.value(QStringLiteral("accounts")).toArray()) {
        const QJsonObject obj = value.toObject();
        Account a;
        a.server         = obj.value(QStringLiteral("server")).toString();
        a.address        = obj.value(QStringLiteral("address")).toString();
        a.tokenEncrypted = obj.value(QStringLiteral("token")).toString();
        a.username       = obj.value(QStringLiteral("username")).toString();
        a.kind           = obj.value(QStringLiteral("kind")).toString(QStringLiteral("user"));
        a.expired        = obj.value(QStringLiteral("expired")).toBool(false);
        a.ratings        = obj.value(QStringLiteral("ratings")).toObject().toVariantMap();
        if (const QJsonValue kid = obj.value(QStringLiteral("kid")); kid.isBool())
            a.kid = kid.toBool();
        const bool known = std::any_of(accounts.cbegin(), accounts.cend(),
                                       [&](const Account& b) { return b.server == a.server; });
        if (!a.server.isEmpty() && !known) // one per server
            accounts.append(a);
    }
    return accounts;
}

void UserManager::savePendingChallenge(const QString& id, const QString& url)
{
    auto* u = activeUser();
    if (!u) return;
    u->pendingChallengeId  = id;
    u->pendingChallengeUrl = url;
    save();
    emit pendingChallengeChanged();
}

void UserManager::clearPendingChallenge()
{
    auto* u = activeUser();
    if (!u) return;
    u->pendingChallengeId.clear();
    u->pendingChallengeUrl.clear();
    save();
    emit pendingChallengeChanged();
}

void UserManager::clearAutoSaveInfo()
{
    auto* u = activeUser();
    if (!u) return;
    u->autoSave = GameSaveInfo{};
    save();
}

void UserManager::clearSavedGameInfo()
{
    auto* u = activeUser();
    if (!u) return;
    u->savedGame = GameSaveInfo{};
    save();
}

void UserManager::recordResult(const QString& userId, int outcome, const QString& opponentKey, const QString& opponentName)
{
    auto* u = userById(userId);
    if (!u) return;
    Record& r = u->stats[opponentKey];
    r.opponentName = opponentName;
    r.games++;
    if (outcome > 0)       r.wins++;
    else if (outcome == 0) r.draws++;
    else                   r.losses++;
    u->lastPlayed = QDate::currentDate();
    save();
    emit usersChanged();
    if (userId == _activeUserId)
        emit statsChanged();
}

UserManager::User* UserManager::activeUser()
{
    return userById(_activeUserId);
}

const UserManager::User* UserManager::activeUser() const
{
    return userById(_activeUserId);
}

UserManager::User* UserManager::userById(const QString& id)
{
    for (auto& u : _users)
        if (u.id == id) return &u;
    return nullptr;
}

const UserManager::User* UserManager::userById(const QString& id) const
{
    for (const auto& u : _users)
        if (u.id == id) return &u;
    return nullptr;
}

// ── users.json ────────────────────────────────────────────────────────────

static QJsonObject saveInfoToJson(const UserManager::GameSaveInfo& info)
{
    QJsonObject o;
    o[QStringLiteral("isSinglePlayer")]   = info.isSinglePlayer;
    o[QStringLiteral("playerPlaysWhite")] = info.playerPlaysWhite;
    o[QStringLiteral("playerAvatarName")]  = info.playerAvatarName;
    o[QStringLiteral("opponentAvatarName")] = info.opponentAvatarName;
    o[QStringLiteral("opponentName")]       = info.opponentName;
    if (!info.opponentUserId.isEmpty())
        o[QStringLiteral("opponentUserId")] = info.opponentUserId;
    if (info.startDate.isValid())
        o[QStringLiteral("startDate")]      = info.startDate.toString(Qt::ISODate);
    if (info.computerLevel > 0)
        o[QStringLiteral("computerLevel")]  = info.computerLevel;
    if (info.resultRecorded)
        o[QStringLiteral("resultRecorded")] = true;
    if (info.clockLimitSec > 0 || info.clockIncSec > 0) {
        o[QStringLiteral("clockLimitSec")]  = info.clockLimitSec;
        o[QStringLiteral("clockIncSec")]    = info.clockIncSec;
        o[QStringLiteral("whiteMs")]        = info.whiteMs;
        o[QStringLiteral("blackMs")]        = info.blackMs;
    }
    return o;
}

static UserManager::GameSaveInfo saveInfoFromJson(const QJsonObject& o)
{
    UserManager::GameSaveInfo info;
    info.isSinglePlayer    = o.value(QStringLiteral("isSinglePlayer")).toBool(false);
    info.playerPlaysWhite  = o.value(QStringLiteral("playerPlaysWhite")).toBool(true);
    info.playerAvatarName  = o.value(QStringLiteral("playerAvatarName")).toString(QStringLiteral("wizard"));
    info.opponentAvatarName = o.value(QStringLiteral("opponentAvatarName")).toString(QStringLiteral("unicorn"));
    info.opponentName       = o.value(QStringLiteral("opponentName")).toString();
    info.opponentUserId     = o.value(QStringLiteral("opponentUserId")).toString();
    info.startDate          = QDate::fromString(o.value(QStringLiteral("startDate")).toString(), Qt::ISODate);
    info.computerLevel      = o.value(QStringLiteral("computerLevel")).toInt(0);
    info.resultRecorded     = o.value(QStringLiteral("resultRecorded")).toBool(false);
    info.clockLimitSec      = o.value(QStringLiteral("clockLimitSec")).toInt(0);
    info.clockIncSec        = o.value(QStringLiteral("clockIncSec")).toInt(0);
    info.whiteMs            = o.value(QStringLiteral("whiteMs")).toInteger(0);
    info.blackMs            = o.value(QStringLiteral("blackMs")).toInteger(0);
    return info;
}

static QJsonObject statsToJson(const QMap<QString, UserManager::Record>& stats)
{
    QJsonObject byOpponent;
    for (auto it = stats.cbegin(); it != stats.cend(); ++it) {
        byOpponent[it.key()] = QJsonObject{
            { QStringLiteral("name"),   it->opponentName },
            { QStringLiteral("games"),  it->games },
            { QStringLiteral("wins"),   it->wins },
            { QStringLiteral("draws"),  it->draws },
            { QStringLiteral("losses"), it->losses },
        };
    }
    return { { QStringLiteral("byOpponent"), byOpponent } };
}

static QMap<QString, UserManager::Record> statsFromJson(const QJsonObject& stats)
{
    QMap<QString, UserManager::Record> result;
    if (!stats.contains(QStringLiteral("byOpponent"))) {
        // Version 1 kept totals only: games, and wins/losses against the robot (level unknown).
        const int games        = stats.value(QStringLiteral("gamesPlayed")).toInt(0);
        const int humanWins    = stats.value(QStringLiteral("humanWins")).toInt(0);
        const int computerWins = stats.value(QStringLiteral("computerWins")).toInt(0);
        if (humanWins + computerWins > 0)
            result[UserManager::computerKey(0)] = { QStringLiteral("Robot"), humanWins + computerWins, humanWins, 0, computerWins };
        if (games > humanWins + computerWins)
            result[QStringLiteral("earlier")] = { QString(), games - humanWins - computerWins, 0, 0, 0 };
        return result;
    }
    const QJsonObject byOpponent = stats.value(QStringLiteral("byOpponent")).toObject();
    for (auto it = byOpponent.constBegin(); it != byOpponent.constEnd(); ++it) {
        const QJsonObject o = it.value().toObject();
        result[it.key()] = { o.value(QStringLiteral("name")).toString(), o.value(QStringLiteral("games")).toInt(),
                             o.value(QStringLiteral("wins")).toInt(),    o.value(QStringLiteral("draws")).toInt(),
                             o.value(QStringLiteral("losses")).toInt() };
    }
    return result;
}

void UserManager::recoverStatistics(User& u, KeptGames& kept)
{
    u.statsVerified = true; // as restored: signed at the next save
    for (int n = 1; n <= kBackupCount; ++n) {
        const QJsonObject root = parseObject(readFile(backupFilePath(n)));
        if (root.value(QStringLiteral("version")).toInt() < 3)
            continue; // its statistics were never signed
        for (const auto& val : root.value(QStringLiteral("users")).toArray()) {
            const QJsonObject obj = val.toObject();
            if (obj.value(QStringLiteral("id")).toString() != u.id || !statsVerify(obj))
                continue;
            u.stats = statsFromJson(obj.value(QStringLiteral("stats")).toObject());
            qWarning() << "UserManager: the statistics of" << u.id << "failed their check; restored from" << backupFilePath(n);
            _restoredStatistics.append(QVariantMap{ { QStringLiteral("name"), u.name }, { QStringLiteral("rebuilt"), false } });
            return;
        }
    }
    u.stats = statisticsFromGames(u.id, kept);
    qWarning() << "UserManager: the statistics of" << u.id << "failed their check and no backup verifies; rebuilt from the kept games";
    _restoredStatistics.append(QVariantMap{ { QStringLiteral("name"), u.name }, { QStringLiteral("rebuilt"), true } });
}

// The rows ChessConnector::recordResult made for the kept games that verify: the profile's own (vs the
// robot by level, Guest, another profile, Lichess), and the two-player games another profile kept against
// this one (the profile signed in keeps the game). Only the Lichess games that finished here have a record
// (LI-14): the others aren't rebuilt.
QMap<QString, UserManager::Record> UserManager::statisticsFromGames(const QString& userId, KeptGames& kept) const
{
    // Each profile's games read once, however many profiles are rebuilt.
    auto keptOf = [&kept](const QString& id) -> const QList<GameRecord>& {
        auto it = kept.find(id);
        if (it == kept.end())
            it = kept.insert(id, GameLibrary::keptRecordsOf(id));
        return *it;
    };
    QMap<QString, Record> stats;
    auto add = [&stats](const QString& key, const QString& name, double score) {
        Record& r = stats[key];
        r.opponentName = name;
        r.games++;
        if (score > 0.5)      r.wins++;
        else if (score < 0.5) r.losses++;
        else                  r.draws++;
    };
    auto counted = [](const GameRecord& r) { return !r.isRobots() && r.finished && r.resultRecorded && !r.result.isEmpty(); };
    for (const GameRecord& r : keptOf(userId)) {
        if (!counted(r))
            continue;
        if (r.kind == QLatin1String("computer") && !r.character.isNone()) // BL-54
            add(characterKey(r.character.id()), r.character.name(), r.playerScore());
        else if (r.kind == QLatin1String("computer"))
            add(computerKey(r.level), QStringLiteral("Robot"), r.playerScore());
        else if (r.isOnline()) // LI-14: as ChessConnector::recordResult counts it, under its server ("lichess")
            add(r.online.server(), r.online.serverName(), r.playerScore());
        else if (r.opponentUserId.isEmpty())
            add(QStringLiteral("guest"), QStringLiteral("Guest"), r.playerScore());
        else
            add(userKey(r.opponentUserId), r.opponentName, r.playerScore());
    }
    for (const User& other : _users) {
        if (other.id == userId)
            continue;
        for (const GameRecord& r : keptOf(other.id))
            if (counted(r) && r.kind == QLatin1String("local") && r.opponentUserId == userId)
                add(userKey(other.id), other.name, 1.0 - r.playerScore());
    }
    return stats;
}

QJsonObject UserManager::userToJson(const User& u)
{
    QJsonObject obj;
    obj[QStringLiteral("id")]          = u.id;
    obj[QStringLiteral("name")]        = u.name;
    obj[QStringLiteral("avatarName")]  = u.avatarName;
    obj[QStringLiteral("createdDate")] = u.createdDate.toString(Qt::ISODate);
    if (u.lastPlayed.isValid())
        obj[QStringLiteral("lastPlayed")] = u.lastPlayed.toString(Qt::ISODate);
    const QJsonObject stats = statsToJson(u.stats);
    obj[QStringLiteral("stats")]       = stats;
    obj[QStringLiteral("statsSig")]    = GameSignature::sign(GameSignature::Kind::Statistics, stats);
    obj[QStringLiteral("autoSave")]    = saveInfoToJson(u.autoSave);
    obj[QStringLiteral("savedGame")]   = saveInfoToJson(u.savedGame);
    obj[QStringLiteral("accounts")]    = accountsToJson(u.accounts, false);
    return obj;
}

QList<UserManager::User> UserManager::usersFromJson(const QJsonArray& array, bool signedStats)
{
    QList<User> users;
    for (const auto& val : array) {
        const QJsonObject obj = val.toObject();
        User u;
        u.id         = obj.value(QStringLiteral("id")).toString();
        u.name       = obj.value(QStringLiteral("name")).toString();
        u.avatarName = obj.value(QStringLiteral("avatarName")).toString(QStringLiteral("wizard"));
        u.createdDate = QDate::fromString(obj.value(QStringLiteral("createdDate")).toString(), Qt::ISODate);
        if (!u.createdDate.isValid()) u.createdDate = QDate::currentDate();
        u.lastPlayed  = QDate::fromString(obj.value(QStringLiteral("lastPlayed")).toString(), Qt::ISODate);
        u.stats       = statsFromJson(obj.value(QStringLiteral("stats")).toObject());
        u.statsVerified = !signedStats || statsVerify(obj);
        u.autoSave              = saveInfoFromJson(obj.value(QStringLiteral("autoSave")).toObject());
        u.savedGame             = saveInfoFromJson(obj.value(QStringLiteral("savedGame")).toObject());
        u.accounts              = accountsFromJson(obj);
        u.pendingChallengeId    = obj.value(QStringLiteral("pendingChallengeId")).toString();
        u.pendingChallengeUrl   = obj.value(QStringLiteral("pendingChallengeUrl")).toString();
        if (!u.id.isEmpty() && !u.name.isEmpty())
            users.append(u);
    }
    return users;
}

bool UserManager::loadFrom(const QByteArray& json, bool* restored)
{
    if (!isUsersFile(json))
        return false;
    const QJsonObject root = parseObject(json);
    const QJsonArray users = root.value(QStringLiteral("users")).toArray();
    // Before version 3 nothing was signed: trusted once (BL-20 §3.5), signed when it is next written
    // (load() writes it at once). Not when a profile already has signed files: this app wrote version 3
    // there, so an older one is a way around the check (review of #187-#190).
    bool signedStats = root.value(QStringLiteral("version")).toInt() >= 3;
    for (const auto& val : users)
        signedStats = signedStats || GameLibrary::hasSignedFiles(val.toObject().value(QStringLiteral("id")).toString());
    _users = usersFromJson(users, signedStats);
    bool any = false;
    KeptGames kept;
    for (User& u : _users) {
        if (!u.statsVerified) {
            recoverStatistics(u, kept);
            any = true;
        }
    }
    if (restored)
        *restored = any;
    _activeUserId = root.value(QStringLiteral("activeUserId")).toString();
    // One profile: straight in. Several: the profile list asks who is playing.
    _isLoggedIn = userById(_activeUserId) && _users.size() == 1;
    return true;
}

void UserManager::load()
{
    recoverInterruptedImports();
    if (!QFile::exists(usersFilePath()))
        return; // first run
    const QByteArray json = readFile(usersFilePath());
    bool restored = false;
    if (!loadFrom(json, &restored)) {
        qWarning() << "UserManager: users.json can't be read; it is kept until a restore or the next save";
        _damaged = true;
        return;
    }
    if (restored) {
        save(); // the restored statistics, signed; that file is the backup, not the one that failed
        rotateBackups(readFile(usersFilePath()));
        return;
    }
    rotateBackups(json);
    // A file from before the statistics were signed, trusted this once: signed now, so it is never
    // trusted again (once this profile's games are signed files, an older file isn't: loadFrom).
    if (parseObject(json).value(QStringLiteral("version")).toInt() < kUsersVersion)
        save();
}

// backups/users-1.json is the newest. An unchanged file isn't copied again, so the older copies stay.
void UserManager::rotateBackups(const QByteArray& json)
{
    if (readFile(backupFilePath(1)) == json)
        return;
    QFile::remove(backupFilePath(kBackupCount));
    for (int n = kBackupCount - 1; n >= 1; --n)
        QFile::rename(backupFilePath(n), backupFilePath(n + 1));
    AppConfig::writeFileAtomically(backupFilePath(1), json);
    emit backupsChanged();
}

QVariantList UserManager::backups() const
{
    QVariantList list;
    // The profiles, not who was logged in: a restore keeps the active profile.
    const QJsonValue current = parseObject(readFile(usersFilePath())).value(QStringLiteral("users"));
    for (int n = 1; n <= kBackupCount; ++n) {
        const QJsonValue users = parseObject(readFile(backupFilePath(n))).value(QStringLiteral("users"));
        if (!users.isArray())
            continue;
        QStringList names;
        for (const auto& u : usersFromJson(users.toArray()))
            names.append(u.name);
        const QDateTime saved = QFileInfo(backupFilePath(n)).lastModified();
        list.append(QVariantMap{
            { QStringLiteral("number"),   n },
            { QStringLiteral("date"),     dayText(saved.date()) + QStringLiteral(", ")
                                          + QLocale().toString(saved.time(), QLocale::ShortFormat) },
            { QStringLiteral("profiles"), names },
            { QStringLiteral("current"),  users == current },
        });
    }
    return list;
}

bool UserManager::backupNow()
{
    const QByteArray json = readFile(usersFilePath());
    if (_damaged || !isUsersFile(json))
        return false;
    rotateBackups(json);
    return readFile(backupFilePath(1)) == json;
}

bool UserManager::restoreBackup(int n)
{
    if (n < 1 || n > kBackupCount)
        return false;
    const QByteArray json = readFile(backupFilePath(n));
    if (!isUsersFile(json))
        return false;
    if (_damaged) {
        if (!keepDamagedFile())
            return false;
    } else {
        const QByteArray current = readFile(usersFilePath());
        if (isUsersFile(current))
            rotateBackups(current);
    }

    const QString userId = _activeUserId;
    const bool wasLoggedIn = _isLoggedIn;
    const QList<User> before = _users;
    bool restored = false;
    loadFrom(json, &restored);
    // What belongs to this PC now stays: the save files on disk weren't restored, and an online
    // sign-in removed since the backup must not come back.
    for (User& u : _users) {
        for (const User& now : before) {
            if (now.id != u.id)
                continue;
            u.autoSave              = now.autoSave;
            u.savedGame             = now.savedGame;
            u.accounts              = now.accounts;
            u.pendingChallengeId    = now.pendingChallengeId;
            u.pendingChallengeUrl   = now.pendingChallengeUrl;
        }
    }
    if (wasLoggedIn && userById(userId)) {
        _activeUserId = userId;
        _isLoggedIn = true;
    }
    save();
    qInfo() << "UserManager: restored users.json from backup" << n;
    emitAllChanged();
    if (restored)
        emit statisticsRestored();
    return true;
}

bool UserManager::canRestoreBackup() const
{
    if (!_damaged) return false;
    for (int n = 1; n <= kBackupCount; ++n)
        if (isUsersFile(readFile(backupFilePath(n))))
            return true;
    return false;
}

// users.damaged-<time>.json: never overwrite a file the user may still want to recover. A copy, so
// a locked users.json doesn't matter; if even the copy fails, the caller must not write users.json.
bool UserManager::keepDamagedFile()
{
    if (!_damaged) return true;
    const QString base = AppConfig::appDataDir() + "/users.damaged-"
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss"));
    QString target = base + ".json";
    for (int n = 2; QFile::exists(target); ++n)
        target = base + QStringLiteral("-%1.json").arg(n);
    if (!QFile::copy(usersFilePath(), target)) {
        qWarning() << "UserManager: can't keep the damaged users.json as" << target << "- not overwriting it";
        return false;
    }
    _damaged = false;
    return true;
}

void UserManager::emitAllChanged()
{
    emit usersChanged();
    emit activeUserChanged();
    emit statsChanged();
    emit accountsChanged();
    emit pendingChallengeChanged();
}

bool UserManager::restoreFromBackup()
{
    for (int n = 1; n <= kBackupCount; ++n) {
        const QByteArray json = readFile(backupFilePath(n));
        if (!isUsersFile(json))
            continue;
        if (!keepDamagedFile())
            return false;
        bool restored = false;
        loadFrom(json, &restored);
        if (restored)
            save(); // its statistics restored, signed
        else
            AppConfig::writeFileAtomically(usersFilePath(), json);
        qInfo() << "UserManager: restored users.json from" << backupFilePath(n);
        emitAllChanged();
        if (restored)
            emit statisticsRestored();
        return true;
    }
    return false;
}

void UserManager::save()
{
    if (!keepDamagedFile()) // the user went on without restoring
        return;

    QJsonArray usersArray;
    for (const auto& u : _users) {
        QJsonObject obj = userToJson(u);
        obj[QStringLiteral("accounts")] = accountsToJson(u.accounts, true);
        obj[QStringLiteral("pendingChallengeId")]  = u.pendingChallengeId;
        obj[QStringLiteral("pendingChallengeUrl")] = u.pendingChallengeUrl;
        usersArray.append(obj);
    }

    QJsonObject root;
    root[QStringLiteral("version")]      = kUsersVersion;
    root[QStringLiteral("activeUserId")] = _activeUserId;
    root[QStringLiteral("users")]        = usersArray;

    AppConfig::writeFileAtomically(usersFilePath(), QJsonDocument(root).toJson());
    emit backupsChanged(); // which backup is "the same as now" may have changed
}

// ── Export / import ───────────────────────────────────────────────────────

QString UserManager::exportFileName(const QString& userId) const
{
    QString name = nameOf(userId);
    name.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]")), QStringLiteral("_"));
    name = name.trimmed();
    return (name.isEmpty() ? QStringLiteral("profile") : name) + QStringLiteral(".chessprofile");
}

QString UserManager::exportProfile(const QString& userId, const QUrl& file)
{
    const auto* u = userById(userId);
    if (!u) return QStringLiteral("There is no such profile");
    if (!file.isLocalFile()) return QStringLiteral("Choose a file on this computer");

    QElapsedTimer timer;
    timer.start();
    QJsonObject files;
    QStringList names = kProfileFiles;
    for (const auto& game : QDir(userDir(userId) + "/games").entryList({ QStringLiteral("*.json") }, QDir::Files))
        names.append(QStringLiteral("games/") + game); // signed as they are: they verify on import (BL-20)
    for (const auto& name : names) {
        QFile f(userDir(userId) + "/" + name);
        if (!f.exists())
            continue; // a file the profile doesn't have (no rating yet, no old save)
        // BL-29: one that is there but can't be read (locked) fails the export, not left out unsaid.
        if (!f.open(QIODevice::ReadOnly))
            return QStringLiteral("Couldn't read %1: %2").arg(name, f.errorString());
        const QByteArray data = f.readAll();
        if (!data.isEmpty())
            files[name] = QString::fromLatin1(data.toBase64());
    }
    const QJsonObject root{
        { QStringLiteral("format"),   kExportFormat },
        { QStringLiteral("version"),  kExportVersion },
        { QStringLiteral("exported"), QDateTime::currentDateTime().toString(Qt::ISODate) },
        { QStringLiteral("profile"),  userToJson(*u) },
        { QStringLiteral("files"),    files },
    };
    QString error;
    if (!AppConfig::writeFileAtomically(file.toLocalFile(), QJsonDocument(root).toJson(), &error))
        return QStringLiteral("Couldn't save the file: ") + error;
    qInfo() << "[Timing] profile export:" << files.size() << "files," << timer.elapsed() << "ms";
    return {};
}

// The profile in an export file, with its saves (file name → contents). Returns "" or an error.
static QString readExport(const QUrl& file, QJsonObject& profile, QMap<QString, QByteArray>& files)
{
    if (!file.isLocalFile()) return QStringLiteral("Choose a file on this computer");
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) return QStringLiteral("Couldn't open the file: ") + f.errorString();
    const QJsonObject root = parseObject(f.readAll());
    if (root.value(QStringLiteral("format")).toString() != kExportFormat)
        return QStringLiteral("This isn't a Chess++ profile");
    if (root.value(QStringLiteral("version")).toInt() > UserManager::kExportVersion)
        return QStringLiteral("This profile comes from a newer Chess++; update the app to import it");
    profile = root.value(QStringLiteral("profile")).toObject();
    if (profile.value(QStringLiteral("id")).toString().isEmpty() || profile.value(QStringLiteral("name")).toString().trimmed().isEmpty())
        return QStringLiteral("The profile in this file is incomplete");
    const QJsonObject filesObj = root.value(QStringLiteral("files")).toObject();
    for (auto it = filesObj.begin(); it != filesObj.end(); ++it) // only these names: nothing else is written
        if (kProfileFiles.contains(it.key()) || isGameFileName(it.key()))
            files[it.key()] = QByteArray::fromBase64(it.value().toString().toLatin1());
    return {};
}

QString UserManager::readImport(const QUrl& file, User& user, QMap<QString, QByteArray>& files,
    const User*& conflict) const
{
    QJsonObject profile;
    const QString error = readExport(file, profile, files);
    if (!error.isEmpty())
        return error;
    // Through the users.json reader, so an import gets the same defaults and migrations; its statistics
    // checked (statsVerified: an export from before BL-20 has no signature).
    const QList<User> read = usersFromJson(QJsonArray{ profile }, true);
    if (read.isEmpty())
        return QStringLiteral("The profile in this file is incomplete");
    user = read.first();
    user.name = user.name.trimmed();
    conflict = userById(user.id);
    for (const auto& u : _users)
        if (!conflict && u.name.compare(user.name, Qt::CaseInsensitive) == 0)
            conflict = &u;
    return {};
}

QVariantMap UserManager::inspectImport(const QUrl& file) const
{
    User user;
    QMap<QString, QByteArray> files;
    const User* conflict = nullptr;
    const QString error = readImport(file, user, files, conflict);
    if (!error.isEmpty())
        return { { QStringLiteral("error"), error } };
    return { { QStringLiteral("error"), QString() }, { QStringLiteral("name"), user.name },
             { QStringLiteral("conflictId"),   conflict ? conflict->id   : QString() },
             { QStringLiteral("conflictName"), conflict ? conflict->name : QString() } };
}

QString UserManager::uniqueName(const QString& name) const
{
    auto taken = [this](const QString& candidate) {
        return std::any_of(_users.cbegin(), _users.cend(),
            [&](const User& u) { return u.name.compare(candidate, Qt::CaseInsensitive) == 0; });
    };
    QString result = name;
    for (int n = 2; taken(result); ++n)
        result = QStringLiteral("%1 (%2)").arg(name).arg(n);
    return result;
}

QString UserManager::importProfile(const QUrl& file, bool replace)
{
    User imported;
    QMap<QString, QByteArray> files;
    const User* conflict = nullptr;
    const QString error = readImport(file, imported, files, conflict);
    if (!error.isEmpty())
        return error;
    for (Account& a : imported.accounts) {
        a.tokenEncrypted.clear(); // never a token through an export, even one written into the file
        a.kid.reset();            // LI-29: the server says, not the file
        a.expired = false;        // no token: the profile asks to reconnect
    }
    QElapsedTimer timer;
    timer.start();

    const QString conflictId = conflict ? conflict->id : QString();
    const bool replacing = replace && !conflictId.isEmpty();
    if (replacing) {
        if (_isLoggedIn && conflictId == _activeUserId)
            return QStringLiteral("This profile is in use. Switch user first, then import it.");
        imported.id = conflictId;
    } else {
        imported.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        imported.name = uniqueName(imported.name);
    }
    // BL-20 step 3: the games and the rating checked before they are written (GameLibrary::checkImport).
    const GameLibrary::ImportCheck check = GameLibrary::checkImport(files);
    // BL-29: written beside the profile and swapped in whole; nothing (the old folder, the profiles)
    // changes before every file is written.
    const QString staging = userDir(imported.id) + QStringLiteral(".importing");
    QString failed = stageProfileFiles(staging, files);
    if (failed.isEmpty())
        failed = swapInProfileDir(imported.id, staging);
    if (!failed.isEmpty()) {
        qWarning() << "UserManager: import of" << imported.name << "failed, nothing changed |" << failed;
        return failed;
    }
    if (replacing)
        *userById(conflictId) = imported;
    else
        _users.append(imported);
    // Statistics that don't verify (edited, or an export from before BL-20): rebuilt from its games.
    const bool statsRebuilt = !imported.statsVerified;
    if (statsRebuilt) {
        User* u = userById(imported.id);
        KeptGames kept;
        u->stats = statisticsFromGames(imported.id, kept);
        u->statsVerified = true;
        qWarning() << "UserManager: the imported statistics of" << imported.name << "failed their check; rebuilt from its games";
    }
    _lastImport = QVariantMap{
        { QStringLiteral("setAside"),       check.setAside },
        { QStringLiteral("unrated"),        check.unrated },
        { QStringLiteral("ratingRestored"), check.ratingRestored },
        { QStringLiteral("statsRebuilt"),   statsRebuilt },
    };
    save();
    QDir(userDir(imported.id) + QStringLiteral(".replaced")).removeRecursively(); // the old one, now replaced
    qInfo() << "[Timing] profile import:" << files.size() << "files," << timer.elapsed() << "ms";
    emit usersChanged();
    if (imported.id == _activeUserId) {
        emit activeUserChanged();
        emit statsChanged();
        emit accountsChanged();
    }
    return {};
}

QString UserManager::stageProfileFiles(const QString& staging, const QMap<QString, QByteArray>& files)
{
    QDir dir(staging);
    if (dir.exists() && !dir.removeRecursively())
        return QStringLiteral("Couldn't write the profile: an earlier import's files are in use");
    if (!QDir().mkpath(staging))
        return QStringLiteral("Couldn't write the profile: its folder can't be made");
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        QString error;
        // Not flushed one by one (3 s for 500 games on an SSD with Defender): the staging folder only
        // counts once all are written and it is swapped in; the .chessprofile is still there (BL-29).
        if (!AppConfig::writeFileUnflushed(staging + "/" + it.key(), it.value(), &error)) {
            dir.removeRecursively();
            return QStringLiteral("Couldn't write the profile (%1): %2").arg(it.key(), error);
        }
    }
    return {};
}

QString UserManager::swapInProfileDir(const QString& userId, const QString& staging)
{
    const QString target = userDir(userId);
    const QString aside = target + QStringLiteral(".replaced");
    QDir().rmdir(target); // an empty folder (nothing kept yet) is no profile to set aside
    const bool hadFolder = QFileInfo::exists(target);
    if (hadFolder) {
        QDir(aside).removeRecursively(); // a leftover recoverInterruptedImports() kept
        if (!QDir().rename(target, aside)) {
            QDir(staging).removeRecursively();
            return QStringLiteral("Couldn't replace the profile: one of its files is in use. Close what uses it and try again.");
        }
    }
    if (!QDir().rename(staging, target)) {
        if (hadFolder)
            QDir().rename(aside, target);
        QDir(staging).removeRecursively();
        return QStringLiteral("Couldn't write the profile: its folder can't be replaced");
    }
    return {};
}

void UserManager::recoverInterruptedImports()
{
    const QDir users(AppConfig::appDataDir() + QStringLiteral("/users"));
    for (const QString& name : users.entryList({ QStringLiteral("*.importing") }, QDir::Dirs | QDir::NoDotAndDotDot)) {
        qWarning() << "UserManager: an interrupted import's files removed |" << name;
        QDir(users.filePath(name)).removeRecursively();
    }
    const QString suffix = QStringLiteral(".replaced");
    for (const QString& name : users.entryList({ QStringLiteral("*") + suffix }, QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString target = users.filePath(name.chopped(suffix.size()));
        if (!QFileInfo::exists(target)) {
            qWarning() << "UserManager: a profile set aside by an interrupted import put back |" << name;
            QDir().rename(users.filePath(name), target);
        } else {
            qWarning() << "UserManager: a replaced profile's old files kept aside |" << users.filePath(name);
        }
    }
}
