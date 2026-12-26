#pragma once
#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>

#include "OnlineClient.h"

// LI-08: the chat of the online game on the board, for QML (ChessConnector.Chat). One row per line, oldest
// first: { who, title, text, kind }, kind "opponent", "mine" or "server" (the server's own lines: a draw
// offered...). The model knows who we are and who the opponent is (setPeople), so it can tell a line's kind, drop
// the stream's echo of a line we sent, and count the unread ones: those not ours that came while the chat window
// was closed (setOpen). It keeps the last MaxRows; a new game clears it (ChessConnector).
class ChatModel : public QAbstractListModel
{
	Q_OBJECT

public:
	enum Roles { WhoRole = Qt::UserRole + 1, TitleRole, TextRole, KindRole };
	static constexpr int MaxRows = 200;

	explicit ChatModel(QObject* parent = nullptr);

	int rowCount(const QModelIndex& parent = {}) const override;
	QVariant data(const QModelIndex& index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	// Who is who: our name, the opponent's and their title ("GM", "BOT"), the name of the server's own lines, and
	// our side ("white" / "black"; "" not known). Names are compared without case. Call before the first line of a game.
	void setPeople(const QString& me, const QString& opponent, const QString& opponentTitle, const QString& systemUser,
	               const QString& myColor = {});
	// A line with a side (OnlineChatLine::color, Viger Chess's: every guest there is "Player") is ours when it is our
	// side, else the opponent's; a line without one (Lichess's) is told by its name (LI-30).
	QString titleOf(const OnlineChatLine& line) const; // the opponent's title for their lines, else ""
	QString kindOf(const OnlineChatLine& line) const;  // "mine", "server" or "opponent"

	// A line from the game stream. False: it is the echo of a line we sent (addMine), left out.
	bool addReceived(const OnlineChatLine& line);
	// A line of ours is on its way (its POST was sent). The stream's echo of it may come before the POST's answer.
	void notePending(const QString& text);
	// Its POST was refused or never answered: it isn't on its way any more.
	void dropPending(const QString& text);
	// A line of ours whose POST went. Its row is added now, unless the echo made it already; it stays among the
	// unmatched ones until the stream echoes it.
	void addMine(const QString& text);
	// The chat as the server has it (GET .../chat): replaces the rows. A line of ours that went but isn't in it
	// yet stays. Returns the lines that aren't ours and weren't here before (counted as unread, as addReceived's).
	QList<OnlineChatLine> replace(const QList<OnlineChatLine>& lines);
	void clear(); // also the people and the unread count
	void clearLines(); // the lines and the unread count: the same game's chat, turned off (LI-29)

	// Lines not ours that came while the chat window was closed; 0 while it is open.
	int unread() const { return _unread; }
	bool isOpen() const { return _open; }
	void setOpen(bool open);

signals:
	void unreadChanged();

private:
	struct Row { QString who, title, text, kind; };

	Row rowOf(const OnlineChatLine& line) const;
	bool bySide(const OnlineChatLine& line) const; // the line and we both have a side: told by it, not by the name
	void append(const Row& row);
	int foreignCount() const; // rows that aren't ours
	void setUnread(int unread);
	static bool same(const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) == 0; }

	QList<Row> _rows;
	QStringList _unmatchedMine; // our lines whose POST went and that the stream hasn't echoed yet
	QStringList _pendingMine;   // our lines whose POST is on its way
	QStringList _echoedEarly;   // ... whose echo came first: their row is there, the POST's answer adds none
	QString _me, _opponent, _opponentTitle, _systemUser, _myColor;
	int _unread = 0;
	bool _open = false;
};
