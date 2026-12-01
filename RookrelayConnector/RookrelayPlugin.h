#pragma once
#include "RookrelayServer.h"
#include "OnlineProviderPlugin.h"
#include <QObject>

// LI-18 step 5b: RookrelayOnline.dll as the app's plugin for rookrelay servers (OnlineHub loads it from the
// folder "online" beside the app). Its metadata: rookrelay.json.
class RookrelayPlugin : public QObject, public OnlineProviderPlugin
{
	Q_OBJECT
	Q_PLUGIN_METADATA(IID OnlineProviderPlugin_iid FILE "rookrelay.json")
	Q_INTERFACES(OnlineProviderPlugin)

public:
	OnlineServer* createServer(const QString& address) const override { return new RookrelayServer(address); }
};
