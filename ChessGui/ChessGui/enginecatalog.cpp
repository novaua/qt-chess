#include "stdafx.h"
#include "enginecatalog.h"

#include "filedownload.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <algorithm>

// ── EngineDownload ───────────────────────────────────────────────────────────

EngineDownload::EngineDownload(Kind kind, const QJsonObject& entry)
	: _kind(kind)
	, _id(entry.value(QStringLiteral("id")).toString())
	, _name(entry.value(QStringLiteral("name")).toString())
	, _about(entry.value(QStringLiteral("about")).toString())
	, _version(entry.value(QStringLiteral("version")).toString())
	, _exePattern(entry.value(QStringLiteral("exe")).toString())
	, _repository(entry.value(QStringLiteral("repository")).toString())
	, _tag(entry.value(QStringLiteral("tag")).toString())
	, _asset(entry.value(QStringLiteral("asset")).toString())
	, _licence(entry.value(QStringLiteral("licence")).toString())
	, _page(entry.value(QStringLiteral("page")).toString())
	, _licenceUrl(entry.value(QStringLiteral("licenceUrl")).toString())
	, _url(entry.value(QStringLiteral("url")).toString())
	, _size(entry.value(QStringLiteral("size")).toInteger(0))
	, _sha256(entry.value(QStringLiteral("sha256")).toString().toLatin1())
{
}

// static
bool EngineDownload::isSha256(const QByteArray& hex)
{
	static const QRegularExpression re(QStringLiteral("^[0-9a-f]{64}$"));
	return re.match(QString::fromLatin1(hex)).hasMatch();
}

bool EngineDownload::isValid() const
{
	if (_id.isEmpty() || _name.isEmpty() || _licence.isEmpty() || !_page.isValid() || !_licenceUrl.isValid())
		return false;
	return _kind == Kind::Network ? isReady()
		: !_repository.isEmpty() && !_tag.isEmpty() && !_asset.isEmpty() && !_exePattern.isEmpty();
}

bool EngineDownload::isReady() const
{
	return !_id.isEmpty() && !_version.isEmpty() && FileDownload::isAllowed(_url) && _size > 0 && isSha256(_sha256);
}

EngineDownload EngineDownload::withRelease(const QJsonObject& release, const QString& site) const
{
	EngineDownload d = *this;
	d._version.clear();
	d._url.clear();
	const auto tag = QRegularExpression(_tag).match(release.value(QStringLiteral("tag_name")).toString());
	if (!tag.hasMatch() || release.value(QStringLiteral("prerelease")).toBool() || release.value(QStringLiteral("draft")).toBool())
		return d;
	const QRegularExpression asset(_asset);
	for (const QJsonValue& value : release.value(QStringLiteral("assets")).toArray()) {
		const QJsonObject o = value.toObject();
		if (!asset.match(o.value(QStringLiteral("name")).toString()).hasMatch())
			continue;
		const QString url = o.value(QStringLiteral("browser_download_url")).toString();
		const QString digest = o.value(QStringLiteral("digest")).toString();
		if (!url.startsWith(site + QLatin1Char('/') + _repository + QStringLiteral("/releases/download/"))
		    || !digest.startsWith(QStringLiteral("sha256:")))
			continue;
		d._version = tag.captured(1); // digits and dots (the pattern's): it names a folder
		d._url = QUrl(url);
		d._size = o.value(QStringLiteral("size")).toInteger(0);
		d._sha256 = digest.mid(7).toLower().toLatin1();
		break;
	}
	return d;
}

// static
QString EngineDownload::megabytes(qint64 bytes)
{
	return QStringLiteral("%1 MB").arg(qMax<qint64>(1, (bytes + 500000) / 1000000));
}

void EngineDownload::setContentForTest(const QString& site, const QByteArray& content)
{
	_url = QUrl(site + _url.path());
	_size = content.size();
	_sha256 = QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex();
}

// static
EngineDownload EngineDownload::forTest(Kind kind, const QString& id, const QString& name, const QString& version,
                                       const QString& exePattern, const QUrl& url, qint64 size, const QByteArray& sha256)
{
	EngineDownload d;
	d._kind = kind;
	d._id = id;
	d._name = name;
	d._version = version;
	d._exePattern = exePattern;
	d._url = url;
	d._size = size;
	d._sha256 = sha256;
	return d;
}

// ── EngineCatalog ────────────────────────────────────────────────────────────

QString EngineCatalog::_api = QStringLiteral("https://api.github.com");
QString EngineCatalog::_site = QStringLiteral("https://github.com");
QString EngineCatalog::_testExe;
QByteArray EngineCatalog::_testNetwork;

// static
void EngineCatalog::setSitesForTest(const QString& api, const QString& site, const QString& exePattern, const QByteArray& network)
{
	_testNetwork = network;
	_testExe = exePattern;
	_api = api;
	_site = site;
}

EngineCatalog::EngineCatalog(QObject* parent)
	: QObject(parent)
{
	QFile file(QStringLiteral(":/engines/downloads.json"));
	if (!file.open(QIODevice::ReadOnly)) {
		qWarning() << "Engines: the list of downloads isn't in the app";
		return;
	}
	const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
	for (const QJsonValue& value : root.value(QStringLiteral("engines")).toArray()) {
		const EngineDownload d(EngineDownload::Kind::Engine, value.toObject());
		if (d.isValid())
			_engines.append({ d });
		else
			qWarning() << "Engines: a download that can't be used:" << d.id();
	}
	for (const QJsonValue& value : root.value(QStringLiteral("networks")).toArray()) {
		EngineDownload d(EngineDownload::Kind::Network, value.toObject());
		if (!_testNetwork.isEmpty())
			d.setContentForTest(_site, _testNetwork);
		if (d.isValid())
			_networks.append(d);
		else
			qWarning() << "Engines: a network that can't be used:" << d.id();
	}
}

// The replies are the manager's children and may still say finished while it goes: not to this object any more.
EngineCatalog::~EngineCatalog()
{
	for (QNetworkReply* reply : _nam.findChildren<QNetworkReply*>())
		reply->disconnect(this);
}

QList<EngineDownload> EngineCatalog::engines() const
{
	QList<EngineDownload> list;
	for (const Engine& e : _engines)
		list.append(e.download);
	return list;
}

EngineDownload EngineCatalog::find(const QString& id) const
{
	for (const EngineDownload& d : engines() + _networks)
		if (d.id() == id)
			return d;
	return EngineDownload();
}

EngineCatalog::Engine* EngineCatalog::findEngine(const QString& id)
{
	const auto it = std::find_if(_engines.begin(), _engines.end(), [&id](const Engine& e) { return e.download.id() == id; });
	return it == _engines.end() ? nullptr : &*it;
}

EngineCatalog::State EngineCatalog::state(const QString& engineId) const
{
	const Engine* e = const_cast<EngineCatalog*>(this)->findEngine(engineId);
	return e ? e->state : State::NotFound;
}

QString EngineCatalog::error(const QString& engineId) const
{
	const Engine* e = const_cast<EngineCatalog*>(this)->findEngine(engineId);
	return e ? e->error : QString();
}

bool EngineCatalog::refreshing() const
{
	return std::any_of(_engines.begin(), _engines.end(), [](const Engine& e) { return e.state == State::Asking; });
}

void EngineCatalog::refresh()
{
	QStringList asked;
	for (Engine& e : _engines) {
		if (e.state == State::Asking || e.state == State::Ready)
			continue;
		e.state = State::Asking;
		e.error.clear();
		const QString id = e.download.id();
		asked.append(id);
		QNetworkRequest request(QUrl(_api + QStringLiteral("/repos/") + e.download.repository() + QStringLiteral("/releases/latest")));
		request.setRawHeader("Accept", "application/vnd.github+json");
		request.setTransferTimeout(15000);
		QNetworkReply* reply = _nam.get(request); // redirects: Qt's own policy, never from HTTPS to HTTP
		connect(reply, &QNetworkReply::finished, this, [this, id, reply] { onAnswer(id, reply); });
	}
	for (const QString& id : asked)
		emit changed(id);
}

void EngineCatalog::onAnswer(const QString& id, QNetworkReply* reply)
{
	reply->deleteLater();
	Engine* e = findEngine(id);
	if (reply->error() != QNetworkReply::NoError) {
		qWarning().noquote() << "Engines: the newest" << id << "isn't known:" << reply->errorString();
		e->state = State::Failed;
		e->error = FileDownload::errorText(*reply);
	} else {
		const EngineDownload found = e->download.withRelease(QJsonDocument::fromJson(reply->readAll()).object(), _site);
		if (found.isReady()) {
			e->download = found;
			if (!_testExe.isEmpty())
				e->download.setExePatternForTest(_testExe);
			e->state = State::Ready;
		} else {
			qWarning().noquote() << "Engines: the newest" << id << "release has no file that fits";
			e->state = State::NotFound;
		}
	}
	emit changed(id);
	if (!refreshing())
		emit refreshed();
}
