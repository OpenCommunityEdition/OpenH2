/* ---------- headers */

#include "xbox/tu_system.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <limits.h>

/* ---------- public code */

void system_get_local_time(s_system_local_time *time)
{
	SYSTEMTIME st;
	GetLocalTime(&st);
	*time = { st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds };
}

unsigned long system_tick_count(void)
{
	return GetTickCount();
}

void system_sleep(unsigned long milliseconds)
{
	Sleep(milliseconds);
}

unsigned long system_thread_id(void)
{
	return GetCurrentThreadId();
}

void system_memory_status(long *available, long *total)
{
	MEMORYSTATUSEX status = {};
	status.dwLength = sizeof(status);
	if (!GlobalMemoryStatusEx(&status))
		return;

	*available = status.ullAvailPhys > LONG_MAX ? LONG_MAX : (long)status.ullAvailPhys;
	*total = status.ullTotalPhys > LONG_MAX ? LONG_MAX : (long)status.ullTotalPhys;
}

bool system_debugger_present(void)
{
	return IsDebuggerPresent() != 0;
}

void system_output_debug_string(char const *string)
{
	OutputDebugStringA(string);
}
