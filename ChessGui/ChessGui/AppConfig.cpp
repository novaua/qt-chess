#include "stdafx.h"
#include "AppConfig.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QString>

static QString g_appDataDir;
static QString g_failWritesForTest; // failWritesForTest()
static constexpr qint64 SlowWriteMs = 100; // writeFileAtomically: logged from here on

QString AppConfig::appDataDir()
{
	QString dir = g_appDataDir.isEmpty()
		? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
		: g_appDataDir;
	QDir().mkpath(dir);
	return dir;
}

void AppConfig::setAppDataDir(const QString& dir)
{
	g_appDataDir = dir;
}

QString AppConfig::useOwnQmlCache()
{
	if (qEnvironmentVariableIsSet("QML_DISK_CACHE_PATH"))
		return qEnvironmentVariable("QML_DISK_CACHE_PATH");
	const QString exe = QDir::cleanPath(QCoreApplication::applicationFilePath());
	// Windows paths don't tell case apart: one folder for one executable, however it was started.
	const QByteArray hash = QCryptographicHash::hash(exe.toLower().toUtf8(), QCryptographicHash::Sha1).toHex().left(12);
	const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/qml/"
	                  + QFileInfo(exe).completeBaseName() + "-" + QString::fromLatin1(hash);
	QDir().mkpath(dir);
	qputenv("QML_DISK_CACHE_PATH", QDir::toNativeSeparators(dir).toUtf8());
	return dir;
}

QString AppConfig::configFilePath()
{
	return appDataDir() + "/config.json";
}

QString AppConfig::autoSaveFilePath(const QString& userId)
{
	if (userId.isEmpty()) return appDataDir() + "/chess.autosave";
	QString dir = appDataDir() + "/users/" + userId;
	QDir().mkpath(dir);
	return dir + "/chess.autosave";
}

QString AppConfig::savedGameFilePath(const QString& userId)
{
	if (userId.isEmpty()) return appDataDir() + "/chess.save";
	QString dir = appDataDir() + "/users/" + userId;
	QDir().mkpath(dir);
	return dir + "/chess.save";
}

QString AppConfig::gamesFilePath(const QString& userId)
{
	QString dir = appDataDir() + "/users/" + userId;
	QDir().mkpath(dir);
	return dir + "/games.json";
}

QString AppConfig::gamesDirPath(const QString& userId)
{
	return appDataDir() + "/users/" + userId + "/games";
}

QString AppConfig::ratingFilePath(const QString& userId)
{
	return appDataDir() + "/users/" + userId + "/rating.json";
}

AppConfig AppConfig::load()
{
	AppConfig cfg;
	QFile file(configFilePath());
	if (!file.open(QIODevice::ReadOnly))
		return cfg;

	QJsonParseError err;
	QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
	if (err.error != QJsonParseError::NoError || !doc.isObject())
		return cfg;

	QJsonObject root = doc.object();

	if (root.contains("settings") && root["settings"].isObject()) {
		QJsonObject s = root["settings"].toObject();
		cfg.lastLevel        = s.value("lastLevel").toInt(cfg.lastLevel);
		cfg.useFen           = s.value("useFen").toBool(true);
		cfg.playerPlaysWhite = s.value("playerPlaysWhite").toBool(true);
	}

	return cfg;
}

void AppConfig::save() const
{
	QJsonObject settings;
	settings["lastLevel"]        = lastLevel;
	settings["useFen"]           = useFen;
	settings["playerPlaysWhite"] = playerPlaysWhite;

	QJsonObject root;
	root["version"]  = 1;
	root["settings"] = settings;

	writeFileAtomically(configFilePath(), QJsonDocument(root).toJson());
}

void AppConfig::failWritesForTest(const QString& pathPart)
{
	g_failWritesForTest = pathPart;
}

bool AppConfig::writeFileUnflushed(const QString& path, const QByteArray& data, QString* error)
{
	if (!g_failWritesForTest.isEmpty() && path.contains(g_failWritesForTest)) {
		if (error)
			*error = QStringLiteral("test: write refused");
		return false;
	}
	QDir().mkpath(QFileInfo(path).absolutePath());
	QFile file(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size()) {
		file.close();
		if (file.error() == QFileDevice::NoError)
			return true;
	}
	qWarning() << "can't write" << path << file.errorString();
	if (error)
		*error = file.errorString();
	return false;
}

bool AppConfig::writeFileAtomically(const QString& path, const QByteArray& data, QString* error)
{
	if (!g_failWritesForTest.isEmpty() && path.contains(g_failWritesForTest)) {
		if (error)
			*error = QStringLiteral("test: write refused");
		return false;
	}
	QElapsedTimer timer;
	timer.start();
	QDir().mkpath(QFileInfo(path).absolutePath());
	QSaveFile file(path);
	const bool written = file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
	const qint64 writtenMs = timer.elapsed();
	const bool saved = written && file.commit(); // flushed to the disk, renamed
	// Most callers are on the GUI thread, which waits for the disk (BL-28, BL-30).
	if (timer.elapsed() >= SlowWriteMs)
		qInfo().noquote() << QStringLiteral("[Timing] slow write of %1: %2 ms (written %3, flushed and renamed %4)")
			.arg(QFileInfo(path).fileName()).arg(timer.elapsed()).arg(writtenMs).arg(timer.elapsed() - writtenMs);
	if (saved)
		return true;
	qWarning() << "can't write" << path << file.errorString();
	if (error)
		*error = file.errorString();
	return false;
}
