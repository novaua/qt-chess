#include "crashdump.h"

#include <windows.h>
#include <dbghelp.h>

#pragma comment(lib, "dbghelp.lib")

namespace {

std::wstring dumpPath; // set once, before a crash: the filter allocates nothing
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;

LONG WINAPI writeDump(EXCEPTION_POINTERS* exception)
{
	const HANDLE file = CreateFileW(dumpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file != INVALID_HANDLE_VALUE) {
		MINIDUMP_EXCEPTION_INFORMATION info = { GetCurrentThreadId(), exception, FALSE };
		// With the memory the stacks point to: the objects a frame works on.
		MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
			MINIDUMP_TYPE(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo), &info, nullptr, nullptr);
		CloseHandle(file);
	}
	return previousFilter ? previousFilter(exception) : EXCEPTION_CONTINUE_SEARCH;
}

}

void CrashDump::install(const std::wstring& path)
{
	if (!dumpPath.empty() || path.empty())
		return;
	dumpPath = path;
	previousFilter = SetUnhandledExceptionFilter(writeDump);
}
