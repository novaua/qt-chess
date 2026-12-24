#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantMap>
#include <optional>

#include "PlayStyle.h"

// Someone to play against instead of a level (BL-54, docs/BL-54-CharactersPlan.md): a name, an avatar, a short
// bio and a way of playing, on an engine of one family. Its strength is said in words, not as an Elo: nobody
// has measured it, and its games are never rated. The built-in ones are in characters.json (CharacterList).
class RobotCharacter
{
public:
	// One entry of characters.json; nothing when it can't be used (`error` says why): an unknown avatar, a
	// level out of range, no way of picking its moves…
	static std::optional<RobotCharacter> fromJson(const QJsonObject& o, QString* error = nullptr);

	QString id() const { return _id; }             // "ember"; the record's
	QString name() const { return _name; }
	QString avatar() const { return _avatar; }     // one of AvatarProvider::avatarNames()
	QString strength() const { return _strength; } // in words: "Casual"
	QString bio() const { return _bio; }
	QString engineFamily() const { return _engineFamily; } // what its engine's `id name` begins with: "Stockfish"
	QString network() const { return _network; }           // its network file's name ("maia-1100.pb.gz"), "" without
	bool    playsChess960() const { return !_style.UsesPolicy(); } // a network learned from standard games only
	int     level() const { return _level; }       // the plain level that goes on when it can't play any more
	const Chess::PlayStyle& style() const { return _style; }

	// For QML: { characterId, name, avatarUrl, strength, bio }.
	QVariantMap toVariant() const;

private:
	explicit RobotCharacter(const Chess::PlayStyle& style) : _style(style) {}
	static std::optional<Chess::PlayStyle> styleFrom(const QJsonObject& o);

	QString _id, _name, _avatar, _strength, _bio, _engineFamily, _network;
	int _level = 0;
	Chess::PlayStyle _style;
};
