#include "stdafx.h"
#include "chatmodel.h"

#include <algorithm>

ChatModel::ChatModel(QObject* parent)
	: QAbstractListModel(parent)
{
}

int ChatModel::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : int(_rows.size());
}

QVariant ChatModel::data(const QModelIndex& index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= _rows.size())
		return {};
	const Row& row = _rows.at(index.row());
	switch (role) {
	case WhoRole:   return row.who;
	case TitleRole: return row.title;
	case TextRole:  return row.text;
	case KindRole:  return row.kind;
	default:        return {};
	}
}

QHash<int, QByteArray> ChatModel::roleNames() const
{
	return { { WhoRole, "who" }, { TitleRole, "title" }, { TextRole, "text" }, { KindRole, "kind" } };
}

void ChatModel::setPeople(const QString& me, const QString& opponent, const QString& opponentTitle,
                          const QString& systemUser, const QString& myColor)
{
	_me = me;
	_opponent = opponent;
	_opponentTitle = opponentTitle;
	_systemUser = systemUser;
	_myColor = myColor;
}

bool ChatModel::bySide(const OnlineChatLine& line) const
{
	return !line.color().isEmpty() && !_myColor.isEmpty();
}

QString ChatModel::titleOf(const OnlineChatLine& line) const
{
	if (bySide(line))
		return line.color() != _myColor ? _opponentTitle : QString();
	return !_opponent.isEmpty() && same(line.user(), _opponent) ? _opponentTitle : QString();
}

QString ChatModel::kindOf(const OnlineChatLine& line) const
{
	if (bySide(line))
		return line.color() == _myColor ? QStringLiteral("mine") : QStringLiteral("opponent");
	if (!_me.isEmpty() && same(line.user(), _me))
		return QStringLiteral("mine");
	if (!_systemUser.isEmpty() && same(line.user(), _systemUser))
		return QStringLiteral("server");
	return QStringLiteral("opponent");
}

ChatModel::Row ChatModel::rowOf(const OnlineChatLine& line) const
{
	return { line.user(), titleOf(line), line.text(), kindOf(line) };
}

int ChatModel::foreignCount() const
{
	int count = 0;
	for (const Row& row : _rows)
		if (row.kind != QLatin1String("mine"))
			++count;
	return count;
}

void ChatModel::setUnread(int unread)
{
	if (unread == _unread)
		return;
	_unread = unread;
	emit unreadChanged();
}

void ChatModel::setOpen(bool open)
{
	_open = open;
	if (open)
		setUnread(0);
}

void ChatModel::append(const Row& row)
{
	beginInsertRows({}, int(_rows.size()), int(_rows.size()));
	_rows.append(row);
	endInsertRows();
	if (_rows.size() > MaxRows) {
		beginRemoveRows({}, 0, 0);
		_rows.removeFirst();
		endRemoveRows();
	}
}

bool ChatModel::addReceived(const OnlineChatLine& line)
{
	const Row row = rowOf(line);
	if (row.kind == QLatin1String("mine")) {
		if (_unmatchedMine.removeOne(row.text))
			return false; // the stream's echo of a line we sent
		if (_pendingMine.removeOne(row.text))
			_echoedEarly.append(row.text); // the echo before the POST's answer: this row is ours, addMine adds none
		append(row);      // else said elsewhere (the website): ours too, but not counted as unread
		return true;
	}
	append(row);
	if (!_open)
		setUnread(_unread + 1);
	return true;
}

void ChatModel::notePending(const QString& text)
{
	_pendingMine.append(text);
}

void ChatModel::dropPending(const QString& text)
{
	_pendingMine.removeOne(text);
}

void ChatModel::addMine(const QString& text)
{
	_pendingMine.removeOne(text);
	if (_echoedEarly.removeOne(text))
		return; // the stream's echo made its row already
	_unmatchedMine.append(text);
	append({ _me, QString(), text, QStringLiteral("mine") });
}

QList<OnlineChatLine> ChatModel::replace(const QList<OnlineChatLine>& lines)
{
	const int knownForeign = foreignCount();

	QList<Row> rows;
	QList<OnlineChatLine> foreign;
	for (const OnlineChatLine& line : lines) {
		rows.append(rowOf(line));
		if (rows.last().kind != QLatin1String("mine"))
			foreign.append(line);
	}
	// What the server's list hasn't got yet of ours (our POST went after its answer was made) stays; what it has
	// is no longer waiting for an echo.
	QStringList stillUnmatched;
	for (const QString& text : std::as_const(_unmatchedMine)) {
		const bool there = std::any_of(rows.cbegin(), rows.cend(), [&](const Row& row) {
			return row.kind == QLatin1String("mine") && row.text == text;
		});
		if (!there) {
			rows.append({ _me, QString(), text, QStringLiteral("mine") });
			stillUnmatched.append(text);
		}
	}
	_unmatchedMine = stillUnmatched;

	beginResetModel();
	_rows = rows.size() > MaxRows ? rows.mid(rows.size() - MaxRows) : rows;
	endResetModel();

	const QList<OnlineChatLine> added = foreign.size() > knownForeign ? foreign.mid(knownForeign) : QList<OnlineChatLine>();
	if (!_open && !added.isEmpty())
		setUnread(_unread + int(added.size()));
	return added;
}

void ChatModel::clearLines()
{
	beginResetModel();
	_rows.clear();
	endResetModel();
	_unmatchedMine.clear();
	_pendingMine.clear();
	_echoedEarly.clear();
	setUnread(0);
}

void ChatModel::clear()
{
	clearLines();
	_me.clear();
	_opponent.clear();
	_opponentTitle.clear();
	_systemUser.clear();
	_myColor.clear();
}
