/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/system_pages.h"

#include <sys/mman.h>
#include <unistd.h>

/* ---------- globals */

/* Adjacent anonymous mappings may coalesce. Remember each original extent
   by its first x86 page so independent allocations never share a length. */
static_assert(sizeof(void *) == 4);
static unsigned int system_page_sizes[UINT_MAX / k_physical_memory_page_size + 1];

/* ---------- public code */

void *system_pages_allocate(unsigned int size)
{
	if (sysconf(_SC_PAGESIZE) != k_physical_memory_page_size)
		return NULL;

	size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	void *base = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base == MAP_FAILED)
		return NULL;
	if (!base)
	{
		munmap(base, size);
		return NULL;
	}
	system_page_sizes[(unsigned int)base / k_physical_memory_page_size] = size;
	return base;
}

unsigned int system_pages_size(void *base, bool guarded)
{
	unsigned int size = system_page_sizes[(unsigned int)base / k_physical_memory_page_size];
	unsigned int guards = guarded ? 2 * k_physical_memory_page_size : 0;
	return size > guards ? size - guards : 0;
}

void system_pages_free(void *base)
{
	unsigned int index = (unsigned int)base / k_physical_memory_page_size;
	unsigned int size = system_page_sizes[index];
	system_page_sizes[index] = 0;
	if (!size || munmap(base, size))
		abort();
}
