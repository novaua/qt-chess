#pragma once
#include "onlinecore_global.h"
#include <QObject>

// LI-18: signing in to an online server, as that server does it: in the browser (Lichess's OAuth), with a
// token the player pastes, or as a guest (rookrelay's). Made by the server (OnlineServer::createAuth), so it
// asks only that server's addresses: a token is checked where it will be used. Ends with one signal, unless
// canceled. Only the ways its server's traits name are offered (browserSignIn, tokenSignIn, guestSignIn).
class ONLINECORE_EXPORT OnlineAuth : public QObject
{
	Q_OBJECT

public:
	using QObject::QObject;

	virtual void startLogin() = 0;                    // in the browser
	virtual void useToken(const QString& token) = 0;  // a personal API token instead
	// A new guest of the server (LI-18 step 5b); a server without guests fails it.
	virtual void startGuest() { emit loginFailed(QStringLiteral("This server has no guests")); }
	virtual void cancel() = 0;                        // stop waiting; no signal follows

signals:
	// kind: the account's, "user" or "guest" (a guest plays casual only where the traits say so).
	void loginSucceeded(const QString& token, const QString& username, const QString& kind);
	void loginFailed(const QString& error);
};
