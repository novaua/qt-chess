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

public:
	// What a plugin's "coreVersion" must be: raised when OnlineServer or OnlineProviderPlugin change.
	// 2: OnlineServer's profileUrl, tokenHint (LI-18 step 4); 3: its traits (step 5); 4: OnlineAuth's guests and
	// kind, servers at the account's address (step 5b).
	static constexpr int CoreVersion = 4;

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

	// LI-18 step 5b: that server at `address` (OnlineServer::normalAddress, "" its plugin's default), made by its
	// plugin; null when it isn't loaded or the address isn't one. A sign-in checks a token where it will be used.
	std::shared_ptr<OnlineServer> createServer(const QString& serverId, const QString& address) const;
	// The server's client plays at `address` from now on ("" its plugin's default): another server object for
	// it when the address is another (OnlineClient::setServer). A server whose address is fixed ignores it.
	void setAddress(const QString& serverId, const QString& address);

signals:
	void currentChanged();
	void providersChanged();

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
	// One seek at a time across the servers: a client that starts one, or a game, ends the others' seeks.
	void endOtherSeeks(const OnlineClient* client);

	QList<Entry> _clients; // by order, then id
	QString      _currentId; // setCurrent: the chosen server
};
