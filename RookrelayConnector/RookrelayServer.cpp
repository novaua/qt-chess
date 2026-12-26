#include "stdafx.h"
#include "RookrelayServer.h"
#include "RookrelayAuth.h"

#include <QRegularExpression>
#include <QUrl>

RookrelayServer::RookrelayServer(const QString& address, QObject* parent)
	: OnlineServer(parent)
	, _address(normalAddress(address).isEmpty() ? defaultAddress() : normalAddress(address))
{
}

QString RookrelayServer::profileUrl(const QString& username) const
{
	return webUrl() + QStringLiteral("/@/") + QString::fromLatin1(QUrl::toPercentEncoding(username));
}

bool RookrelayServer::isUsername(const QString& text) const
{
	static const QRegularExpression name(
		QRegularExpression::anchoredPattern(QStringLiteral("[\\p{L}\\p{M}0-9_-]{2,30}")));
	return name.match(text).hasMatch();
}

QString RookrelayServer::gameUrl(const QString& gameId, const QString& color) const
{
	const QString game = webUrl() + QLatin1Char('/') + gameId;
	return color.isEmpty() ? game : game + QLatin1Char('/') + color;
}

QString RookrelayServer::gameIdFromUrl(const QString& urlOrId) const
{
	static const QRegularExpression link(
		QStringLiteral("^https?://[^/\\s?#]+/([A-Za-z0-9]{8})(?:/(?:white|black))?/?$"), QRegularExpression::CaseInsensitiveOption);
	const QString text = urlOrId.trimmed();
	const auto match = link.match(text);
	if (match.hasMatch())
		return match.captured(1);
	static const QRegularExpression bareId(QStringLiteral("^[A-Za-z0-9]{8}$"));
	if (bareId.match(text).hasMatch())
		return text;
	return {};
}

QString RookrelayServer::colorFromUrl(const QString& url) const
{
	static const QRegularExpression re(QStringLiteral("^https?://[^/\\s?#]+/[A-Za-z0-9]{8}/(white|black)/?$"));
	const auto match = re.match(url.trimmed());
	return match.hasMatch() ? match.captured(1) : QString();
}

// static
QStringList RookrelayServer::clocks()
{
	return { QStringLiteral("1+0"), QStringLiteral("2+1"), QStringLiteral("3+0"), QStringLiteral("3+2"),
		QStringLiteral("5+0"), QStringLiteral("5+3"), QStringLiteral("10+0"), QStringLiteral("10+5"),
		QStringLiteral("10+10"), QStringLiteral("15+10"), QStringLiteral("30+0"), QStringLiteral("30+20") };
}

OnlineTraits RookrelayServer::traits() const
{
	return OnlineTraits()
		.setTokenSignIn(true, webUrl() + QStringLiteral("/me"))
		.setGuestSignIn(true)
		.setServerAddress(true)
		.setFastSpeeds(true)
		.setClocks(clocks())
		.setGamePage(true, false)
		.setChat(true) // LI-30: the players' chat, no lines of its own; with a guest the nine phrases only
		.setRetryAfter(true) // LI-38: its database restarts now and then, for a few seconds
		.setBots(true) // LI-39
		.setSeekWishes(true) // LI-40
		.setTv(true) // LI-41
		.setSiteTheme(true);
}

// Any speed: rookrelay has no days per move, so its "correspondence" is a game without a clock (as Lichess
// names one), which is played as any other (LI-23). Days per move aren't offered where a game is made
// (traits: correspondence false).
bool RookrelayServer::canPlay(const QString& speed, const QString& source, const QString& variant) const
{
	Q_UNUSED(speed);
	Q_UNUSED(source);
	return playsVariant(variant);
}

OnlineAuth* RookrelayServer::createAuth(QObject* parent) const
{
	return new RookrelayAuth(apiUrl(), parent);
}
