/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_pages.h"

#include <sys/mman.h>
#include <unistd.h>

/* ---------- public code */

bool physical_pages_allocate(void *base, unsigned long size, bool writable)
{
	if (sysconf(_SC_PAGESIZE) != k_physical_memory_page_size)
		return false;

	/* A hint can be declined. Never replace an existing mapping. */
	int protection = writable ? PROT_READ | PROT_WRITE : PROT_READ;
	void *block = mmap(base, size, protection, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (block == base)
		return true;
	if (block != MAP_FAILED)
		munmap(block, size);
	return false;
}

bool physical_pages_free(void *base, unsigned long size)
{
	return munmap(base, size) == 0;
}

bool physical_pages_protect(void *base, unsigned long size, bool writable)
{
	return mprotect(base, size, writable ? PROT_READ | PROT_WRITE : PROT_READ) == 0;
}
