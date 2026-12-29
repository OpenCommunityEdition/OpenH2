/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_pages.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ---------- public code */

void *system_mapping_allocate(unsigned int size)
{
	SYSTEM_INFO system;
	GetSystemInfo(&system);
	if (system.dwPageSize != k_physical_memory_page_size)
		return NULL;

	return VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE);
}
