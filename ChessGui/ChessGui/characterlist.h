#pragma once

#include <QList>
#include <QObject>
#include <QVariantList>
#include <optional>

#include "robotcharacter.h"

class EngineList;

// The robot's characters (BL-54): QML singleton `Characters`. Read once from a file (the app's own:
// :/engines/characters.json); `available` are those that can play now, in the file's order: one whose engine
// isn't among the engines that passed their check isn't listed.
class CharacterList : public QObject
{
	Q_OBJECT
	// Each RobotCharacter::toVariant() and its engine: engineName, playsChess960.
	Q_PROPERTY(QVariantList available READ available NOTIFY availableChanged)

public:
	static QString builtInFile() { return QStringLiteral(":/engines/characters.json"); }

	explicit CharacterList(EngineList* engines, QObject* parent = nullptr, const QString& file = builtInFile());

	const QList<RobotCharacter>& all() const { return _characters; }
	QVariantList available() const;
	std::optional<RobotCharacter> find(const QString& id) const; // also one that can't play now
	// The engine it would play on now, an id of `Engines`; "" when there is none.
	QString engineFor(const RobotCharacter& character) const;
	bool canPlay(const QString& id) const;

signals:
	void availableChanged();

private:
	void load(const QString& file);

	EngineList* _engines;
	QList<RobotCharacter> _characters;
};
