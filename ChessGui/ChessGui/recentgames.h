#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <optional>
#include "gamelibrary.h"

class OnlineClient;
class OnlineHub;

// LI-15: how an online game ended, in the server's words (its status, and the winner "white", "black" or "").
class OnlineGameResult
{
public:
	OnlineGameResult(const QString& status, const QString& winner);

	QString result() const;                 // "1-0", "0-1", "1/2-1/2"; "*" aborted
	bool hasWinner() const { return _whiteWon || _blackWon; }
	bool whiteWon() const { return _whiteWon; }
	bool loserKnown() const;                // it resigned, ran out of time, left or didn't move
	QString text(const QString& whiteName, const QString& blackName) const; // "Alice wins by checkmate"

private:
	QString _status;
	bool _whiteWon = false;
	bool _blackWon = false;
};

// LI-15: one finished game as the server exports it (OnlineClient::recentGames): the card's words at once, its
// moves (SAN) played only when it is opened.
class RecentOnlineGame
{
public:
	// nullopt: not a game to list (aborted, without moves, not the player's, or not a game at all).
	static std::optional<RecentOnlineGame> fromJson(const QJsonObject& game, const OnlineClient& client);

	QString recordId() const { return _record.id; }  // as its kept record's: "lichess-<id>"
	bool canOpen() const { return _record.start && _playable; } // of a variant Chess++ plays
	QVariantMap toVariant() const;                   // GameRecord::toVariant's fields, and variantName, canOpen
	std::optional<GameRecord> record() const;        // with its moves; nullopt when one can't be played

private:
	RecentOnlineGame() = default;

	GameRecord _record;   // without its moves
	QStringList _san;
	QString _variantName; // "Chess960", "Crazyhouse"; "" standard
	bool _playable = false;
};

// LI-15: the player's finished games on the chosen online server (Online.current), for the Online page: what
// OnlineClient has loaded, newest first. Not kept here: opening one only replays it (ChessConnector::openRecentGame).
// QML singleton `RecentGames`.
class RecentGames : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)

public:
	explicit RecentGames(OnlineHub* hub, QObject* parent = nullptr);

	QVariantList games() const { return _rows; }
	std::optional<RecentOnlineGame> find(const QString& recordId) const;

signals:
	void gamesChanged();

private:
	void follow();  // the hub's current client
	void rebuild();

	OnlineHub* _hub;
	OnlineClient* _client = nullptr;
	QList<RecentOnlineGame> _games;
	QVariantList _rows;
};
