#pragma once

#include "../ChessQtTests/FakeLichess.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTemporaryDir>

// BL-53: GitHub for the UI tests, on 127.0.0.1, QML singleton `FakeDownloads` (`import ChessGuiTests`): the newest
// Stockfish and Lc0 releases and their zips, which hold FakeUci as that engine. Until setStockfish() and setLc0() there is no
// release (404). The Maia networks are always there, each of them networkFile().
class FakeDownloads : public QObject
{
	Q_OBJECT

public:
	explicit FakeDownloads(QObject* parent = nullptr);
	QString url() const { return _server.url(); }

	// The newest release: "19", an engine that says "Stockfish 19".
	Q_INVOKABLE void setStockfish(const QString& version);
	Q_INVOKABLE void setLc0(const QString& version); // "0.32.1": "Lc0 v0.32.1", which plays with networks
	static QByteArray networkFile() { return "a network"; }
	Q_INVOKABLE void setOnline(bool online) { _online = online; }  // false: every connection is dropped
	Q_INVOKABLE void setBroken(bool broken) { _broken = broken; }  // a file comes with other bytes
	Q_INVOKABLE void setMissing(const QString& file) { _missing = file; } // 404 for the paths that end so; "" none
	// The next file stops half-way, until release().
	Q_INVOKABLE void hold() { _hold = true; }
	Q_INVOKABLE void release();
	Q_INVOKABLE int zipRequests() const { return _server.count("GET " + _stockfish.zipPath()); } // Stockfish's
	Q_INVOKABLE int networkRequests() const;

private:
	struct Release
	{
		QString repository, tag, asset; // "sf_19"
		QByteArray zip;
		QString zipPath() const { return QLatin1Char('/') + repository + "/releases/download/" + tag + QLatin1Char('/') + asset; }
	};

	void onRequest(QTcpSocket* socket, const QString& path);
	QByteArray makeZip(const QString& name, const QByteArray& env);

	LichessTests::FakeLichess _server;
	QTemporaryDir _work;
	Release _stockfish, _lc0;
	QString _missing;
	QByteArray _rest; // of the held file
	bool _online = true, _broken = false, _hold = false;
	QPointer<QTcpSocket> _held;
};
