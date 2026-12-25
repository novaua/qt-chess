#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QString>

#include "engineinstaller.h"

class EngineList;

// The engines that the player can download (BL-53, docs/BL-53-DownloadEnginesPlan.md): QML singleton
// `EngineDownloads`, a row per engine (step 2: Stockfish), whose `state` says what there is to show. It joins the
// EngineCatalog (what is out), the EngineInstaller (the download) and the EngineList (what is here, and where a
// finished one goes: Stockfish becomes the app's own engine).
//
// GitHub is asked only by refresh() (the Engines dialog opened), a download starts only by download() (the player's
// click). It goes on when the dialog is closed, and is cancelled when the app quits.
class EngineDownloads : public QAbstractListModel
{
	Q_OBJECT
	Q_PROPERTY(bool running READ running NOTIFY runningChanged)
	Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)          // of the file, 0-1
	Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged) // "Downloading: 34 of 81 MB", "Unpacking…"

public:
	enum Roles {
		IdRole = Qt::UserRole + 1, // "stockfish"
		NameRole,      // "Stockfish"
		AboutRole,
		// "" nothing to offer (the newest is here, or it isn't known what is), "asking" GitHub, "unreachable" (`error`),
		// "none" (the newest release has no file for this app), "offer", "running", "failed" (`error`)
		StateRole,
		ErrorRole,
		UpdateRole,    // an older one is here
		VersionRole,   // "19", once known
		SizeRole,      // "81 MB", once known
		SourceRole,    // "github.com/official-stockfish/Stockfish"
		PageRole,      // the engine's own download page
		LicenceRole,   // "GNU GPL 3"
		LicenceUrlRole,
	};

	explicit EngineDownloads(EngineList* engines, QObject* parent = nullptr);

	void start();                // once the event loop runs: deletes what a crash left (EngineInstaller::cleanUp)
	void setOffline(bool offline) { _offline = offline; } // screenshot scenes: nothing is asked

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	bool running() const { return _installer->running(); }
	qreal progress() const;
	QString progressText() const;

	Q_INVOKABLE void refresh();                  // the newest versions, where they aren't known yet
	Q_INVOKABLE bool download(const QString& id); // also Try again; false: one is running, or its file isn't known
	Q_INVOKABLE void cancel();

	// The version in an engine's `id name`: "Stockfish 17.1" → "17.1"; "" for another engine or a dev build.
	static QString versionOf(const QString& idName, const QString& engineName);

signals:
	void runningChanged();
	void progressChanged();
	void finished(bool ok, const QString& message); // not for a cancelled one

private:
	void rowsChanged();
	QString state(const EngineDownload& d) const;
	QString installedVersion(const EngineDownload& d) const;
	bool isMissing(const EngineDownload& d) const;
	bool isOlder(const EngineDownload& d) const; // the one here than the newest
	void onInstalled(const EngineDownload& d, const QString& path, const EngineCheckResult& check);
	static QString megabytes(qint64 bytes);

	EngineList* _engines;
	EngineCatalog* _catalog;
	EngineInstaller* _installer;
	QStringList _ids{ QStringLiteral("stockfish") };
	QHash<QString, QString> _errors; // the last download's, by id
	QString _message;                // what a finished one came to
	QString _progressShown;
	bool _offline = false;
};
