#pragma once
#include <QString>
#include <QStringList>
#include <QTimer>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

// Tells where the GUI thread hangs (BL-28): made on it, a thread of its own watches a heartbeat timer there.
// A beat overdue by the limit is logged at once, with the GUI thread's stack; again each time the stall has
// doubled, and once more when it is over. Info lines, not warnings: a scene that gets over it still passes
// installer\Test-Installer.ps1. Only screenshot mode runs it (main.cpp): it suspends the thread it looks at.
class GuiWatchdog
{
public:
	explicit GuiWatchdog(std::chrono::milliseconds limit);
	~GuiWatchdog();

	GuiWatchdog(const GuiWatchdog&) = delete;
	GuiWatchdog& operator=(const GuiWatchdog&) = delete;

private:
	static qint64 nowMs();
	void beat();
	void watch();
	QStringList guiStack() const;
	static QString frameName(void* process, quint64 address);

	const qint64 _limitMs;
	const unsigned long _guiThreadId;
	std::atomic<qint64> _lastBeat;
	QTimer _heartbeat;
	std::mutex _mutex;
	std::condition_variable _wake;
	bool _stop = false;
	std::thread _watcher;
};
