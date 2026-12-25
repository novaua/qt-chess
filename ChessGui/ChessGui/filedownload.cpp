#include "stdafx.h"
#include "filedownload.h"

#include <QDebug>
#include <QNetworkReply>
#include <QNetworkRequest>

bool FileDownload::_localHttp = false;

FileDownload::FileDownload(QObject* parent)
	: QObject(parent)
{
}

FileDownload::~FileDownload()
{
	cancel();
}

// static
bool FileDownload::isAllowed(const QUrl& url)
{
	return url.isValid() && (url.scheme() == QLatin1String("https")
		|| (_localHttp && url.scheme() == QLatin1String("http") && url.host() == QLatin1String("127.0.0.1")));
}

// static
QString FileDownload::errorText(const QNetworkReply& reply)
{
	const QString host = reply.url().host();
	const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
	if (status == 403 || status == 429)
		return QStringLiteral("%1 asks to wait. Try again later.").arg(host);
	if (status == 404)
		return QStringLiteral("%1 doesn't have the file any more.").arg(host);
	if (status >= 400)
		return QStringLiteral("%1 answered with an error (%2).").arg(host).arg(status);
	if (reply.error() == QNetworkReply::OperationCanceledError || reply.error() == QNetworkReply::TimeoutError)
		return QStringLiteral("%1 stopped answering.").arg(host); // the transfer timeout: our own cancel tells nobody
	if (status == 200)
		return QStringLiteral("The connection to %1 was lost.").arg(host);
	return QStringLiteral("Couldn't reach %1.").arg(host);
}

void FileDownload::start(const QUrl& url, const QString& path, qint64 size, const QByteArray& sha256)
{
	cancel();
	_size = size;
	_received = 0;
	_sha256 = sha256.toLower();
	_hash.reset();
	_file.setFileName(path);

	QNetworkRequest request(url);
	request.setTransferTimeout(_stallMs); // no byte for that long, not the whole download's time
	request.setRawHeader("Accept-Encoding", "identity"); // the file's own bytes: a .gz isn't unpacked on the way
	// Each redirect is looked at below: GitHub sends to another host, and never may one lead off HTTPS.
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);

	// Told by a signal like any other failure, but never from inside start().
	QString refused;
	if (!isAllowed(url))
		refused = QStringLiteral("The address isn't a safe one (HTTPS).");
	else if (!_file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		refused = QStringLiteral("The file can't be written: %1").arg(_file.errorString());
	if (!refused.isEmpty()) {
		QMetaObject::invokeMethod(this, [this, refused, request = _request] {
			if (request == _request)
				emit finished(false, refused);
		}, Qt::QueuedConnection);
		return;
	}

	_reply = _nam.get(request);
	connect(_reply, &QNetworkReply::redirected, this, [this](const QUrl& target) {
		if (isAllowed(target))
			emit _reply->redirectAllowed();
		else
			fail(QStringLiteral("The download was sent to an address that isn't safe (HTTPS)."));
	});
	connect(_reply, &QNetworkReply::readyRead, this, &FileDownload::onReadyRead);
	connect(_reply, &QNetworkReply::finished, this, &FileDownload::onFinished);
}

void FileDownload::onReadyRead()
{
	if (_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
		return; // an error's page
	const QByteArray data = _reply->readAll();
	if (data.isEmpty())
		return;
	_received += data.size();
	if (_received > _size) {
		fail(QStringLiteral("The file is bigger than it should be."));
		return;
	}
	if (_file.write(data) != data.size()) {
		fail(QStringLiteral("The file can't be written: %1").arg(_file.errorString()));
		return;
	}
	_hash.addData(data);
	emit progress(_received, _size);
}

void FileDownload::onFinished()
{
	if (_reply->error() != QNetworkReply::NoError) {
		qWarning().noquote() << "Download failed:" << _reply->errorString();
		fail(errorText(*_reply));
		return;
	}
	onReadyRead(); // what is left
	if (!_reply)
		return; // that failed, or its progress was answered with cancel()
	if (_received != _size) {
		fail(QStringLiteral("The file isn't complete."));
		return;
	}
	if (_hash.result().toHex() != _sha256) {
		fail(QStringLiteral("The file isn't the one that was published (its SHA-256 differs)."));
		return;
	}
	if (!_file.flush()) {
		fail(QStringLiteral("The file can't be written: %1").arg(_file.errorString()));
		return;
	}
	_file.close();
	drop();
	emit finished(true, QString());
}

void FileDownload::drop()
{
	if (!_reply)
		return;
	QNetworkReply* reply = _reply;
	_reply.clear();
	reply->disconnect(this);
	if (reply->isRunning())
		reply->abort();
	reply->deleteLater();
}

void FileDownload::cancel()
{
	++_request;
	if (!_reply)
		return;
	drop();
	_file.close();
	_file.remove();
}

void FileDownload::fail(const QString& error)
{
	cancel();
	emit finished(false, error);
}
