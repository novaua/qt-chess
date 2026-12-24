#pragma once
#include <string>

// A crash of the tests leaves a minidump with every thread's stack (BL-60): Qt Test's own crash handler prints
// the crashed thread's to stderr and ends the process, so Windows makes neither a dump nor an event.
class CrashDump
{
public:
	// Dumps go to `path` (its folder is there). After Qt Test's handler is set, which still runs, after the dump.
	static void install(const std::wstring& path);

	CrashDump() = delete;
};
