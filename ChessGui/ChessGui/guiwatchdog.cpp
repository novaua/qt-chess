#include "stdafx.h"
#include "guiwatchdog.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <windows.h>
#include <dbghelp.h>

#pragma comment(lib, "dbghelp.lib")

GuiWatchdog::GuiWatchdog(std::chrono::milliseconds limit)
	: _limitMs(limit.count())
	, _guiThreadId(GetCurrentThreadId())
	, _lastBeat(nowMs())
{
	QObject::connect(&_heartbeat, &QTimer::timeout, &_heartbeat, [this] { beat(); });
	_heartbeat.start(int(std::max<qint64>(_limitMs / 10, 1)));
	_watcher = std::thread([this] { watch(); });
}

GuiWatchdog::~GuiWatchdog()
{
	{
		std::lock_guard lock(_mutex);
		_stop = true;
	}
	_wake.notify_all();
	_watcher.join();
}

qint64 GuiWatchdog::nowMs()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void GuiWatchdog::beat()
{
	const qint64 now = nowMs();
	const qint64 gap = now - _lastBeat.exchange(now);
	if (gap >= _limitMs)
		qInfo().noquote() << QStringLiteral("[Watchdog] the GUI thread answers again after %1 ms").arg(gap);
}

void GuiWatchdog::watch()
{
	qint64 stalledBeat = -1; // the last beat before the stall being told
	qint64 nextAt = _limitMs;
	std::unique_lock lock(_mutex);
	while (!_wake.wait_for(lock, std::chrono::milliseconds(std::max<qint64>(_limitMs / 10, 1)), [this] { return _stop; })) {
		const qint64 last = _lastBeat;
		if (last != stalledBeat) {
			stalledBeat = last;
			nextAt = _limitMs;
		}
		const qint64 stalled = nowMs() - last;
		if (stalled < nextAt)
			continue;
		nextAt = stalled * 2;
		// Before the thread is touched: should looking at it go wrong, the log has this much.
		qInfo().noquote() << QStringLiteral("[Watchdog] the GUI thread hasn't answered for %1 ms; its stack:").arg(stalled);
		for (const QString& frame : guiStack())
			qInfo().noquote() << QStringLiteral("[Watchdog]   ") + frame;
	}
}

QStringList GuiWatchdog::guiStack() const
{
	const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, _guiThreadId);
	if (!thread)
		return { QStringLiteral("(can't open the thread: error %1)").arg(GetLastError()) };

	// While it is suspended: no allocation, no log, nothing that takes a lock it may hold.
	constexpr int MaxFrames = 64;
	quint64 addresses[MaxFrames];
	int count = 0;
	CONTEXT context = {};
	context.ContextFlags = CONTEXT_FULL;
	if (SuspendThread(thread) != DWORD(-1)) {
		if (GetThreadContext(thread, &context)) {
			while (count < MaxFrames && context.Rip) {
				addresses[count++] = context.Rip;
				DWORD64 base = 0;
				if (const auto function = RtlLookupFunctionEntry(context.Rip, &base, nullptr)) {
					void* handlerData = nullptr;
					DWORD64 frame = 0;
					RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handlerData, &frame, nullptr);
				} else if (count == 1) { // a leaf function: only its return address is on the stack
					context.Rip = *reinterpret_cast<const DWORD64*>(context.Rsp);
					context.Rsp += 8;
				} else {
					break; // code without unwind data (QML's JIT): the frames above it can't be found
				}
			}
		}
		ResumeThread(thread);
	}
	CloseHandle(thread);

	// The names: from a .pdb where one is found, else the DLL's exports (Qt's DLLs, Windows'). Its own search
	// path: never a symbol server from the environment.
	const HANDLE process = GetCurrentProcess();
	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
	const QString exeDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
	const bool symbols = SymInitializeW(process, reinterpret_cast<const wchar_t*>(exeDir.utf16()), TRUE);
	QStringList frames;
	for (int i = 0; i < count; ++i)
		frames.append(frameName(process, addresses[i]));
	if (symbols)
		SymCleanup(process);
	return frames.isEmpty() ? QStringList{ QStringLiteral("(no stack)") } : frames;
}

// "Qt6Core.dll!QSaveFile::commit+0x5e", or "ChessGui.exe+0x1a2b3" without a name.
QString GuiWatchdog::frameName(void* process, quint64 address)
{
	HMODULE module = nullptr;
	wchar_t path[MAX_PATH] = {};
	if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<const wchar_t*>(address), &module))
		GetModuleFileNameW(module, path, MAX_PATH);
	if (!module)
		return QStringLiteral("0x%1").arg(address, 0, 16);
	const QString name = QFileInfo(QString::fromWCharArray(path)).fileName();

	constexpr ULONG MaxName = 512;
	alignas(SYMBOL_INFOW) char buffer[sizeof(SYMBOL_INFOW) + MaxName * sizeof(wchar_t)] = {};
	auto* symbol = reinterpret_cast<SYMBOL_INFOW*>(buffer);
	symbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
	symbol->MaxNameLen = MaxName;
	DWORD64 offset = 0;
	if (SymFromAddrW(process, address, &offset, symbol))
		return QStringLiteral("%1!%2+0x%3").arg(name, QString::fromWCharArray(symbol->Name)).arg(offset, 0, 16);
	return QStringLiteral("%1+0x%2").arg(name).arg(address - reinterpret_cast<quint64>(module), 0, 16);
}
