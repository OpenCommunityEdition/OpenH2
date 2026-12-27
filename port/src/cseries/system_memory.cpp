/* ---------- headers */

#include "cseries/cseries_system_memory.h"

#include <SDL3/SDL_stdinc.h>

/* ---------- public code */

void *system_malloc(unsigned int size)
{
	/* VirtualAlloc returns zeroed, whole pages. Keep these allocations
	   independent of the fixed physical memory map. */
	if (!size || size > UINT_MAX - k_physical_memory_page_mask)
		return NULL;
	size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	void *pointer = SDL_aligned_alloc(k_physical_memory_page_size, size);
	return pointer ? SDL_memset(pointer, 0, size) : NULL;
}

void system_free(void *pointer)
{
	SDL_aligned_free(pointer);
}
