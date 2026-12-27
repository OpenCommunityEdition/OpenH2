/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_pages.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ---------- globals */

static void *reservation;

/* ---------- public code */

bool physical_pages_allocate(void *base, unsigned long size, bool writable)
{
	SYSTEM_INFO system;
	GetSystemInfo(&system);
	if (system.dwPageSize != k_physical_memory_page_size)
		return false;

	/* Windows rounds the reservation down to allocation granularity.
	   Commit only the requested pages. Keep the prefix inaccessible. */
	void *block = VirtualAlloc(base, size, MEM_RESERVE, PAGE_NOACCESS);
	if (!block)
		return false;
	if (VirtualAlloc(base, size, MEM_COMMIT, writable ? PAGE_READWRITE : PAGE_READONLY) != base)
	{
		VirtualFree(block, 0, MEM_RELEASE);
		return false;
	}
	reservation = block;
	return true;
}

bool physical_pages_free(void *, unsigned long)
{
	if (!VirtualFree(reservation, 0, MEM_RELEASE))
		return false;
	reservation = NULL;
	return true;
}

bool physical_pages_protect(void *base, unsigned long size, bool writable)
{
	DWORD previous;
	return VirtualProtect(base, size, writable ? PAGE_READWRITE : PAGE_READONLY, &previous) != 0;
}
