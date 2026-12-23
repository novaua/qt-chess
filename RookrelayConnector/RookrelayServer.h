#pragma once
#include "rookrelayconnector_global.h"
#include "OnlineServer.h"

// LI-18 step 5b: rookrelay, our own server, as an OnlineServer. It answers Lichess's Board API with the same
// paths and JSON (docs/rookrelay/chesspp-connection.md); what differs is here: its address is the account's
// (the player gives it), plain HTTP; a guest or a personal token, no browser sign-in; its links
// <address>/<id>[/white|/black]; every clock of its list, Bullet and Blitz too; standard chess only, no
// correspondence; game pages without analysis; a rematch comes as a new challenge; chat (LI-30), with
// a guest in the game the nine phrases only (ChessConnector::chatPhrasesOnly).
class ROOKRELAYCONNECTOR_EXPORT RookrelayServer : public OnlineServer
{
	Q_OBJECT

public:
	// The plugin's default address: a server on this PC (the connection doc, section 2).
	static QString defaultAddress() { return QStringLiteral("http://127.0.0.1:3000"); }

	// `address`: OnlineServer::normalAddress's form; "" the default.
	explicit RookrelayServer(const QString& address = {}, QObject* parent = nullptr);

	QString id() const override { return QStringLiteral("rookrelay"); }
	QString name() const override { return QStringLiteral("Viger Chess"); }   // LI-31; its id stays
	QString apiUrl() const override { return _address; }
	QString assetUrl() const override { return _address; }
	// Its game links carry one web address of the server's; on a network server it is its address. (A server
	// on this PC serves its pages elsewhere, e.g. localhost:4321: links pasted from it still join, below.)
	QString webUrl() const override { return _address; }
	QString tokenHint() const override { return QStringLiteral("Personal API token (from %1/me)").arg(webHost()); }

	// LI-32: <address>/@/<name>, an account's (a guest has none: the caller asks only for an account); the name
	// escaped, it may have letters outside ASCII.
	QString profileUrl(const QString& username) const override;
	// LI-34: letters and marks of any alphabet too.
	bool isUsername(const QString& text) const override;
	QString gameUrl(const QString& gameId, const QString& color = {}) const override;
	// <any http(s) host>/<id>, …/<id>/white, …/<id>/black (the server writes its links with its own web
	// address, which may not be the one it is called by); a bare 8-character id.
	QString gameIdFromUrl(const QString& urlOrId) const override;
	QString colorFromUrl(const QString& url) const override;

	// Guests and tokens at the player's address; every clock of its list; standard chess; game pages.
	OnlineTraits traits() const override;
	// Any speed (Bullet and Blitz too; "correspondence" is a game without a clock there, LI-23); standard chess.
	bool canPlay(const QString& speed, const QString& source, const QString& variant) const override;
	// Its clocks: limit+increment in minutes and seconds, as its 400 lists them.
	static QStringList clocks();

	QString seekRateLimitMessage() const override
	{
		return QStringLiteral("Viger Chess allows 120 searches an hour: try again later");
	}

	OnlineAuth* createAuth(QObject* parent) const override;

private:
	QString _address;
};
