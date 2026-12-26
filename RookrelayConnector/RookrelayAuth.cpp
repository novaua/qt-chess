#include "stdafx.h"
#include "RookrelayAuth.h"
#include "OnlineClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

RookrelayAuth::RookrelayAuth(const QString& address, QObject* parent)
	: OnlineAuth(parent)
	, _address(address)
{
	_nam.setTransferTimeout(OnlineClient::RequestTimeoutMs); // LI-12: a silent server isn't waited for forever
	connect(&_nam, &QNetworkAccessManager::finished, this, &OnlineClient::logRequestId); // LI-38
}

void RookrelayAuth::cancel()
{
	if (_reply) {
		_reply->disconnect(this); // no signal for the abort
		_reply->abort();
		_reply->deleteLater();
		_reply = nullptr;
	}
}

void RookrelayAuth::startLogin()
{
	cancel();
	emit loginFailed(QStringLiteral("Viger Chess has no sign-in in the browser: use a token, or play as a guest"));
}

void RookrelayAuth::useToken(const QString& token)
{
	cancel();
	checkServer([this, token]() { fetchAccount(token); });
}

void RookrelayAuth::startGuest()
{
	cancel();
	checkServer([this]() { createGuest(); });
}

QNetworkReply* RookrelayAuth::track(QNetworkReply* reply)
{
	_reply = reply;
	return reply;
}

// The server's {"error": …}, else Qt's; a request that timed out: "Viger Chess didn't answer". cancel()
// disconnects before it aborts: a canceled reply here timed out.
QString RookrelayAuth::errorMessage(const QNetworkReply* reply, const QByteArray& body) const
{
	if (OnlineClient::timedOut(reply))
		return QStringLiteral("Viger Chess didn't answer at %1").arg(_address);
	const QString error = QJsonDocument::fromJson(body).object().value(QStringLiteral("error")).toString();
	return error.isEmpty() ? reply->errorString() : error;
}

void RookrelayAuth::checkServer(const std::function<void()>& next)
{
	QNetworkReply* reply = track(_nam.get(QNetworkRequest(QUrl(_address + QStringLiteral("/x/health")))));
	connect(reply, &QNetworkReply::finished, this, [this, reply, next]() {
		reply->deleteLater();
		_reply = nullptr;
		const QByteArray body = reply->readAll();
		const QJsonObject health = QJsonDocument::fromJson(body).object();
		if (reply->error() != QNetworkReply::NoError || !health.value(QStringLiteral("ok")).toBool()) {
			const QString why = reply->error() != QNetworkReply::NoError ? errorMessage(reply, body)
			                                                             : QStringLiteral("not Viger Chess's answer");
			emit loginFailed(QStringLiteral("No Viger Chess server at %1 (%2)").arg(_address, why));
			return;
		}
		next();
	});
}

void RookrelayAuth::createGuest()
{
	QNetworkRequest req(QUrl(_address + QStringLiteral("/x/guest")));
	QNetworkReply* reply = track(_nam.post(req, QByteArray()));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		reply->deleteLater();
		_reply = nullptr;
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError) {
			emit loginFailed(QStringLiteral("No guest: ") + errorMessage(reply, body));
			return;
		}
		const QJsonObject json = QJsonDocument::fromJson(body).object();
		const QString token = json.value(QStringLiteral("token")).toString();
		const QJsonObject user = json.value(QStringLiteral("user")).toObject();
		const QString username = user.value(QStringLiteral("username")).toString();
		if (token.isEmpty() || username.isEmpty()) {
			emit loginFailed(QStringLiteral("No guest token in the answer"));
			return;
		}
		emit loginSucceeded(token, username, user.value(QStringLiteral("kind")).toString(QStringLiteral("guest")));
	});
}

void RookrelayAuth::fetchAccount(const QString& token)
{
	QNetworkRequest req(QUrl(_address + QStringLiteral("/api/account")));
	req.setRawHeader("Authorization", ("Bearer " + token).toUtf8());
	QNetworkReply* reply = track(_nam.get(req));
	connect(reply, &QNetworkReply::finished, this, [this, reply, token]() {
		reply->deleteLater();
		_reply = nullptr;
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError) {
			emit loginFailed(QStringLiteral("Account fetch failed: ") + errorMessage(reply, body));
			return;
		}
		const QJsonObject json = QJsonDocument::fromJson(body).object();
		const QString username = json.value(QStringLiteral("username")).toString();
		if (username.isEmpty()) {
			emit loginFailed(QStringLiteral("Could not read username from account"));
			return;
		}
		emit loginSucceeded(token, username, json.value(QStringLiteral("kind")).toString(QStringLiteral("user")));
	});
}
