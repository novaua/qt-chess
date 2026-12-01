#pragma once
#include "rookrelayconnector_global.h"
#include "OnlineAuth.h"
#include <QNetworkAccessManager>
#include <functional>

class QNetworkReply;

// rookrelay's sign-in (LI-18 step 5b): first GET /x/health (a clear "no rookrelay server at this address"),
// then a new guest (POST /x/guest: its token and name) or a pasted personal token (GET /api/account). No
// browser sign-in. Only the server's own address is asked: a token is checked where it will be used.
class ROOKRELAYCONNECTOR_EXPORT RookrelayAuth : public OnlineAuth
{
	Q_OBJECT

public:
	explicit RookrelayAuth(const QString& address, QObject* parent = nullptr);
	void startLogin() override;                    // none: fails at once
	void useToken(const QString& token) override;
	void startGuest() override;
	void cancel() override;

private:
	// GET /x/health, then `next` when it is rookrelay's answer; else loginFailed.
	void checkServer(const std::function<void()>& next);
	void fetchAccount(const QString& token);
	void createGuest();
	QNetworkReply* track(QNetworkReply* reply);
	QString errorMessage(const QNetworkReply* reply, const QByteArray& body) const;

	QString               _address;
	QNetworkAccessManager _nam;
	QNetworkReply*        _reply = nullptr; // the request in flight
};
