#include "stdafx.h"
#include "characterlist.h"

#include "enginelist.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

CharacterList::CharacterList(EngineList* engines, QObject* parent, const QString& file)
	: QObject(parent)
	, _engines(engines)
{
	load(file);
	connect(_engines, &EngineList::gameEnginesChanged, this, &CharacterList::availableChanged);
}

void CharacterList::load(const QString& file)
{
	QFile f(file);
	if (!f.open(QIODevice::ReadOnly)) {
		qWarning().noquote() << "Characters:" << file << "can't be read:" << f.errorString();
		return;
	}
	QJsonParseError parse;
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parse);
	if (parse.error != QJsonParseError::NoError) {
		qWarning().noquote() << "Characters:" << file << "isn't valid JSON:" << parse.errorString();
		return;
	}
	for (const QJsonValue& value : doc.object().value(QStringLiteral("characters")).toArray()) {
		const QJsonObject o = value.toObject();
		QString error;
		const auto character = RobotCharacter::fromJson(o, &error);
		if (!character)
			qWarning().noquote() << "Characters:" << o.value(QStringLiteral("id")).toString() << "left out:" << error;
		else if (find(character->id()))
			qWarning().noquote() << "Characters: a second" << character->id() << "left out";
		else
			_characters.append(*character);
	}
}

std::optional<RobotCharacter> CharacterList::find(const QString& id) const
{
	for (const RobotCharacter& c : _characters)
		if (c.id() == id)
			return c;
	return std::nullopt;
}

QString CharacterList::engineFor(const RobotCharacter& character) const
{
	// The bundled engine is Stockfish, also before it answered and whatever stands in for it (the tests').
	if (character.engineFamily().compare(QLatin1String("Stockfish"), Qt::CaseInsensitive) == 0)
		return QString::fromLatin1(EngineList::BundledId);
	for (const QVariant& engine : _engines->gameEngines()) {
		const QVariantMap info = engine.toMap();
		if (!info.value(QStringLiteral("bundled")).toBool()
		    && info.value(QStringLiteral("name")).toString().startsWith(character.engineFamily(), Qt::CaseInsensitive)) {
			const QString id = info.value(QStringLiteral("engineId")).toString();
			if (character.network().isEmpty() || !_engines->networkPath(id, character.network()).isEmpty())
				return id;
		}
	}
	return {};
}

QString CharacterList::networkFor(const RobotCharacter& character) const
{
	return character.network().isEmpty() ? QString() : _engines->networkPath(engineFor(character), character.network());
}

QString CharacterList::engineWithoutNetwork() const
{
	QString name;
	for (const RobotCharacter& c : _characters) {
		if (c.network().isEmpty())
			continue;
		if (!engineFor(c).isEmpty())
			return {};
		for (const QVariant& engine : _engines->gameEngines()) {
			const QVariantMap info = engine.toMap();
			const QString engineName = info.value(QStringLiteral("name")).toString();
			if (name.isEmpty() && info.value(QStringLiteral("takesNetworks")).toBool()
			    && engineName.startsWith(c.engineFamily(), Qt::CaseInsensitive))
				name = engineName;
		}
	}
	return name;
}

bool CharacterList::canPlay(const QString& id) const
{
	const auto character = find(id);
	return character && !engineFor(*character).isEmpty();
}

QVariantList CharacterList::available() const
{
	QVariantList list;
	for (const RobotCharacter& c : _characters) {
		const QString engineId = engineFor(c);
		if (engineId.isEmpty())
			continue;
		const QVariantMap engine = _engines->engineInfo(engineId);
		QVariantMap row = c.toVariant();
		row[QStringLiteral("engineName")] = engine.value(QStringLiteral("name"));
		row[QStringLiteral("playsChess960")] = c.playsChess960() && engine.value(QStringLiteral("playsChess960")).toBool();
		list.append(row);
	}
	return list;
}
