#pragma once
#include "onlinecore_global.h"
#include "OnlineTraits.h"
#include <QObject>
#include <QRegularExpression>
#include <QString>
#include <QUrl>

class OnlineAuth;

// LI-18: what one online server does its own way. OnlineClient speaks the Board API (Lichess's, which other
// servers answer too) and asks its server for the rest: its addresses, its links, what may be played there,
// its name in messages, and how to sign in. Lichess's is LichessServer (LiChessConnector).
class ONLINECORE_EXPORT OnlineServer : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString id READ id CONSTANT)
	Q_PROPERTY(QString name READ name CONSTANT)
	Q_PROPERTY(QString apiUrl READ apiUrl CONSTANT)       // its address: the Profile page's address field (step 5b)
	Q_PROPERTY(QString webUrl READ webUrl CONSTANT)       // "https://lichess.org": its home page
	Q_PROPERTY(QString webHost READ webHost CONSTANT)     // "lichess.org": "Sign in on lichess.org"
	Q_PROPERTY(QString tokenHint READ tokenHint CONSTANT) // the token field's placeholder
	Q_PROPERTY(OnlineTraits traits READ traits CONSTANT)  // what it allows (LI-18 step 5)

public:
	using QObject::QObject;

	virtual QString id() const = 0;     // "lichess": the key of its accounts and kept games
	virtual QString name() const = 0;   // "Lichess": in messages ("Lichess didn't answer")

	// The Board API's base, "https://lichess.org"; a server whose traits have serverAddress: the address it
	// was made for (OnlineProviderPlugin::createServer), the account's.
	virtual QString apiUrl() const = 0;
	virtual QString assetUrl() const = 0; // the flairs' images: <assetUrl>/assets/flair/img/<flair>.webp
	virtual QString webUrl() const = 0;   // the game pages: gameUrl()
	QString webHost() const               // webUrl()'s host (and port)
	{
		const QUrl url(webUrl());
		return url.port() > 0 ? url.host() + QLatin1Char(':') + QString::number(url.port()) : url.host();
	}

	// A player's public page; "" when the server has none (LI-18 step 4: the Profile page's account).
	Q_INVOKABLE virtual QString profileUrl(const QString& username) const { Q_UNUSED(username); return {}; }
	// LI-34: could be a player's name here, before it is asked for: Lichess's 2 to 30 letters, digits, - or _. Never
	// true for a text with a space, '/', '?', '#' or '.'.
	virtual bool isUsername(const QString& text) const
	{
		static const QRegularExpression name(QRegularExpression::anchoredPattern(QStringLiteral("[a-zA-Z0-9_-]{2,30}")));
		return name.match(text).hasMatch();
	}
	// What to paste to link with a token ("Personal API token (scopes …)").
	virtual QString tokenHint() const { return QStringLiteral("Personal API token"); }

	// A game's page; color "white" / "black": that player's link (the side it joins as), "" the game's.
	Q_INVOKABLE virtual QString gameUrl(const QString& gameId, const QString& color = {}) const = 0;
	// "Join a game": a link of this server or a bare game id → the id; "" when it is neither.
	virtual QString gameIdFromUrl(const QString& urlOrId) const = 0;
	// The side a player link is for: "white" / "black", else "".
	virtual QString colorFromUrl(const QString& url) const = 0;

	// What it allows: QML and ChessConnector decide by these, never by id() (LI-18 step 5).
	virtual OnlineTraits traits() const = 0;

	// The variants Chess++ plays here (of those it can play at all: standard, chess960): its traits' variants.
	bool playsVariant(const QString& variant) const { return traits().variants().contains(variant); }
	// A game of this speed ("blitz", "rapid", …), source ("friend", "lobby", "pool", "api", "ai", …) and
	// variant can be played here through the Board API: a challenge's or ongoing game's canPlayHere.
	virtual bool canPlay(const QString& speed, const QString& source, const QString& variant) const = 0;

	// LI-08: the name the server's own lines in a game's chat come under (Lichess: "lichess": a draw offered, a
	// takeback...); "" when it has none. Only for a server whose traits have chat.
	virtual QString chatSystemUser() const { return {}; }

	// A seek refused for asking too often (HTTP 429).
	virtual QString seekRateLimitMessage() const = 0;

	// A new sign-in, a child of `parent`.
	virtual OnlineAuth* createAuth(QObject* parent) const = 0;

	// A server address as the player typed it ("192.168.1.20:3000", "http://host/"): "http(s)://host[:port]",
	// http when no scheme is given; "" when it isn't one (another scheme, no host, a path, a query).
	static QString normalAddress(const QString& text)
	{
		QString t = text.trimmed();
		if (t.isEmpty())
			return {};
		if (!t.contains(QStringLiteral("://")))
			t.prepend(QStringLiteral("http://"));
		const QUrl url(t, QUrl::StrictMode);
		const QString scheme = url.scheme().toLower();
		if (!url.isValid() || (scheme != QLatin1String("http") && scheme != QLatin1String("https")) || url.host().isEmpty()
			|| (!url.path().isEmpty() && url.path() != QLatin1String("/")) || url.hasQuery() || url.hasFragment()
			|| !url.userInfo().isEmpty())
			return {};
		QString address = scheme + QStringLiteral("://") + url.host();
		if (url.port() > 0)
			address += QLatin1Char(':') + QString::number(url.port());
		return address;
	}
};
