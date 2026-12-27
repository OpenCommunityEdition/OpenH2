/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "cseries/cseries.h"
#include "cseries/runtime_state.h"

/* ---------- public code */

void *runtime_state_allocate_buffer(long size)
{
	return VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE);
}

void runtime_state_free_buffer(void *buffer)
{
	VirtualFree(buffer, 0, MEM_RELEASE);
}
