/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_pages.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ---------- public code */

void *physical_pages_allocate(void *base, unsigned long size, bool writable)
{
	SYSTEM_INFO system;
	GetSystemInfo(&system);
	if (system.dwPageSize != k_physical_memory_page_size)
		return NULL;

	/* Windows rounds the reservation down to allocation granularity.
	   Commit only the requested pages. Keep the prefix inaccessible. */
	void *block = VirtualAlloc(base, size, MEM_RESERVE, PAGE_NOACCESS);
	if (!block)
		return NULL;
	if (!base)
		base = block;
	if (VirtualAlloc(base, size, MEM_COMMIT, writable ? PAGE_READWRITE : PAGE_READONLY) != base)
	{
		VirtualFree(block, 0, MEM_RELEASE);
		return NULL;
	}
	return base;
}

bool physical_pages_free(void *base, unsigned long)
{
	MEMORY_BASIC_INFORMATION info;
	return VirtualQuery(base, &info, sizeof(info)) == sizeof(info) &&
		VirtualFree(info.AllocationBase, 0, MEM_RELEASE) != 0;
}

bool physical_pages_protect(void *base, unsigned long size, bool writable)
{
	DWORD previous;
	return VirtualProtect(base, size, writable ? PAGE_READWRITE : PAGE_READONLY, &previous) != 0;
}
