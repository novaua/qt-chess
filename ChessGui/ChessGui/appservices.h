#pragma once

#include <QHash>
#include <QObject>
#include <QString>

class AppInfo;
class AvatarProvider;
class BroadcastServer;
class ChessConnector;
class CharacterList;
class EngineDownloads;
class EngineList;
class GameLibrary;
class OnlineClient;
class OnlineHub;
class RecentGames;
class UserManager;

// The app's services and how they work together: made once per app (main.cpp) or per test file
// (ChessGuiTests' TestSetup, BL-05), so the UI tests run the app's own wiring, not a copy of it.
// The services are children of `owner` and outlive the QML engine that shows them.
class AppServices
{
public:
	// `offline`: no online server is called (screenshot scenes, UI tests); the token is a placeholder there.
	// `pluginDir`: the online servers' plugins (LI-18): defaultPluginDir(), or the tests' (none: no server).
	AppServices(QObject* owner, bool offline, const QString& pluginDir);
	static QString defaultPluginDir(); // the folder "online" beside the executable

	AppServices(const AppServices&) = delete;
	AppServices& operator=(const AppServices&) = delete;

	ChessConnector* connector() const { return _connector; }
	AvatarProvider* avatarProvider() const { return _avatarProvider; }
	UserManager* userManager() const { return _userManager; }
	OnlineHub* onlineHub() const { return _onlineHub; }
	AppInfo* appInfo() const { return _appInfo; }
	GameLibrary* gameLibrary() const { return _gameLibrary; }
	EngineList* engines() const { return _engines; }
	EngineDownloads* engineDownloads() const { return _engineDownloads; }
	CharacterList* characters() const { return _characters; }
	BroadcastServer* broadcast() const { return _broadcast; }

	// Each of the active profile's online accounts to its server's client (the token, the account, the
	// ongoing games, the event stream). After the profiles are loaded (and a screenshot scene's are seeded):
	// it reads the active one.
	void start();

	// `import ChessPlusPlus`: the services as singletons (Online: the OnlineHub), and LayoutGate. Once per process.
	void registerQmlTypes() const;

private:
	void updateTokens();
	void wireBroadcast();

	ChessConnector* _connector;
	AvatarProvider* _avatarProvider;
	UserManager* _userManager;
	OnlineHub* _onlineHub; // LI-18: the plugins and their clients
	RecentGames* _recentGames; // LI-15: the player's finished games on the server (QML: RecentGames)
	AppInfo* _appInfo;
	GameLibrary* _gameLibrary; // BL-19: the active profile's kept games
	EngineList* _engines;      // BL-06: the engines (QML: Engines)
	EngineDownloads* _engineDownloads; // BL-53: the engines the app can download (QML: EngineDownloads)
	CharacterList* _characters; // BL-54: the robot's characters (QML: Characters); made from _engines
	BroadcastServer* _broadcast; // BL-22: the game on the board in a browser (QML: Broadcast); off until Settings turns it on
	QHash<OnlineClient*, QString> _lastTokens; // what each client was given
	// The context of the connections that call back into this object: they go when it does (last
	// member, so first destroyed), while the services, children of the app, live on a little longer.
	QObject _guard;
};
