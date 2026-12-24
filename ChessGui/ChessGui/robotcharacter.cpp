#include "stdafx.h"
#include "robotcharacter.h"

#include "AvatarProvider.h"
#include "EngineLevel.h"

#include <chrono>

// static
std::optional<Chess::PlayStyle> RobotCharacter::styleFrom(const QJsonObject& o)
{
	using Ms = std::chrono::milliseconds;
	const QJsonObject elo = o.value(QStringLiteral("elo")).toObject();
	const QJsonObject picker = o.value(QStringLiteral("picker")).toObject();
	const QJsonObject policy = o.value(QStringLiteral("policy")).toObject();
	auto number = [](const QJsonObject& from, const char* key) { return from.value(QLatin1String(key)).toInt(0); };

	std::optional<Chess::PlayStyle> style;
	if (number(elo, "value") > 0 && number(elo, "moveTimeMs") > 0 && picker.isEmpty() && policy.isEmpty())
		style = Chess::PlayStyle::EngineElo(number(elo, "value"), Ms(number(elo, "moveTimeMs")));
	else if (number(picker, "candidates") > 0 && number(picker, "depth") > 0 && number(picker, "temperatureCp") > 0
	         && number(picker, "searchCapMs") > 0 && elo.isEmpty() && policy.isEmpty())
		style = Chess::PlayStyle::Picker(number(picker, "candidates"), number(picker, "depth"),
			number(picker, "temperatureCp"), Ms(number(picker, "searchCapMs")));
	else if (number(policy, "plies") > 0 && number(policy, "minPercent") > 0 && elo.isEmpty() && picker.isEmpty())
		style = Chess::PlayStyle::NetworkPolicy(number(policy, "plies"), number(policy, "minPercent"));
	if (!style)
		return std::nullopt;

	const QJsonObject opening = o.value(QStringLiteral("opening")).toObject();
	if (!opening.isEmpty())
		style->WithOpening(Chess::OpeningVariety(number(opening, "plies"), number(opening, "candidates"),
			number(opening, "depth"), number(opening, "temperatureCp")));
	const QJsonObject taste = o.value(QStringLiteral("taste")).toObject();
	style->WithTaste(Chess::MoveTaste()
		.Captures(number(taste, "captures"))
		.Checks(number(taste, "checks"))
		.PawnAdvances(number(taste, "pawnAdvances"))
		.QuietMoves(number(taste, "quietMoves"))
		.Castling(number(taste, "castling")));
	return style;
}

// static
std::optional<RobotCharacter> RobotCharacter::fromJson(const QJsonObject& o, QString* error)
{
	auto refuse = [error](const QString& why) {
		if (error)
			*error = why;
		return std::nullopt;
	};
	const auto style = styleFrom(o.value(QStringLiteral("style")).toObject());
	if (!style)
		return refuse(QStringLiteral("its style has neither `elo`, `picker` nor `policy`, two of them, or one that isn't whole"));

	RobotCharacter c(*style);
	c._id           = o.value(QStringLiteral("id")).toString();
	c._name         = o.value(QStringLiteral("name")).toString();
	c._avatar       = o.value(QStringLiteral("avatar")).toString();
	c._strength     = o.value(QStringLiteral("strength")).toString();
	c._bio          = o.value(QStringLiteral("bio")).toString();
	c._engineFamily = o.value(QStringLiteral("engine")).toString();
	c._network      = o.value(QStringLiteral("network")).toString();
	c._level        = o.value(QStringLiteral("level")).toInt(0);
	if (c._id.isEmpty() || c._name.isEmpty() || c._strength.isEmpty() || c._bio.isEmpty() || c._engineFamily.isEmpty())
		return refuse(QStringLiteral("it has no id, name, strength, bio or engine"));
	if (c._style.UsesPolicy() == c._network.isEmpty())
		return refuse(QStringLiteral("a `policy` needs a `network`, and only a `policy` has one"));
	if (!AvatarProvider::avatarNames().contains(c._avatar))
		return refuse(QStringLiteral("there is no avatar \"%1\"").arg(c._avatar));
	if (c._level < 1 || c._level > Chess::EngineLevel::Count)
		return refuse(QStringLiteral("there is no level %1").arg(c._level));
	c._style.Named(c._name.toStdString()); // the log's
	return c;
}

QVariantMap RobotCharacter::toVariant() const
{
	return QVariantMap{
		{ QStringLiteral("characterId"), _id },
		{ QStringLiteral("name"),        _name },
		{ QStringLiteral("avatarUrl"),   QStringLiteral("qrc:/app/pics/avatars/%1.png").arg(_avatar) },
		{ QStringLiteral("strength"),    _strength },
		{ QStringLiteral("bio"),         _bio },
	};
}
