#include "stdafx.h"
#include "AppInfo.h"
#include "AppConfig.h"
#include "enginelist.h"

#include <QDate>
#include <QDebug>
#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QLocale>
#include <QProcess>
#include <QTimer>

#include <windows.h>

// Set by Directory.Build.props (the release workflow stamps the git tag); a Qt Creator build has none.
#ifndef APP_VERSION_MAJOR
#define APP_VERSION_MAJOR 0
#define APP_VERSION_MINOR 0
#define APP_VERSION_PATCH 0
#endif

AppInfo::AppInfo(QObject* parent)
    : QObject(parent)
{
}

QString AppInfo::version()
{
    return QStringLiteral("%1.%2.%3").arg(APP_VERSION_MAJOR).arg(APP_VERSION_MINOR).arg(APP_VERSION_PATCH);
}

QString AppInfo::buildInfo()
{
    // __DATE__ is "Oct  9 2026" (the day this file was compiled).
    const QDate built = QLocale::c().toDate(QString::fromLatin1(__DATE__).simplified(), QStringLiteral("MMM d yyyy"));
    QString info = QStringLiteral("Built %1 · Qt %2")
        .arg(QLocale::c().toString(built, QStringLiteral("MMM d, yyyy")), qtVersion());
#ifdef _DEBUG
    info += QStringLiteral(" · Debug");
#endif
    return info;
}

QString AppInfo::qtVersion()
{
    return QString::fromLatin1(qVersion());
}

QUrl AppInfo::dataFolder()
{
    return QUrl::fromLocalFile(AppConfig::appDataDir());
}

QString AppInfo::logFolderPath()
{
    return AppConfig::appDataDir() + QStringLiteral("/logs");
}

bool AppInfo::windowsAnimationsOff()
{
    static const bool off = [] {
        BOOL animations = TRUE;
        return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations;
    }();
    return off;
}

QUrl AppInfo::logFolder()
{
    QDir().mkpath(logFolderPath());
    return QUrl::fromLocalFile(logFolderPath());
}

void AppInfo::setEngines(EngineList* engines)
{
    if (_engines)
        disconnect(_engines, nullptr, this, nullptr);
    _engines = engines;
    if (_engines)
        connect(_engines, &EngineList::engineChanged, this, &AppInfo::engineChanged);
    emit engineChanged();
}

QString AppInfo::engineState() const
{
    return _engines ? _engines->state() : QStringLiteral("missing");
}

QString AppInfo::engineName() const
{
    return _engines && _engines->found() ? _engines->name() : QString();
}

QString AppInfo::enginePath() const
{
    return _engines ? _engines->path() : QString();
}

void AppInfo::probeEngine()
{
    if (_engines)
        _engines->probe();
}

void AppInfo::copyToClipboard(const QString& text, const QString& message)
{
    QClipboard* clipboard = QGuiApplication::clipboard();
    clipboard->setText(text);
    emit copied(message, clipboard->text() == text);
}
