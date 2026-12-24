#pragma once
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <string>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// FakeUci.exe (built next to this test DLL) copied into a folder of its own, as an engine the user added
// (BL-06): its modes are set through the environment (FAKEUCI_*, see FakeUci/main.cpp), its log
// (FAKEUCI_LOG: its working folder, then every line it was sent) is read back. What it set in the
// environment is taken away again when it goes. The engine process starts after the settings, so a
// test sets them first.
class FakeUciRun
{
	QTemporaryDir _dir{ DirTemplate() };
	QString _exe;
	QString _log;
	QStringList _set;

	static QString TestDllFolder()
	{
		HMODULE module = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCWSTR>(&FakeUciRun::TestDllFolder), &module);
		wchar_t path[MAX_PATH] = {};
		GetModuleFileNameW(module, path, MAX_PATH);
		return QFileInfo(QString::fromWCharArray(path)).absolutePath();
	}

public:
	FakeUciRun()
	{
		_exe = _dir.filePath(QStringLiteral("FakeUci.exe")); // never renamed: Windows Defender distrusts that
		QFile::copy(QDir(TestDllFolder()).filePath(QStringLiteral("FakeUci.exe")), _exe);
		_log = _dir.filePath(QStringLiteral("fakeuci.log"));
		Set("FAKEUCI_LOG", QDir::toNativeSeparators(_log));
		SetForThisCopy("FAKEUCI_LOG", QDir::toNativeSeparators(_log)); // its own log, beside other copies
	}
	~FakeUciRun()
	{
		for (const QString& name : _set)
			qunsetenv(name.toUtf8().constData());
	}
	FakeUciRun(const FakeUciRun&) = delete;
	FakeUciRun& operator=(const FakeUciRun&) = delete;

	// FakeUci.exe as built, beside the test DLL: a test that lays out a folder of engines copies it.
	// Folders for its copies are made beside the test DLL, not in %TEMP%: Windows Defender takes a copy started
	// there for a trojan. For a QTemporaryDir.
	static QString DirTemplate()
	{
		const QString base = TestDllFolder() + QStringLiteral("/test-data");
		QDir().mkpath(base);
		return base + QStringLiteral("/engine-XXXXXX");
	}
	static QString Source() { return QDir(TestDllFolder()).filePath(QStringLiteral("FakeUci.exe")); }

	bool IsReady() const { return _dir.isValid() && QFileInfo::exists(_exe); }
	std::string Exe() const { return QDir::toNativeSeparators(_exe).toStdString(); }
	QString FolderName() const { return QFileInfo(_dir.path()).fileName(); }

	void Set(const char* name, const QString& value)
	{
		qputenv(name, value.toUtf8());
		_set.append(QString::fromUtf8(name));
	}
	// A mode of this copy alone, over the environment (fakeuci.env beside it, BL-06): another engine beside it.
	void SetForThisCopy(const char* name, const QString& value)
	{
		QFile file(_dir.filePath(QStringLiteral("fakeuci.env")));
		if (file.open(QIODevice::Append | QIODevice::Text))
			file.write(QByteArray(name) + '=' + value.toUtf8() + '\n');
	}
	QString Folder() const { return _dir.path(); }
	// A network file for it (BL-54, FAKEUCI_NETWORKS=1), in its folder; one that begins with "broken" fails.
	std::string WriteNetwork(const QString& name, const QByteArray& content = "a network") const
	{
		const QString path = _dir.filePath(name);
		QFile file(path);
		if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
			file.write(content);
		return QDir::toNativeSeparators(path).toStdString();
	}

	// The app's engine (CHESS_ENGINE_PATH), for what makes its own UciConnector (ChessEnginePlayer).
	void UseAsTheEngine() { Set("CHESS_ENGINE_PATH", QString::fromStdString(Exe())); }

	// What it was sent so far (each run appends), and its working folder first.
	std::string Log() const
	{
		QFile file(_log);
		return file.open(QIODevice::ReadOnly | QIODevice::Text) ? file.readAll().toStdString() : std::string(); // "\n" lines
	}
	bool Received(const std::string& line) const { return ("\n" + Log()).find("\n" + line + "\n") != std::string::npos; }
	bool ReceivedAnyStartingWith(const std::string& start) const { return ("\n" + Log()).find("\n" + start) != std::string::npos; }
};
