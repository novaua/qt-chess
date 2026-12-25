#pragma once

#include "../ChessQtTests/FakeLichess.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTemporaryDir>

// BL-53: GitHub for the UI tests, on 127.0.0.1, QML singleton `FakeDownloads` (`import ChessGuiTests`): the newest
// Stockfish release and its zip, which holds FakeUci as that Stockfish. Until setStockfish() there is no release (404).
class FakeDownloads : public QObject
{
	Q_OBJECT

public:
	explicit FakeDownloads(QObject* parent = nullptr);
	QString url() const { return _server.url(); }

	// The newest release: "19", an engine that says "Stockfish 19".
	Q_INVOKABLE void setStockfish(const QString& version);
	Q_INVOKABLE void setOnline(bool online) { _online = online; }  // false: every connection is dropped
	Q_INVOKABLE void setBroken(bool broken) { _broken = broken; }  // the zip comes with other bytes
	// The next zip stops half-way, until release().
	Q_INVOKABLE void hold() { _hold = true; }
	Q_INVOKABLE void release();
	Q_INVOKABLE int zipRequests() const { return _server.count("GET " + zipPath()); }

private:
	void onRequest(QTcpSocket* socket, const QString& path);
	QString zipPath() const;

	LichessTests::FakeLichess _server;
	QTemporaryDir _work;
	QString _version;
	QByteArray _zip;
	bool _online = true, _broken = false, _hold = false;
	QPointer<QTcpSocket> _held;
};
