#pragma once
#include <QDate>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include "OnlineClient.h"
#include <functional>
#include <optional>

class OnlineAuth;
struct GameRecord;
class QJsonArray;
class QJsonObject;

// Local profiles (users.json): identity, statistics, saves and the linked online accounts (one per server).
// Writes are atomic (QSaveFile); on start a readable users.json is copied to backups/ (3 kept).
class UserManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool         hasUsers        READ hasUsers        NOTIFY usersChanged)
    Q_PROPERTY(bool         isLoggedIn      READ isLoggedIn      NOTIFY activeUserChanged)
    Q_PROPERTY(QString      activeUserName  READ activeUserName  NOTIFY activeUserChanged)
    Q_PROPERTY(QString      activeUserAvatar READ activeUserAvatar NOTIFY activeUserChanged)
    Q_PROPERTY(int          userCount       READ userCount       NOTIFY usersChanged)
    Q_PROPERTY(QVariantList users           READ users           NOTIFY usersChanged)
    Q_PROPERTY(QString      activeUserId    READ activeUserId    NOTIFY activeUserChanged)
    Q_PROPERTY(int          gamesPlayed     READ gamesPlayed     NOTIFY statsChanged)
    Q_PROPERTY(QVariantList statistics      READ statistics      NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap  totals          READ totals          NOTIFY statsChanged)
    Q_PROPERTY(QString      statsCreatedDate READ statsCreatedDate NOTIFY statsChanged)
    // LI-18: the active profile's online accounts, one per server (its plugin's id), never a token:
    // { server, address, username, kind, linked, connected, needsReconnect, ratings, kid }. kid = known to be in
    // kid mode (LI-29). connected = a token
    // the server still accepts; needsReconnect = linked once, but the token was rejected (401), can't be
    // decrypted here, or isn't there (an imported profile).
    Q_PROPERTY(QVariantList accounts        READ accounts        NOTIFY accountsChanged)
    // The account on the server the app plays on (setCurrentServer: Online.current's); every field there,
    // linked false, when the profile has none.
    Q_PROPERTY(QVariantMap  currentAccount  READ currentAccount  NOTIFY accountsChanged)
    // The server a sign-in is running for; "" when none.
    Q_PROPERTY(QString      linkingServer   READ linkingServer   NOTIFY linkingChanged)
    Q_PROPERTY(bool         hasPendingChallenge READ hasPendingChallenge NOTIFY pendingChallengeChanged)
    Q_PROPERTY(QString      pendingChallengeId  READ pendingChallengeId  NOTIFY pendingChallengeChanged)
    Q_PROPERTY(QString      pendingChallengeUrl READ pendingChallengeUrl NOTIFY pendingChallengeChanged)
    // users.json didn't parse: nothing was loaded and the file is kept until restoreFromBackup() or the next save.
    Q_PROPERTY(bool         dataDamaged      READ dataDamaged      NOTIFY usersChanged)
    Q_PROPERTY(bool         canRestoreBackup READ canRestoreBackup NOTIFY usersChanged)
    // Settings → Data: the backups that can be restored, newest first: { number, date, profiles, current }.
    // current: the same profiles as users.json now.
    Q_PROPERTY(QVariantList backups          READ backups          NOTIFY backupsChanged)

public:
    // The two save slots of versions before the games library (BL-19): read once to migrate them
    // into GameLibrary, then cleared. Nothing writes them any more.
    struct GameSaveInfo {
        bool    isSinglePlayer    = false;
        bool    playerPlaysWhite  = true;
        QString playerAvatarName  = "wizard";
        QString opponentAvatarName = "unicorn";
        QString opponentName;              // "Robot", a profile name or "Guest"; empty in older saves
        QString opponentUserId;            // the opponent's profile in a two-player game; empty = Guest
        QDate   startDate;                 // the day the game started (PGN Date); invalid in older saves
        int     computerLevel  = 0;        // vs Robot: the level played; 0 in older saves
        bool    resultRecorded = false;    // the statistics already have this game (a mate, then undo)
        int     clockLimitSec  = 0;        // the time control; 0 and 0: no clock
        int     clockIncSec    = 0;
        qint64  whiteMs        = 0;        // the time left when the game was left
        qint64  blackMs        = 0;
    };

    // One line of the statistics: the games against one opponent.
    struct Record {
        QString opponentName;              // kept so a deleted profile still has a name
        int     games  = 0;                // can be more than wins + draws + losses for older games
        int     wins   = 0;
        int     draws  = 0;
        int     losses = 0;
    };
    // Statistics keys: "computer:<level>" (level 0: before levels were recorded), "character:<id>" (BL-54: a
    // game begun against a character of the robot, also when a level went on without it), "user:<id>",
    // "guest", an online server's id ("lichess"), "earlier" (two-player games from before results were kept).
    static QString computerKey(int level) { return QStringLiteral("computer:%1").arg(level); }
    static QString characterKey(const QString& id) { return QStringLiteral("character:") + id; }
    static QString userKey(const QString& userId) { return QStringLiteral("user:") + userId; }

    static constexpr int kBackupCount = 3;
    // users.json: 2 statistics per opponent; 3 each profile's statistics signed (statsSig, BL-20). A file
    // before 3 is trusted once (its statistics signed at the next save); from 3 on, statistics that fail
    // their check are restored (restoredStatistics).
    static constexpr int kUsersVersion = 3;
    static constexpr int kExportVersion = 2; // 2: the games one signed file each (BL-20); 1: games.json

    explicit UserManager(QObject* parent = nullptr);

    bool         hasUsers()         const;
    bool         isLoggedIn()       const { return _isLoggedIn; }
    QString      activeUserId()     const { return _activeUserId; }
    QString      activeUserName()   const;
    QString      activeUserAvatar() const;
    int          userCount()        const;
    QVariantList users()            const;
    int          gamesPlayed()          const;
    QVariantList statistics()           const;
    QVariantMap  totals()               const;
    QString      statsCreatedDate()     const;
    QVariantList accounts()             const;
    QVariantMap  currentAccount()       const;
    QString      linkingServer()        const { return _auth ? _authServer : QString(); }
    bool         accountConnected(const QString& serverId) const;
    QString      accountUsername(const QString& serverId)  const;
    QString      accountAddress(const QString& serverId)   const; // where it was linked; "" without one
    QString      accountTokenEncrypted(const QString& serverId) const; // C++ only — never expose to QML
    // The active profile's token on that server, decrypted (C++ only, never QML), only for the address it
    // was linked at (a token goes only to the server that issued it); "" when not connected or for another
    // address. A token this Windows account can't decrypt (a data folder copied from another PC or Windows
    // account: it is encrypted for the account that linked it) marks the link expired: reconnect.
    QString      accountToken(const QString& serverId, const QString& address);
    bool         hasPendingChallenge()  const;
    QString      pendingChallengeId()   const;
    QString      pendingChallengeUrl()  const;
    bool         dataDamaged()          const { return _damaged; }
    bool         canRestoreBackup()     const;
    QVariantList backups()              const;

    // outcome: 1 the user won, 0 draw, -1 lost.
    void recordResult(const QString& userId, int outcome, const QString& opponentKey, const QString& opponentName);
    QMap<QString, Record> statsOf(const QString& userId) const;
    // BL-20: the profiles whose statistics failed their check when users.json (or a backup) was loaded,
    // since the last call: [{ name, rebuilt }]: restored from the newest backup whose statistics verify,
    // or (rebuilt) from the kept games when none does (Lichess and older games aren't in them). The
    // window says so (statisticsRestored, and once it is up for the load at start).
    Q_INVOKABLE QVariantList takeRestoredStatistics();
    QString nameOf(const QString& userId) const;
    QString avatarOf(const QString& userId) const; // "" when there is no such profile

    GameSaveInfo autoSaveInfo()  const;
    void         setAutoSaveInfo(const GameSaveInfo& info);
    GameSaveInfo savedGameInfo() const;
    void         setSavedGameInfo(const GameSaveInfo& info);
    void         clearAutoSaveInfo();
    void         clearSavedGameInfo();

    // The active profile's account on that server, linked at `address` (its apiUrl), with this token.
    void saveAccount(const QString& serverId, const QString& address, const QString& plainToken,
                     const QString& username, const QString& kind = QStringLiteral("user"));
    void setAccountState(const QString& serverId, const QString& username, const QVariantMap& ratings, bool kid = false); // /api/account
    // LI-29: the active profile's account there is known not to be in kid mode (false until its first /api/account).
    bool accountMayChat(const QString& serverId) const;
    void setAccountExpired(const QString& serverId);                                                    // a 401
    // LI-18: the servers a sign-in can go to (their OnlineAuth); a server not there: linking fails, said.
    void setOnlineServers(const QList<std::shared_ptr<OnlineServer>>& servers);
    // LI-18 step 5b: where a sign-in finds its server: (id, address) → that server at that address ("": where
    // its client plays now), null when there is none (OnlineHub's). Without it: setOnlineServers' at their
    // own address only.
    using ServerSource = std::function<std::shared_ptr<OnlineServer>(const QString& serverId, const QString& address)>;
    void setServerSource(const ServerSource& source) { _serverSource = source; }
    // The server whose account is currentAccount (the hub's current; "" none).
    void setCurrentServer(const QString& serverId);

    static QString usersFilePath();
    static QString backupFilePath(int n); // backups/users-<n>.json, 1 = newest

public slots:
    Q_INVOKABLE void createUser(const QString& name, const QString& avatarName);
    Q_INVOKABLE void login(const QString& userId);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void updateProfile(const QString& name, const QString& avatarName);
    // Removes the profile, its statistics and its saves. The active profile is logged out first.
    Q_INVOKABLE void deleteUser(const QString& userId);

    // Signing in to a server. linkAccount links the active profile: method "browser", "token" with the
    // token pasted, or "guest" (a new guest of the server, LI-18 step 5b); `address`: the server's, for one
    // whose traits have serverAddress ("": where its client plays now). createUserWithAccount makes a profile
    // named after the account (or logs in to the one already linked to it on that server; never for a
    // guest, every one of whom may have the same name). Ends with accountsChanged, or linkFailed;
    // cancelLink ends it silently. One sign-in at a time: a new one ends the last.
    Q_INVOKABLE void linkAccount(const QString& serverId, const QString& method, const QString& token = {},
                                 const QString& address = {});
    Q_INVOKABLE void createUserWithAccount(const QString& serverId, const QString& method = QStringLiteral("browser"),
                                           const QString& address = {});
    Q_INVOKABLE void cancelLink();
    // This PC forgets the profile's sign-in on that server (the account goes).
    Q_INVOKABLE void unlinkAccount(const QString& serverId);

    Q_INVOKABLE void savePendingChallenge(const QString& id, const QString& url);
    Q_INVOKABLE void clearPendingChallenge();

    // Export: one JSON file with the profile, statistics and both saves, never a token.
    // Returns "" or an error message.
    Q_INVOKABLE QString exportProfile(const QString& userId, const QUrl& file);
    Q_INVOKABLE QString exportFileName(const QString& userId) const; // "<name>.chessprofile"
    // Import, step 1: { error, name, conflictId, conflictName }; conflictId is set when a profile with
    // the same id or name exists.
    Q_INVOKABLE QVariantMap inspectImport(const QUrl& file) const;
    // Step 2: replace = overwrite the conflicting profile; otherwise add it with a new id (and
    // "Name (2)" when the name is taken). Returns "" or an error message.
    Q_INVOKABLE QString importProfile(const QUrl& file, bool replace);
    // BL-20 step 3: what the last successful import checked: { setAside (games that failed their check,
    // put in games/rejected/), unrated (an export from before BL-20: its games came in unrated, no
    // rating), ratingRestored (its rating.json failed its check: restored from its games), statsRebuilt
    // (its statistics didn't verify, or had no signature: rebuilt from its games) }.
    Q_INVOKABLE QVariantMap lastImport() const;

    // The newest backup that parses replaces users.json (the damaged file is kept beside it).
    Q_INVOKABLE bool restoreFromBackup();
    // users.json → backups/users-1.json now (nothing to do when the newest backup is the same).
    Q_INVOKABLE bool backupNow();
    // Backup <n> replaces users.json; the current profiles become the newest backup first. The
    // active profile stays logged in when the backup has it. A profile that exists now keeps its
    // saved-game info (the files aren't in backups) and its online accounts.
    Q_INVOKABLE bool restoreBackup(int n);

signals:
    void usersChanged();
    void activeUserChanged();
    void statsChanged();
    void accountsChanged();
    void linkingChanged();
    void linkFailed(QString serverId, QString error);
    // LI-24: the server refused the active profile's token (a 401: revoked or expired), after accountsChanged.
    void accountExpired(QString serverId);
    void pendingChallengeChanged();
    void backupsChanged();
    void statisticsRestored(); // takeRestoredStatistics() has some

private:
    // LI-18: one online account: a server's (its plugin's id), bound to the address it was linked at.
    // users.json: "accounts": [{ server, address, token (encrypted), username, kind, expired, ratings, kid }].
    struct Account {
        QString      server;            // "lichess"
        QString      address;           // the server's apiUrl when linked: the token goes only there
        QString      tokenEncrypted;    // DPAPI (OnlineClient::encryptToken); "" after an import
        QString      username;
        QString      kind = QStringLiteral("user");
        bool         expired = false;
        QVariantMap  ratings;
        std::optional<bool> kid;        // LI-29: in kid mode; none: the server hasn't said yet
        bool connected() const { return !tokenEncrypted.isEmpty() && !expired; }
    };

    struct User {
        QString      id;
        QString      name;
        QString      avatarName;
        QMap<QString, Record> stats;
        bool         statsVerified = true; // as read: statsSig fits (or a users.json from before it)
        QDate        createdDate;
        QDate        lastPlayed;
        GameSaveInfo autoSave;
        GameSaveInfo savedGame;
        QList<Account> accounts;           // at most one per server
        QString      pendingChallengeId;
        QString      pendingChallengeUrl;
    };

    QList<User> _users;
    QString     _activeUserId;
    bool        _isLoggedIn = false;
    bool        _damaged    = false;
    OnlineAuth* _auth = nullptr;      // the sign-in running
    QString     _authServer;          // its server's id
    QString     _authAddress;         // the address its account is linked at (the server's apiUrl)
    bool        _authNewUser = false; // the sign-in creates a profile
    QMap<QString, std::shared_ptr<OnlineServer>> _servers; // setOnlineServers, by id
    ServerSource _serverSource;                             // setServerSource
    QString     _currentServer;

    static QJsonArray accountsToJson(const QList<Account>& accounts, bool withTokens);
    // "accounts", else the lichess… fields of a users.json from before LI-18 step 4 (one Lichess account).
    static QList<Account> accountsFromJson(const QJsonObject& user);
    static QVariantMap accountToMap(const Account* account, const QString& serverId);
    static Account*       accountOf(User& user, const QString& serverId);
    static const Account* accountOf(const User& user, const QString& serverId);
    const Account* activeAccount(const QString& serverId) const;
    // Forgets the profile's waiting challenge (its account went); false when there was none.
    static bool dropPendingChallenge(User& user);

    QVariantList _restoredStatistics; // takeRestoredStatistics()
    QVariantMap  _lastImport;         // lastImport()

    // Without the tokens and pending challenge; with the statistics' signature (statsSig).
    static QJsonObject userToJson(const User& u);
    // signedStats: the file is of a version that signs statistics, so each user's are checked
    // (statsVerified); else they are trusted.
    static QList<User> usersFromJson(const QJsonArray& array, bool signedStats = false);
    void load(); // also recoverInterruptedImports()
    // false: not a users file. Statistics that fail their check are restored (recoverStatistics); true
    // in *restored then, and users.json is to be written.
    bool loadFrom(const QByteArray& json, bool* restored = nullptr);
    // BL-20 §3.4: the newest backup whose statistics for this profile verify; else rebuilt from the kept
    // games of every profile (vs the robot by level, Guest, the other profiles), Lichess and older lost.
    // Each profile's kept games (GameLibrary::keptRecordsOf), read once while statistics are rebuilt.
    using KeptGames = QMap<QString, QList<GameRecord>>;
    void recoverStatistics(User& u, KeptGames& kept);
    QMap<QString, Record> statisticsFromGames(const QString& userId, KeptGames& kept) const;
    void save();
    void rotateBackups(const QByteArray& json);
    void emitAllChanged(); // after a restore: every property may have changed
    bool keepDamagedFile(); // false: the damaged users.json couldn't be copied, so it must not be overwritten
    QString uniqueName(const QString& name) const; // "Name", else "Name (2)", "Name (3)", …
    // An export file: its profile (token-free), its saves and the profile here with the same id or
    // name. Returns "" or an error.
    QString readImport(const QUrl& file, User& user, QMap<QString, QByteArray>& files, const User*& conflict) const;
    // BL-29: an import is written into users/<id>.importing, then swapped in by rename (the old folder
    // to users/<id>.replaced until the profiles are saved). "" or what failed; on a failure the old
    // folder is as it was and the staging one is gone.
    static QString stageProfileFiles(const QString& staging, const QMap<QString, QByteArray>& files);
    static QString swapInProfileDir(const QString& userId, const QString& staging);
    // At load: what a crash mid-swap left (a staging folder; an old folder set aside and not put back).
    static void recoverInterruptedImports();
    // false (said with linkFailed): no such server, or `address` isn't one
    bool startAuth(const QString& serverId, bool newUser, const QString& address = {});
    std::shared_ptr<OnlineServer> serverFor(const QString& serverId, const QString& address) const;
    void startMethod(const QString& method, const QString& token); // on the sign-in startAuth made
    void finishAuth();
    User*       activeUser();
    const User* activeUser() const;
    User*       userById(const QString& id);
    const User* userById(const QString& id) const;
};
