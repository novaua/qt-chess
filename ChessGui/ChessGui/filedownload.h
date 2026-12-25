#pragma once

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

class QNetworkReply;

// One file from the web to the disk (BL-53, docs/BL-53-DownloadEnginesPlan.md), never whole in memory: over HTTPS
// only, every redirect too; its size and its SHA-256 must be the expected ones, else the file is deleted and the
// download failed. No byte for StallMs is a failure. One download at a time per object; nothing is asked before start().
class FileDownload : public QObject
{
	Q_OBJECT

public:
	static constexpr int StallMs = 30000;

	explicit FileDownload(QObject* parent = nullptr);
	~FileDownload() override; // a running one is cancelled

	// `path`: the file to write (its folder is there); `sha256` in hex. A running download is cancelled first.
	void start(const QUrl& url, const QString& path, qint64 size, const QByteArray& sha256);
	void cancel(); // the file is deleted; no signal
	bool running() const { return !_reply.isNull(); }

	void setStallTimeout(int ms) { _stallMs = ms; } // tests

	// HTTPS, or HTTP to 127.0.0.1 once a test allowed it.
	static bool isAllowed(const QUrl& url);
	static void allowLocalHttpForTest(bool on) { _localHttp = on; }
	// What a failed request came to, for the player: "Couldn't reach github.com."
	static QString errorText(const QNetworkReply& reply);

signals:
	void progress(qint64 received, qint64 size);
	void finished(bool ok, const QString& error); // error: a sentence, "" when ok

private:
	void onReadyRead();
	void onFinished();
	void drop();                     // the reply, without a signal
	void fail(const QString& error);

	static bool _localHttp;

	QNetworkAccessManager _nam;
	QPointer<QNetworkReply> _reply;
	QFile _file;
	QCryptographicHash _hash{ QCryptographicHash::Sha256 };
	QByteArray _sha256;
	qint64 _size = 0, _received = 0;
	int _stallMs = StallMs;
	int _request = 0; // a refusal still to be told of a start that was cancelled is dropped
};
