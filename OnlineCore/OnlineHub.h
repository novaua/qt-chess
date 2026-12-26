#pragma once
#include "onlinecore_global.h"
#include "OnlineClient.h" // complete: a Q_PROPERTY's type
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QVariantList>

class OnlineProviderPlugin;

// LI-18: the online servers the app has: one plugin each (OnlineProviderPlugin), loaded from the folder
// "online" beside the app, and a client for each (OnlineClient). QML singleton `Online`. Without a plugin there is no client:
// `available` is false and the online parts of the app are hidden, local play goes on.
class ONLINECORE_EXPORT OnlineHub : public QObject
{
	Q_OBJECT
	// The client the Online page and the rest of the app use: the one chosen (setCurrent: the Online page's
	// server switch), else the first server by its plugin's "order"; null without one.
	Q_PROPERTY(OnlineClient* current READ current NOTIFY currentChanged)
	Q_PROPERTY(bool available READ available NOTIFY currentChanged)
	// The loaded servers, in order: { id, name } each.
	Q_PROPERTY(QVariantList providers READ providers NOTIFY providersChanged)
	// LI-21: every client's challenges to the player and unfinished games together, by the servers' order, each
	// row as its client gives it (OnlineClient's incomingChallenges, ongoingGames) with its `server` id and
	// `serverName`: Home, the challenge bar and the Continue list show every server's. A client without a token
	// has none.
	Q_PROPERTY(QVariantList incomingChallenges READ incomingChallenges NOTIFY incomingChallengesChanged)
	Q_PROPERTY(QVariantList ongoingGames READ ongoingGames NOTIFY ongoingGamesChanged)
	Q_PROPERTY(bool ongoingGamesLoading READ ongoingGamesLoading NOTIFY ongoingGamesChanged) // any client's
	// The servers whose last refresh failed: { server, serverName, error } each.
	Q_PROPERTY(QVariantList ongoingGamesErrors READ ongoingGamesErrors NOTIFY ongoingGamesChanged)
	// LI-41: the look of the site of the first server, signed in to, that says one (OnlineClient::siteTheme); "" none.
	Q_PROPERTY(QString siteTheme READ siteTheme NOTIFY siteThemeChanged)
	Q_PROPERTY(QString siteThemeServer READ siteThemeServer NOTIFY siteThemeChanged) // that server's name

public:
	// What a plugin's "coreVersion" must be: raised when OnlineServer or OnlineProviderPlugin change.
	// 2: OnlineServer's profileUrl, tokenHint (LI-18 step 4); 3: its traits (step 5); 4: OnlineAuth's guests and
	// kind, servers at the account's address (step 5b); 5: chat (LI-08); 6: OnlineServer's isUsername (LI-34);
	// 7: the traits' recentGames (LI-15); 8: their retryAfter (LI-38); 9: their bots (LI-39);
	// 10: their seekWishes (LI-40); 11: their tv and siteTheme (LI-41).
	static constexpr int CoreVersion = 11;

	explicit OnlineHub(QObject* parent = nullptr);
	~OnlineHub() override;

	// Every plugin in `dir` (*.dll): its metadata first, then the DLL. Returns how many were added; what is
	// skipped is logged (another coreVersion, an id already there, no id, a DLL that doesn't load).
	int loadPlugins(const QString& dir);
	// One from code (the tests'), with the metadata its JSON would have; false when skipped, as above.
	bool addPlugin(const OnlineProviderPlugin* plugin, const QJsonObject& metadata);

	OnlineClient* current() const;
	bool available() const { return current() != nullptr; }
	// The Online page's server switch (LI-18 step 5b): the client of that server becomes current; an id not
	// loaded is kept for when it is and changes nothing now ("" the first again).
	Q_INVOKABLE void setCurrent(const QString& serverId);
	// The client of the server with that id ("lichess"); null when its plugin isn't loaded.
	Q_INVOKABLE OnlineClient* client(const QString& serverId) const;
	QList<OnlineClient*> clients() const;
	QVariantList providers() const;

	QVariantList incomingChallenges() const;
	QVariantList ongoingGames() const;
	bool ongoingGamesLoading() const;
	QVariantList ongoingGamesErrors() const;
	// Each client's list again, but one already loading (no-op without a token).
	Q_INVOKABLE void refreshOngoingGames();

	QString siteTheme() const;
	QString siteThemeServer() const;
	// Asked again (Theme: the day has changed); each client asks by itself when it gets its token.
	Q_INVOKABLE void refreshSiteTheme();

	// LI-18 step 5b: that server at `address` (OnlineServer::normalAddress, "" its plugin's default), made by its
	// plugin; null when it isn't loaded or the address isn't one. A sign-in checks a token where it will be used.
	std::shared_ptr<OnlineServer> createServer(const QString& serverId, const QString& address) const;
	// The server's client plays at `address` from now on ("" its plugin's default): another server object for
	// it when the address is another (OnlineClient::setServer). A server whose address is fixed ignores it.
	void setAddress(const QString& serverId, const QString& address);

signals:
	void currentChanged();
	void providersChanged();
	void incomingChallengesChanged();
	void ongoingGamesChanged();
	void siteThemeChanged();
	// A new challenge to the player on that server (OnlineClient::challengeReceived): the sound, the taskbar flash.
	void challengeReceived(const QString& serverId, const QString& challengeId);

private:
	struct Entry
	{
		QString       id;
		QString       name;
		int           order = 0;
		OnlineClient* client = nullptr; // a child of the hub
		const OnlineProviderPlugin* plugin = nullptr; // its servers at other addresses
	};
	// The reason a plugin with this metadata is skipped; "" when it is taken.
	QString refusal(const QJsonObject& metadata) const;
	const Entry* entry(const QString& serverId) const;
	const OnlineClient* siteThemeClient() const; // null: none has said one
	// One seek at a time across the servers: a client that starts one, or a game, ends the others' seeks.
	void endOtherSeeks(const OnlineClient* client);
	// The rows of every client, each with its server's id and name.
	QVariantList gathered(QVariantList (OnlineClient::*rows)() const) const;

	QList<Entry> _clients; // by order, then id
	QString      _currentId; // setCurrent: the chosen server
};
