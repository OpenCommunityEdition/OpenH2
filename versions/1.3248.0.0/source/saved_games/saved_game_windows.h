#pragma once

#include <windows.h>

#define CREATE_NEW 1

struct WIN32_FIND_DATAW
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime;
	FILETIME ftLastAccessTime;
	FILETIME ftLastWriteTime;
	DWORD nFileSizeHigh;
	DWORD nFileSizeLow;
	DWORD dwReserved0;
	DWORD dwReserved1;
	wchar_t cFileName[MAX_PATH];
	wchar_t cAlternateFileName[14];
};

union ULARGE_INTEGER
{
	struct
	{
		DWORD LowPart;
		DWORD HighPart;
	};
	unsigned __int64 QuadPart;
};

extern "C" __declspec(dllimport) DWORD WINAPI GetCurrentThreadId(void);
extern "C" __declspec(dllimport) BOOL WINAPI GetDiskFreeSpaceExA(char const *path, ULARGE_INTEGER *available_bytes, ULARGE_INTEGER *total_bytes, ULARGE_INTEGER *free_bytes);
