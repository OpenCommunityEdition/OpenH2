/* ---------- headers */

#ifdef OPENH2_NATIVE
/* port: the runtime state owns a separate mapping of writable pages. */
#include "xbox/system_pages.h"
#include <new>
#else
#include <xtl.h>
#endif

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"

/* ---------- public code */

void *runtime_state_allocate_buffer(long size)
{
#ifdef OPENH2_NATIVE
	/* port: stop at the shell fault boundary if the required buffer is unavailable. */
	void *buffer = size > 0 ? system_pages_allocate(size) : NULL;
	if (!buffer)
		throw std::bad_alloc();
	return buffer;
#else
	return VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE);
#endif
}

void runtime_state_free_buffer(void *buffer)
{
#ifdef OPENH2_NATIVE
	/* port: release the original host mapping. */
	system_pages_free(buffer);
#else
	VirtualFree(buffer, 0, MEM_RELEASE);
#endif
}
