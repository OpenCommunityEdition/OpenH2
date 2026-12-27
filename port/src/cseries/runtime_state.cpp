/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"

#include <SDL3/SDL_stdinc.h>
#include <new>

/* ---------- public code */

void *runtime_state_allocate_buffer(long size)
{
	/* Match the zeroed pages returned by VirtualAlloc. The shell has no
	   failure return here, so stop startup at its native fault boundary. */
	void *buffer = SDL_aligned_alloc(k_physical_memory_page_size, size);
	if (!buffer)
		throw std::bad_alloc();
	return SDL_memset(buffer, 0, size);
}

void runtime_state_free_buffer(void *buffer)
{
	SDL_aligned_free(buffer);
}
