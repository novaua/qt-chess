#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTcpServer>
#include <QTimer>
#include <functional>

class QTcpSocket;

// BL-22: the game on the board for a browser (plan docs/BL-22-BroadcastPlan.md): a small HTTP server, read only,
// off until Settings turns it on. It knows no game: `source` gives the state as JSON (ChessConnector::
// broadcastState), asked again after update(), and a viewer can only read it.
//
// GET only: / (the page, :/broadcast), /fen, /pgn, /api/game, /events (Server-Sent Events: the state at once and
// after each change), /piece/wK.png. On this computer only (127.0.0.1), or on the local network: there every
// address begins with a random code, "/k7m2…/", new each time the server starts for the network.
class BroadcastServer : public QObject
{
	Q_OBJECT
	// Settings' (AppSettings keeps them; ChessGame.qml binds them).
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
	Q_PROPERTY(int  port    READ port    WRITE setPort    NOTIFY changed)
	Q_PROPERTY(bool network READ network WRITE setNetwork NOTIFY changed) // the local network too
	Q_PROPERTY(QString url   READ url   NOTIFY changed) // the address to open; "" while it isn't running
	Q_PROPERTY(QString error READ error NOTIFY changed) // why it isn't, though it is on
	Q_PROPERTY(int  viewers READ viewers NOTIFY viewersChanged) // pages open now

public:
	using Source = std::function<QJsonObject()>;

	static constexpr int MaxViewers = 30;
	static constexpr int MaxConnections = 100;
	static constexpr int MaxRequestSize = 8 * 1024;

	explicit BroadcastServer(Source source, QObject* parent = nullptr);
	~BroadcastServer() override;

	bool enabled() const { return _enabled; }
	void setEnabled(bool on);
	int  port() const { return _port; }
	void setPort(int port); // 0: any free one (tests)
	bool network() const { return _network; }
	void setNetwork(bool on);
	QString url() const;
	QString error() const { return _error; }
	int viewers() const { return int(_viewers.size()); }

	// Tests: a shorter wait; the network's rules, but this computer's address only (no question of Windows' firewall).
	void setRequestTimeout(int ms) { _requestTimeoutMs = ms; }
	void setLoopbackOnly() { _loopbackOnly = true; }

public slots:
	void update(); // the game changed: the viewers get the state once things settle (all changes of one move together)
	void updateAtOnce(); // a result: told now, as the game may be left before things settle (Resign and leave)

signals:
	void changed();
	void viewersChanged();

private:
	struct Answer {
		int status = 200;
		QByteArray contentType = "text/plain; charset=utf-8";
		QByteArray body;
		bool lasting = false; // a picture: the browser may keep it
	};

	void scheduleRestart(); // settings change one by one (QML bindings): one restart for all
	void restart();
	void checkAddress();
	void stop();
	void accept();
	void read(QTcpSocket* socket);
	void handle(QTcpSocket* socket, const QByteArray& head);
	Answer answerFor(const QString& path) const;
	void send(QTcpSocket* socket, const Answer& answer, bool withBody);
	void addViewer(QTcpSocket* socket);
	void refresh();   // _state from the source
	void publish();   // ... and to the viewers when it differs
	QByteArray event() const;
	static bool hostAllowed(const QByteArray& head);
	static QString networkAddress(); // this computer's on the local network; "" without one
	static Answer fileAnswer(const QString& file, const QByteArray& contentType, bool lasting = false);

	Source _source;
	QTcpServer _server;
	QTimer _settle;    // update() → publish()
	QTimer _keepAlive; // a comment line now and then: a dead viewer's connection is found out
	QTimer _restart;
	QTimer _addressCheck; // on the local network: its address comes late, or changes
	QList<QTcpSocket*> _viewers;
	int _connections = 0;
	QJsonObject _state;    // what is shown now
	QString _host;         // the address in url()
	QString _code;         // the network's; "" on this computer
	QString _error;
	int  _port = 8064;
	int  _requestTimeoutMs = 10000;
	bool _enabled = false;
	bool _network = false;
	bool _loopbackOnly = false;
};
