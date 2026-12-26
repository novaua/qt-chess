#pragma once
#include "onlinecore_global.h"
#include <QObject>
#include <QString>
#include <QStringList>

// LI-18 step 5: what an online server allows, as plain answers that QML and ChessConnector decide by, never by
// the server's id (QML: client.server.traits.fastSpeeds). Its server's traits() makes it; a new one allows
// nothing but standard chess, so each server sets what it has.
class ONLINECORE_EXPORT OnlineTraits
{
	Q_GADGET
	Q_PROPERTY(bool browserSignIn READ browserSignIn CONSTANT)
	Q_PROPERTY(bool tokenSignIn READ tokenSignIn CONSTANT)
	Q_PROPERTY(bool guestSignIn READ guestSignIn CONSTANT)
	Q_PROPERTY(QString tokenPageUrl READ tokenPageUrl CONSTANT)
	Q_PROPERTY(bool serverAddress READ serverAddress CONSTANT)
	Q_PROPERTY(bool fastSpeeds READ fastSpeeds CONSTANT)
	Q_PROPERTY(QStringList clocks READ clocks CONSTANT)
	Q_PROPERTY(QStringList variants READ variants CONSTANT)
	Q_PROPERTY(bool chess960 READ chess960 CONSTANT)
	Q_PROPERTY(bool correspondence READ correspondence CONSTANT)
	Q_PROPERTY(bool guestsRated READ guestsRated CONSTANT)
	Q_PROPERTY(bool gamePage READ gamePage CONSTANT)
	Q_PROPERTY(bool analysisPage READ analysisPage CONSTANT)
	Q_PROPERTY(bool rematchOffers READ rematchOffers CONSTANT)
	Q_PROPERTY(bool chat READ chat CONSTANT)
	Q_PROPERTY(bool recentGames READ recentGames CONSTANT)
	Q_PROPERTY(bool retryAfter READ retryAfter CONSTANT)
	Q_PROPERTY(bool bots READ bots CONSTANT)
	Q_PROPERTY(bool seekWishes READ seekWishes CONSTANT)
	Q_PROPERTY(bool tv READ tv CONSTANT)
	Q_PROPERTY(bool siteTheme READ siteTheme CONSTANT)

public:
	bool browserSignIn() const { return _browserSignIn; }   // a sign-in in the browser (Lichess's OAuth)
	bool tokenSignIn() const { return _tokenSignIn; }       // a pasted personal token
	bool guestSignIn() const { return _guestSignIn; }       // "Play as a guest", no account
	QString tokenPageUrl() const { return _tokenPageUrl; }  // where a token is made; "" none
	bool serverAddress() const { return _serverAddress; }   // the address is the player's to give
	bool fastSpeeds() const { return _fastSpeeds; }         // Bullet and Blitz everywhere (Lichess: not through the Board API)
	QStringList clocks() const { return _clocks; }          // the only clocks it takes ("10+5"); empty: any
	QStringList variants() const { return _variants; }      // what Chess++ plays there: "standard", "chess960"
	bool chess960() const { return _variants.contains(QStringLiteral("chess960")); }
	bool correspondence() const { return _correspondence; } // days per move
	bool guestsRated() const { return _guestsRated; }       // a guest may play rated
	bool gamePage() const { return _gamePage; }             // a game has a page there: "Open on <host>"
	bool analysisPage() const { return _analysisPage; }     // and its analysis: <game page>/analysis
	bool rematchOffers() const { return _rematchOffers; }   // a rematch comes as an offer (else as a new challenge)
	bool chat() const { return _chat; }                     // LI-08: the game's chat (the Board API's chat paths)
	bool recentGames() const { return _recentGames; }       // LI-15: it lists the player's finished games (GET /api/games/user/<name>)
	bool retryAfter() const { return _retryAfter; }         // LI-38: its 503 with Retry-After is a short restart (a move is sent again), one without it a refusal with a text to show
	bool bots() const { return _bots; }                     // LI-39: it lists the bots that are online (GET /x/bots)
	bool seekWishes() const { return _seekWishes; }         // LI-40: quick pairing with a bot or any clock (POST /x/seek); a search's answer names its game
	bool tv() const { return _tv; }                         // LI-41: it says who is online (GET /x/online) and shows its games on its site (GET /x/tv, <game page>?tv)
	bool siteTheme() const { return _siteTheme; }           // LI-41: it says which look its site has (GET /x/theme)

	OnlineTraits& setBrowserSignIn(bool on) { _browserSignIn = on; return *this; }
	OnlineTraits& setTokenSignIn(bool on, const QString& pageUrl = {}) { _tokenSignIn = on; _tokenPageUrl = pageUrl; return *this; }
	OnlineTraits& setGuestSignIn(bool on) { _guestSignIn = on; return *this; }
	OnlineTraits& setServerAddress(bool on) { _serverAddress = on; return *this; }
	OnlineTraits& setFastSpeeds(bool on) { _fastSpeeds = on; return *this; }
	OnlineTraits& setClocks(const QStringList& clocks) { _clocks = clocks; return *this; }
	OnlineTraits& setVariants(const QStringList& variants) { _variants = variants; return *this; }
	OnlineTraits& setCorrespondence(bool on) { _correspondence = on; return *this; }
	OnlineTraits& setGuestsRated(bool on) { _guestsRated = on; return *this; }
	OnlineTraits& setGamePage(bool on, bool analysis) { _gamePage = on; _analysisPage = on && analysis; return *this; }
	OnlineTraits& setRematchOffers(bool on) { _rematchOffers = on; return *this; }
	OnlineTraits& setChat(bool on) { _chat = on; return *this; }
	OnlineTraits& setRecentGames(bool on) { _recentGames = on; return *this; }
	OnlineTraits& setRetryAfter(bool on) { _retryAfter = on; return *this; }
	OnlineTraits& setBots(bool on) { _bots = on; return *this; }
	OnlineTraits& setSeekWishes(bool on) { _seekWishes = on; return *this; }
	OnlineTraits& setTv(bool on) { _tv = on; return *this; }
	OnlineTraits& setSiteTheme(bool on) { _siteTheme = on; return *this; }

private:
	bool        _browserSignIn  = false;
	bool        _tokenSignIn    = false;
	bool        _guestSignIn    = false;
	QString     _tokenPageUrl;
	bool        _serverAddress  = false;
	bool        _fastSpeeds     = false;
	QStringList _clocks;
	QStringList _variants       = { QStringLiteral("standard") };
	bool        _correspondence = false;
	bool        _guestsRated    = false;
	bool        _gamePage       = false;
	bool        _analysisPage   = false;
	bool        _rematchOffers  = false;
	bool        _chat           = false;
	bool        _recentGames    = false;
	bool        _retryAfter     = false;
	bool        _bots           = false;
	bool        _seekWishes     = false;
	bool        _tv             = false;
	bool        _siteTheme      = false;
};
