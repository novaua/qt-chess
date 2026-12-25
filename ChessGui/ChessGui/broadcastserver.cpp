#include "stdafx.h"

#include "broadcastserver.h"

#include <QDebug>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUrl>
#include <algorithm>

namespace
{
	const QString OnBoard = QStringLiteral("onBoard");
	const QString Hidden = QStringLiteral("hidden");
	const QString ClockKey = QStringLiteral("clock");

	// Without the times: they go on by themselves (the page counts), so they alone are no news.
	QJsonObject withoutTimes(QJsonObject state)
	{
		QJsonObject clock = state.value(ClockKey).toObject();
		clock.remove(QStringLiteral("whiteMs"));
		clock.remove(QStringLiteral("blackMs"));
		state.insert(ClockKey, clock);
		return state;
	}

	QByteArray reason(int status)
	{
		switch (status) {
		case 200: return "OK";
		case 302: return "Found";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 503: return "Service Unavailable";
		default:  return "Bad Request";
		}
	}
}

BroadcastServer::BroadcastServer(Source source, QObject* parent)
	: QObject(parent)
	, _source(std::move(source))
{
	connect(&_server, &QTcpServer::newConnection, this, &BroadcastServer::accept);
	_settle.setSingleShot(true);
	_settle.setInterval(50);
	connect(&_settle, &QTimer::timeout, this, &BroadcastServer::publish);
	_restart.setSingleShot(true);
	_restart.setInterval(0);
	connect(&_restart, &QTimer::timeout, this, &BroadcastServer::restart);
	_addressCheck.setInterval(10000);
	connect(&_addressCheck, &QTimer::timeout, this, &BroadcastServer::checkAddress);
	_keepAlive.setInterval(15000);
	connect(&_keepAlive, &QTimer::timeout, this, [this]() {
		for (QTcpSocket* viewer : QList<QTcpSocket*>(_viewers))
			viewer->write(": still here\n\n");
	});
}

// The network came after the app did (a start right after login), or it is another one now.
void BroadcastServer::checkAddress()
{
	const QString host = networkAddress();
	if (host.isEmpty() || host == _host)
		return;
	if (!_server.isListening())
		return restart();
	_host = host; // it listens at every address already
	emit changed();
}

BroadcastServer::~BroadcastServer()
{
	stop();
}

void BroadcastServer::setEnabled(bool on)
{
	if (_enabled == on)
		return;
	_enabled = on;
	scheduleRestart();
}

void BroadcastServer::setPort(int port)
{
	if (_port == port)
		return;
	_port = port;
	scheduleRestart();
}

void BroadcastServer::setNetwork(bool on)
{
	if (_network == on)
		return;
	_network = on;
	scheduleRestart();
}

void BroadcastServer::scheduleRestart()
{
	stop(); // at once: "this computer only" and off mustn't wait
	_error.clear();
	_restart.start();
	emit changed();
}

void BroadcastServer::stop()
{
	_restart.stop();
	_settle.stop();
	_keepAlive.stop();
	_addressCheck.stop();
	_server.close();
	_host.clear();
	_code.clear();
	_state = QJsonObject(); // the last game goes with it
	const bool watched = !_viewers.isEmpty();
	_viewers.clear();
	for (QTcpSocket* socket : _server.findChildren<QTcpSocket*>()) {
		socket->disconnect(this);
		socket->abort();
		socket->deleteLater();
	}
	_connections = 0;
	if (watched)
		emit viewersChanged();
}

void BroadcastServer::restart()
{
	stop();
	_error.clear();
	if (_enabled) {
		const bool outside = _network && !_loopbackOnly;
		const QString host = outside ? networkAddress() : QStringLiteral("127.0.0.1");
		if (outside)
			_addressCheck.start();
		if (host.isEmpty())
			_error = tr("This computer isn't on a network.");
		else if (!_server.listen(outside ? QHostAddress(QHostAddress::AnyIPv4) : QHostAddress(QHostAddress::LocalHost), quint16(_port)))
			_error = _server.serverError() == QAbstractSocket::AddressInUseError
				? tr("Port %1 is used by another program. Choose another.").arg(_port)
				: tr("Port %1 can't be opened: %2").arg(_port).arg(_server.errorString());
		else {
			_host = host;
			if (_network) {
				static const QString letters = QStringLiteral("abcdefghjkmnpqrstuvwxyz23456789"); // none to mix up when typed
				for (int i = 0; i < 10; ++i)
					_code += letters.at(QRandomGenerator::system()->bounded(int(letters.size())));
			}
			refresh();
			_keepAlive.start();
		}
		// Never the code: a log goes into problem reports.
		qInfo() << "Broadcast:" << (_error.isEmpty() ? QStringLiteral("on, port %1, %2").arg(_server.serverPort())
			.arg(_network ? QStringLiteral("local network") : QStringLiteral("this computer")) : _error);
	}
	emit changed();
}

QString BroadcastServer::url() const
{
	if (!_server.isListening())
		return {};
	return QStringLiteral("http://%1:%2/%3").arg(_host).arg(_server.serverPort()).arg(_code.isEmpty() ? QString() : _code + '/');
}

// The adapter with a way out comes first in Windows' list; a virtual one's (a VM's, WSL's) address leads nowhere.
QString BroadcastServer::networkAddress()
{
	QString fallback;
	for (const QNetworkInterface& adapter : QNetworkInterface::allInterfaces()) {
		const auto flags = adapter.flags();
		if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
			|| flags.testFlag(QNetworkInterface::IsLoopBack))
			continue;
		const bool real = adapter.type() == QNetworkInterface::Ethernet || adapter.type() == QNetworkInterface::Wifi;
		const bool isVirtual = adapter.humanReadableName().startsWith(QLatin1String("vEthernet"));
		for (const QNetworkAddressEntry& entry : adapter.addressEntries()) {
			const QHostAddress address = entry.ip();
			if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLinkLocal())
				continue;
			if (real && !isVirtual && address.isPrivateUse())
				return address.toString();
			if (fallback.isEmpty())
				fallback = address.toString();
		}
	}
	return fallback;
}

void BroadcastServer::accept()
{
	while (QTcpSocket* socket = _server.nextPendingConnection()) {
		connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
		if (_connections >= MaxConnections) {
			socket->abort();
			continue;
		}
		++_connections;
		connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
			--_connections;
			if (_viewers.removeOne(socket))
				emit viewersChanged();
		});
		connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { read(socket); });
		// A connection that asks nothing, or doesn't take its answer, isn't kept.
		QTimer::singleShot(_requestTimeoutMs, socket, [this, socket]() {
			if (!_viewers.contains(socket))
				socket->abort();
		});
	}
}

void BroadcastServer::read(QTcpSocket* socket)
{
	if (socket->property("answered").toBool()) {
		socket->readAll(); // nothing more is listened to
		return;
	}
	const QByteArray received = socket->peek(MaxRequestSize);
	const qsizetype end = received.indexOf("\r\n\r\n");
	if (end < 0) {
		if (received.size() >= MaxRequestSize)
			socket->abort();
		return;
	}
	socket->setProperty("answered", true);
	socket->readAll();
	handle(socket, received.left(end));
}

// A web page elsewhere can point its own name at this computer and read the answers (DNS rebinding): only the
// address itself, or localhost, is served.
bool BroadcastServer::hostAllowed(const QByteArray& head)
{
	for (const QByteArray& line : head.split('\n')) {
		if (!line.toLower().startsWith("host:"))
			continue;
		const QString host = QUrl(QStringLiteral("http://") + QString::fromLatin1(line.mid(5).trimmed())).host();
		return host == QLatin1String("localhost") || !QHostAddress(host).isNull();
	}
	return false;
}

void BroadcastServer::handle(QTcpSocket* socket, const QByteArray& head)
{
	const QList<QByteArray> request = head.left(head.indexOf('\r') < 0 ? head.size() : head.indexOf('\r')).split(' ');
	const QByteArray method = request.value(0);
	const bool get = method == "GET";
	if (request.size() != 3 || !request.at(2).startsWith("HTTP/1."))
		return send(socket, { 400, "text/plain", "Bad request\n" }, true);
	if (!get && method != "HEAD")
		return send(socket, { 405, "text/plain", "Only reading is possible\n" }, true);
	if (!hostAllowed(head))
		return send(socket, { 403, "text/plain", "Open the address that Chess++ shows\n" }, get);

	QString path = QString::fromLatin1(request.at(1)).section('?', 0, 0);
	if (!_code.isEmpty()) {
		if (path == '/' + _code) // its last slash forgotten: the page's own addresses need it
			return send(socket, { 302, "text/plain", {} }, get);
		if (!path.startsWith('/' + _code + '/'))
			return send(socket, { 404, "text/plain", "Not found\n" }, get);
		path = path.mid(1 + _code.size());
	}
	if (path == QLatin1String("/events") && get)
		return addViewer(socket);
	send(socket, answerFor(path), get);
}

// static
BroadcastServer::Answer BroadcastServer::fileAnswer(const QString& file, const QByteArray& contentType, bool lasting)
{
	QFile in(file);
	if (!in.open(QIODevice::ReadOnly))
		return { 404, "text/plain", "Not found\n" };
	return { 200, contentType, in.readAll(), lasting };
}

BroadcastServer::Answer BroadcastServer::answerFor(const QString& path) const
{
	if (path == QLatin1String("/"))
		return fileAnswer(QStringLiteral(":/broadcast/viewer.html"), "text/html; charset=utf-8");
	if (path == QLatin1String("/viewer.css"))
		return fileAnswer(QStringLiteral(":/broadcast/viewer.css"), "text/css; charset=utf-8");
	if (path == QLatin1String("/viewer.js"))
		return fileAnswer(QStringLiteral(":/broadcast/viewer.js"), "text/javascript; charset=utf-8");
	// "/piece/wN.png" → :/pics/white/n.png: those pictures' letter case is FEN's reversed.
	if (path.size() == 13 && path.startsWith(QLatin1String("/piece/")) && path.endsWith(QLatin1String(".png"))) {
		const bool white = path.at(7) == 'w';
		const QChar piece = path.at(8);
		if ((white || path.at(7) == 'b') && QStringLiteral("KQRBNP").contains(piece))
			return fileAnswer(white ? QStringLiteral(":/pics/white/%1.png").arg(piece.toLower())
			                        : QStringLiteral(":/pics/black/%1.png").arg(piece), "image/png", true);
	}

	// The state now, times included (_state's may be some seconds old).
	const QJsonObject now = _source();
	const QJsonObject state = now.value(OnBoard).toBool() || now.value(Hidden).toBool() ? now : _state;
	if (path == QLatin1String("/api/game"))
		return { 200, "application/json; charset=utf-8", QJsonDocument(state).toJson(QJsonDocument::Compact) };
	if (path == QLatin1String("/fen") || path == QLatin1String("/pgn")) {
		const QString text = state.value(path.mid(1)).toString();
		if (text.isEmpty())
			return { 404, "text/plain; charset=utf-8", state.value(Hidden).toBool()
				? "An online game is being played: it is shown when it is over\n" : "No game on the board\n" };
		return { 200, "text/plain; charset=utf-8", text.trimmed().toUtf8() + '\n' };
	}
	return { 404, "text/plain", "Not found\n" };
}

void BroadcastServer::send(QTcpSocket* socket, const Answer& answer, bool withBody)
{
	QByteArray head = "HTTP/1.1 " + QByteArray::number(answer.status) + ' ' + reason(answer.status) + "\r\n";
	if (answer.status == 302)
		head += "Location: /" + _code.toLatin1() + "/\r\n";
	if (answer.status == 405)
		head += "Allow: GET, HEAD\r\n";
	head += "Content-Type: " + answer.contentType + "\r\nContent-Length: " + QByteArray::number(answer.body.size())
		+ "\r\nCache-Control: " + (answer.lasting ? "max-age=3600" : "no-store")
		+ "\r\nContent-Security-Policy: default-src 'self'; frame-ancestors 'none'"
		  "\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n";
	socket->write(withBody ? head + answer.body : head);
	socket->disconnectFromHost();
}

void BroadcastServer::addViewer(QTcpSocket* socket)
{
	if (_viewers.size() >= MaxViewers)
		return send(socket, { 503, "text/plain", "Too many are watching\n" }, true);
	socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-store\r\n"
	              "X-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\nretry: 2000\n\n");
	publish(); // the others first: a change still settling mustn't pass them by
	socket->write(event());
	_viewers << socket;
	emit viewersChanged();
}

QByteArray BroadcastServer::event() const
{
	QJsonObject state = _state;
	state.remove(QStringLiteral("pgn")); // the page doesn't need it
	return "data: " + QJsonDocument(state).toJson(QJsonDocument::Compact) + "\n\n";
}

void BroadcastServer::update()
{
	if (_server.isListening() && !_settle.isActive())
		_settle.start();
}

void BroadcastServer::updateAtOnce()
{
	if (!_server.isListening())
		return;
	publish();
	update(); // what this change still brings
}

void BroadcastServer::refresh()
{
	const QJsonObject now = _source();
	if (now.value(OnBoard).toBool() || now.value(Hidden).toBool())
		_state = now;
	else if (_state.value(OnBoard).toBool()) { // the game was left: its last position stays, as over
		_state.insert(OnBoard, false);
		_state.remove(ClockKey);
	}
	else if (_state.value(Hidden).toBool() || _state.isEmpty())
		_state = now;
}

void BroadcastServer::publish()
{
	const QJsonObject before = withoutTimes(_state);
	refresh();
	if (withoutTimes(_state) == before)
		return;
	const QByteArray data = event();
	for (QTcpSocket* viewer : QList<QTcpSocket*>(_viewers)) {
		if (viewer->bytesToWrite() > 1024 * 1024)
			viewer->abort(); // it doesn't read
		else
			viewer->write(data);
	}
}
