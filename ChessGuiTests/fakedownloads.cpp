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

#include <algorithm>

using LichessTests::FakeLichess;

// Beside the tests, not in %TEMP%, as TestSetup's data folder (Windows Defender).
FakeDownloads::FakeDownloads(QObject* parent)
	: QObject(parent)
	, _work(QCoreApplication::applicationDirPath() + QStringLiteral("/test-data/downloads-XXXXXX"))
{
	_server.onRequest = [this](QTcpSocket* socket, const QString&, const QString& path) { onRequest(socket, path); };
}

// A zip of a folder `name` with FakeUci, made by its fakeuci.env another engine.
QByteArray FakeDownloads::makeZip(const QString& name, const QByteArray& env)
{
	const QString folder = _work.filePath(name + QStringLiteral("/engine"));
	QDir().mkpath(folder);
	QFile::copy(QCoreApplication::applicationDirPath() + QStringLiteral("/FakeUci.exe"), folder + QStringLiteral("/FakeUci.exe"));
	QFile file(folder + QStringLiteral("/fakeuci.env"));
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		file.write(env);
	file.close();
	QProcess tar;
	tar.setWorkingDirectory(_work.filePath(name));
	tar.start(qEnvironmentVariable("SystemRoot") + QStringLiteral("\\System32\\tar.exe"), { "-a", "-cf", "../made.zip", "engine" });
	QFile zip(_work.filePath(QStringLiteral("made.zip")));
	if (!tar.waitForFinished(30000) || tar.exitCode() != 0 || !zip.open(QIODevice::ReadOnly))
		qCritical() << "FakeDownloads: no zip was made";
	return zip.readAll();
}

void FakeDownloads::setStockfish(const QString& version)
{
	_stockfish = { "official-stockfish/Stockfish", "sf_" + version, "stockfish-windows-x86-64-universal.zip",
	               makeZip("stockfish-" + version, "FAKEUCI_NAME=Stockfish " + version.toUtf8() + "\n") };
}

void FakeDownloads::setLc0(const QString& version)
{
	_lc0 = { "LeelaChessZero/lc0", "v" + version, "lc0-v" + version + "-windows-cpu-dnnl.zip",
	         makeZip("lc0-" + version, "FAKEUCI_NAME=Lc0 v" + version.toUtf8()
	                 + "\nFAKEUCI_NETWORKS=1\nFAKEUCI_WITHOUT=UCI_Elo UCI_LimitStrength\n") };
}

int FakeDownloads::networkRequests() const
{
	return (int)std::count_if(_server.requests.begin(), _server.requests.end(),
		[](const QString& request) { return request.startsWith(QStringLiteral("GET /CSSLab/maia-chess/")); });
}

void FakeDownloads::onRequest(QTcpSocket* socket, const QString& path)
{
	if (!_online) {
		socket->abort();
		return;
	}
	QByteArray body;
	for (const Release* release : { &_stockfish, &_lc0 }) {
		if (release->zip.isEmpty())
			continue;
		if (path == release->zipPath())
			body = release->zip;
		else if (path == QStringLiteral("/repos/") + release->repository + QStringLiteral("/releases/latest")) {
			const QJsonObject asset{
				{ "name", release->asset }, { "browser_download_url", url() + release->zipPath() }, { "size", release->zip.size() },
				{ "digest", "sha256:" + QString::fromLatin1(QCryptographicHash::hash(release->zip, QCryptographicHash::Sha256).toHex()) } };
			FakeLichess::json(socket, QJsonDocument(QJsonObject{ { "tag_name", release->tag }, { "assets", QJsonArray{ asset } } }).toJson());
			return;
		}
	}
	if (path.startsWith(QStringLiteral("/CSSLab/maia-chess/releases/download/")))
		body = networkFile();
	if (body.isEmpty() || (!_missing.isEmpty() && path.endsWith(_missing))) {
		FakeLichess::answer(socket, 404, "Not Found");
		return;
	}
	if (_broken)
		body.fill('x');
	if (!_hold) {
		FakeLichess::bytes(socket, body, "application/octet-stream");
		return;
	}
	_hold = false;
	_held = socket;
	_rest = body.mid(body.size() / 2);
	socket->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n"
	              + body.left(body.size() / 2));
}

void FakeDownloads::release()
{
	if (!_held)
		return;
	_held->write(_rest);
	FakeLichess::close(_held);
	_held = nullptr;
}
