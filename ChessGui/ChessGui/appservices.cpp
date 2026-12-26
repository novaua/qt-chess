#include "stdafx.h"

#include "appservices.h"

#include "AppInfo.h"
#include "AvatarProvider.h"
#include "OnlineHub.h"
#include "UserManager.h"
#include "broadcastserver.h"
#include "characterlist.h"
#include "chessconnector.h"
#include "enginedownloads.h"
#include "enginelist.h"
#include "gameclock.h"
#include "gamelibrary.h"
#include "layoutgate.h"

#include "recentgames.h"
#include <QCoreApplication>
#include <QTimer>
#include <utility>
#include <QtQml/qqml.h>

AppServices::AppServices(QObject* owner, bool offline, const QString& pluginDir)
	: _connector(new ChessConnector(owner))
	, _avatarProvider(new AvatarProvider(owner))
	, _userManager(new UserManager(owner))
	, _onlineHub(new OnlineHub(owner))
	, _recentGames(new RecentGames(_onlineHub, owner))
	, _appInfo(new AppInfo(owner))
	, _gameLibrary(new GameLibrary(owner))
	, _engines(new EngineList(owner))
	, _engineDownloads(new EngineDownloads(_engines, owner))
	, _characters(new CharacterList(_engines, owner))
	, _broadcast(new BroadcastServer([connector = _connector]() { return connector->broadcastState(); }, owner))
{
	_engineDownloads->setOffline(offline);
	wireBroadcast();
	_appInfo->setEngines(_engines);   // BL-06: the engine the robot uses now
	_connector->setEngines(_engines); // a robot game or an analysis takes it when it starts
	_connector->setCharacters(_characters);
	_connector->setAvatarProvider(_avatarProvider);
	_connector->setUserManager(_userManager);
	_connector->setGameLibrary(_gameLibrary);
	_gameLibrary->setUserManager(_userManager); // the active profile's games (and the old saves migrated)

	// LI-18: the online servers are plugins; without one, the app plays locally only.
	_onlineHub->loadPlugins(pluginDir);
	for (OnlineClient* client : _onlineHub->clients())
		client->setOffline(offline);
	_connector->setOnlineHub(_onlineHub);
	_connector->setRecentGames(_recentGames);
	// A profile has an account per server (LI-18 step 4): each signs in through its server, at the address
	// the player gives for a server that has one (step 5b), and its token goes to that server's client only
	// (updateTokens).
	_userManager->setServerSource([hub = _onlineHub](const QString& serverId, const QString& address) {
		if (address.isEmpty()) {
			OnlineClient* client = hub->client(serverId);
			return client ? client->sharedServer() : std::shared_ptr<OnlineServer>();
		}
		return hub->createServer(serverId, address);
	});
	_userManager->setCurrentServer(_onlineHub->current() ? _onlineHub->current()->server().id() : QString());
	QObject::connect(_onlineHub, &OnlineHub::currentChanged, _userManager, [hub = _onlineHub, um = _userManager]() {
		um->setCurrentServer(hub->current() ? hub->current()->server().id() : QString());
	});
}

// Whatever changes what the board shows, or who plays. The clock only when it starts, stops or changes sides: a
// viewer's page counts by itself.
void AppServices::wireBroadcast()
{
	for (auto signal : { &ChessConnector::moveHistoryChanged, &ChessConnector::gameInfoChanged,
	                     &ChessConnector::lastMoveChanged, &ChessConnector::reviewStateChanged, &ChessConnector::playerPlaysWhiteChanged,
	                     &ChessConnector::isOnlineGameChanged })
		QObject::connect(_connector, signal, _broadcast, &BroadcastServer::update);
	// A result at once; its clearing (a game being left or set up is half empty then) as any other change.
	QObject::connect(_connector, &ChessConnector::gameResultChanged, _broadcast, [connector = _connector, broadcast = _broadcast]() {
		if (connector->gameResult().isEmpty())
			broadcast->update();
		else
			broadcast->updateAtOnce();
	});
	QObject::connect(_connector->clock(), &GameClock::changed, _broadcast,
		[clock = _connector->clock(), broadcast = _broadcast, before = 0]() mutable {
			const int now = !clock->enabled() ? 0 : clock->whiteRunning() ? 1 : clock->blackRunning() ? 2 : 3;
			if (std::exchange(before, now) != now)
				broadcast->update();
		});
}

// static
QString AppServices::defaultPluginDir()
{
	return QCoreApplication::applicationDirPath() + QStringLiteral("/online");
}

void AppServices::start()
{
	// engines.json read now; the engines looked for once the event loop runs (BL-25): the Analyse buttons
	// are enabled only for one that answered, from the first game page on.
	_engines->start();
	_engineDownloads->start(); // deletes what a crash left; asks nothing

	QObject::connect(_userManager, &UserManager::activeUserChanged, &_guard, [this]() {
		_avatarProvider->setPlayerFromUser(_userManager->activeUserAvatar());
		updateTokens();
	});
	QObject::connect(_userManager, &UserManager::accountsChanged, &_guard, [this]() { updateTokens(); });
	updateTokens(); // load() sets the active user silently: seed the tokens now

	auto* users = _userManager;
	for (OnlineClient* client : _onlineHub->clients()) {
		const QString serverId = client->server().id();
		QObject::connect(client, &OnlineClient::accountFetched, users, [users, serverId](const QString& username, const QVariantMap& ratings, bool kid) {
			users->setAccountState(serverId, username, ratings, kid);
		});
		QObject::connect(client, &OnlineClient::authExpired, users, [users, serverId]() { users->setAccountExpired(serverId); });
	}
	// An online game left unfinished (Home, switch user) is now one of the ongoing games (LI-04).
	auto* connector = _connector;
	for (OnlineClient* client : _onlineHub->clients()) {
		QObject::connect(connector, &ChessConnector::isOnlineGameChanged, client, [connector, client]() {
			if (!connector->isOnlineGame())
				client->refreshOngoingGames();
		});
		QObject::connect(client, &OnlineClient::gameEnded, client, [client]() {
			QTimer::singleShot(3000, client, [client]() {
				client->refreshAccount();      // the new rating
				client->refreshOngoingGames(); // that game is no longer ongoing
			});
		});
		// LI-29: kid mode may have been turned on or off since the last answer, or that one never came: the chat follows.
		QObject::connect(client, &OnlineClient::gameStarted, client, [client]() { client->refreshAccount(); });
		// LI-20: the server has computed a rated game's rating changes: the profile's ratings now are current.
		QObject::connect(client, &OnlineClient::gameRatingChanged, client, [client]() { client->refreshAccount(); });
		// LI-36: the window is gone by now, so the wait for the server's answer isn't seen.
		QObject::connect(qApp, &QCoreApplication::aboutToQuit, client, [client]() { client->withdrawChallengeOnQuit(); });
	}
}

void AppServices::registerQmlTypes() const
{
	// QML: `import ChessPlusPlus`, then e.g. ChessConnector.startLocalGame(…), UserManager.login(…).
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "ChessConnector", _connector);
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "AvatarProvider", _avatarProvider);
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "UserManager", _userManager);
	// LI-18: the online servers; Online.current is the client the app plays on (null without a plugin).
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "Online", _onlineHub);
	qmlRegisterUncreatableType<OnlineClient>("ChessPlusPlus", 1, 0, "OnlineClient", QStringLiteral("Online.current"));
	qmlRegisterUncreatableType<OnlineServer>("ChessPlusPlus", 1, 0, "OnlineServer", QStringLiteral("a client's server"));
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "AppInfo", _appInfo);
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "GameLibrary", _gameLibrary); // BL-19
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "RecentGames", _recentGames); // LI-15
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "Engines", _engines);         // BL-06
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "EngineDownloads", _engineDownloads); // BL-53
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "Characters", _characters);   // BL-54
	qmlRegisterSingletonInstance("ChessPlusPlus", 1, 0, "Broadcast", _broadcast);     // BL-22
	qmlRegisterType<LayoutGate>("ChessPlusPlus", 1, 0, "LayoutGate"); // BL-11
}

// Each client gets the active profile's token on its server, only when the account was linked at that
// server's address (none while it is expired, nor for a server without an account). A new token: fetch
// the account for the ratings; a 401 on any call, or a token this Windows account can't decrypt
// (UserManager::accountToken), marks the link expired.
void AppServices::updateTokens()
{
	for (OnlineClient* client : _onlineHub->clients()) {
		// A server whose address is the player's: the client plays where the account was linked, else at the
		// plugin's default (LI-18 step 5b). Another address is another server: what it had went with it.
		if (client->server().traits().serverAddress()) {
			const OnlineServer* before = client->serverObject();
			_onlineHub->setAddress(client->server().id(), _userManager->accountAddress(client->server().id()));
			if (client->serverObject() != before)
				_lastTokens.remove(client); // setServer cleared its token
		}
		const OnlineServer& server = client->server();
		const QString token = _userManager->accountToken(server.id(), server.apiUrl());
		client->setUsername(_userManager->accountUsername(server.id()));
		client->setChatAllowed(_userManager->accountMayChat(server.id())); // LI-29: kid mode has no chat
		if (token == _lastTokens.value(client)) // "" at first: nothing to clear
			continue;
		_lastTokens.insert(client, token);
		client->setToken(token);
		if (!token.isEmpty()) { // each does nothing offline (setOffline)
			client->refreshAccount();
			client->refreshOngoingGames(); // LI-04: Continue and the Online page
			client->startEventStream();    // BL-10: challenges, games started elsewhere
			client->loadSiteTheme();       // LI-41: the look Automatic follows it
		}
	}
}
