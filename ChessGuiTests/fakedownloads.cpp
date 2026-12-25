#include "fakedownloads.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTcpSocket>

using LichessTests::FakeLichess;

// Beside the tests, not in %TEMP%, as TestSetup's data folder (Windows Defender).
FakeDownloads::FakeDownloads(QObject* parent)
	: QObject(parent)
	, _work(QCoreApplication::applicationDirPath() + QStringLiteral("/test-data/downloads-XXXXXX"))
{
	_server.onRequest = [this](QTcpSocket* socket, const QString&, const QString& path) { onRequest(socket, path); };
}

QString FakeDownloads::zipPath() const
{
	return QStringLiteral("/official-stockfish/Stockfish/releases/download/sf_%1/stockfish-windows-x86-64-universal.zip").arg(_version);
}

void FakeDownloads::setStockfish(const QString& version)
{
	_version = version;
	const QString folder = _work.filePath(version + QStringLiteral("/stockfish"));
	QDir().mkpath(folder);
	QFile::copy(QCoreApplication::applicationDirPath() + QStringLiteral("/FakeUci.exe"), folder + QStringLiteral("/FakeUci.exe"));
	QFile env(folder + QStringLiteral("/fakeuci.env"));
	if (env.open(QIODevice::WriteOnly | QIODevice::Truncate))
		env.write("FAKEUCI_NAME=Stockfish " + version.toUtf8() + "\n");
	env.close();
	QProcess tar;
	tar.setWorkingDirectory(_work.filePath(version));
	tar.start(qEnvironmentVariable("SystemRoot") + QStringLiteral("\\System32\\tar.exe"), { "-a", "-cf", "../sf.zip", "stockfish" });
	QFile zip(_work.filePath(QStringLiteral("sf.zip")));
	if (!tar.waitForFinished(30000) || tar.exitCode() != 0 || !zip.open(QIODevice::ReadOnly))
		qCritical() << "FakeDownloads: no zip was made";
	_zip = zip.readAll();
}

void FakeDownloads::onRequest(QTcpSocket* socket, const QString& path)
{
	if (!_online) {
		socket->abort();
		return;
	}
	if (_version.isEmpty() || (path != zipPath() && !path.contains(QStringLiteral("/repos/official-stockfish/")))) {
		FakeLichess::answer(socket, 404, "Not Found");
		return;
	}
	if (path != zipPath()) {
		const QJsonObject asset{
			{ "name", "stockfish-windows-x86-64-universal.zip" }, { "browser_download_url", url() + zipPath() }, { "size", _zip.size() },
			{ "digest", "sha256:" + QString::fromLatin1(QCryptographicHash::hash(_zip, QCryptographicHash::Sha256).toHex()) } };
		FakeLichess::json(socket, QJsonDocument(QJsonObject{ { "tag_name", "sf_" + _version }, { "assets", QJsonArray{ asset } } }).toJson());
		return;
	}
	const QByteArray body = _broken ? QByteArray(_zip.size(), 'x') : _zip;
	if (!_hold) {
		FakeLichess::bytes(socket, body, "application/zip");
		return;
	}
	_hold = false;
	_held = socket;
	socket->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n"
	              + body.left(body.size() / 2));
}

void FakeDownloads::release()
{
	if (!_held)
		return;
	_held->write(_zip.mid(_zip.size() / 2));
	FakeLichess::close(_held);
	_held = nullptr;
}
