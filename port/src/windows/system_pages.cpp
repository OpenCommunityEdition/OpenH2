/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/system_pages.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ---------- public code */

void *system_pages_allocate(unsigned int size)
{
	SYSTEM_INFO system;
	GetSystemInfo(&system);
	if (system.dwPageSize != k_physical_memory_page_size)
		return NULL;

	return VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE);
}

unsigned int system_pages_size(void *base, bool guarded)
{
	MEMORY_BASIC_INFORMATION info;
	void *pointer = guarded ? (byte *)base + k_physical_memory_page_size : base;
	if (VirtualQuery(pointer, &info, sizeof(info)) != sizeof(info) ||
		info.State != MEM_COMMIT || info.Protect != PAGE_READWRITE)
		return 0;
	return info.RegionSize;
}

void system_pages_free(void *base)
{
	if (!VirtualFree(base, 0, MEM_RELEASE))
		abort();
}
