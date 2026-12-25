#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QJsonObject;
class QNetworkReply;

// A file that the app can download (BL-53): an engine's zip or a network. What the player is told of it, and once
// the version is known (`isReady`) the file: its address, size and SHA-256.
class EngineDownload
{
public:
	enum class Kind { Engine, Network };

	EngineDownload() = default;
	// An entry of downloads.json: a network is ready at once, an engine once withRelease() found its file.
	EngineDownload(Kind kind, const QJsonObject& entry);

	Kind kind() const { return _kind; }
	QString id() const { return _id; }                 // "stockfish", "maia-1100"
	QString name() const { return _name; }             // "Stockfish"; a network's file name
	QString about() const { return _about; }
	QString version() const { return _version; }       // "19"
	QString exePattern() const { return _exePattern; } // "stockfish*.exe", somewhere in the zip
	QString repository() const { return _repository; } // "official-stockfish/Stockfish"
	QUrl page() const { return _page; }                // where a person can download it
	QString licence() const { return _licence; }
	QUrl licenceUrl() const { return _licenceUrl; }
	QUrl url() const { return _url; }
	qint64 size() const { return _size; }
	QByteArray sha256() const { return _sha256; }      // hex, lower case

	bool isValid() const;  // the entry can be used
	bool isReady() const;  // the file is known
	// "stockfish-19": the engine's folder under <data>\engines\.
	QString folderName() const { return _id + QLatin1Char('-') + _version; }

	// The same engine with the file of a release (GitHub's API); not ready when the release has none that fits:
	// another tag, no asset of that name, no SHA-256, or an address outside the repository's releases on `site`.
	EngineDownload withRelease(const QJsonObject& release, const QString& site) const;

	static QString megabytes(qint64 bytes); // "81 MB", at least 1

	// The tests': another engine in the zip; a network with other content, on another site; a file of their own.
	void setExePatternForTest(const QString& pattern) { _exePattern = pattern; }
	void setContentForTest(const QString& site, const QByteArray& content);
	static EngineDownload forTest(Kind kind, const QString& id, const QString& name, const QString& version,
	                              const QString& exePattern, const QUrl& url, qint64 size, const QByteArray& sha256);

private:
	static bool isSha256(const QByteArray& hex);

	Kind _kind = Kind::Engine;
	QString _id, _name, _about, _version, _exePattern, _repository, _tag, _asset, _licence;
	QUrl _page, _licenceUrl, _url;
	qint64 _size = 0;
	QByteArray _sha256;
};

// What can be downloaded (BL-53): `:/engines/downloads.json`, the engines Stockfish and Lc0 (their newest stable
// release, asked of GitHub by refresh() and never before) and the Maia networks (fixed files, their SHA-256 ours).
class EngineCatalog : public QObject
{
	Q_OBJECT

public:
	enum class State { NotAsked, Asking, Ready, NotFound, Failed }; // NotFound: the newest release has no file that fits

	explicit EngineCatalog(QObject* parent = nullptr);
	~EngineCatalog() override;

	QList<EngineDownload> engines() const;
	QList<EngineDownload> networks() const { return _networks; }
	EngineDownload find(const QString& id) const; // not valid when there is none
	State state(const QString& engineId) const;
	QString error(const QString& engineId) const; // Failed: "Couldn't reach api.github.com."

	// Asks for each engine's newest release that isn't known or being asked for yet: refreshed() when all answered.
	void refresh();
	bool refreshing() const;

	// The tests': GitHub's API and its site, "http://127.0.0.1:1234"; the engine's file in the zip, when it isn't the
	// list's ("FakeUci.exe"); what each network's file holds there ("": the networks stay GitHub's), for the catalogs
	// made from then on.
	static void setSitesForTest(const QString& api, const QString& site, const QString& exePattern = QString(),
	                            const QByteArray& network = QByteArray());

signals:
	void changed(const QString& engineId); // its state
	void refreshed();

private:
	struct Engine
	{
		EngineDownload download;
		State state = State::NotAsked;
		QString error;
	};

	void onAnswer(const QString& id, QNetworkReply* reply);
	Engine* findEngine(const QString& id);

	static QString _api, _site, _testExe;
	static QByteArray _testNetwork;

	QNetworkAccessManager _nam;
	QList<Engine> _engines;
	QList<EngineDownload> _networks;
};
