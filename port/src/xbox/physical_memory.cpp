/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_memory.h"
#include "xbox/system_pages.h"
#include "physical_pages.h"

/* ---------- constants */

enum
{
	k_physical_memory_cached_address_bit = 0x80000000UL
};

static_assert(sizeof(void *) == 4 && sizeof(long) == 4);

/* ---------- globals */

static byte *physical_memory_base;
static unsigned long physical_memory_size;
static word *physical_memory_protection;

/* ---------- public code */

void *__stdcall XPhysicalAlloc(unsigned long size, unsigned long physical_address, unsigned long alignment, unsigned long protection)
{
	/* TU Debug reserves read-only pages. September verification starts writable. */
	if (physical_memory_base || !size || alignment ||
		(protection != PAGE_READONLY && protection != PAGE_READWRITE) ||
		((size | physical_address) & k_physical_memory_page_mask) ||
		physical_address >= k_physical_memory_cached_address_bit ||
		size > k_physical_memory_cached_address_bit - physical_address)
		return NULL;

	unsigned long page_count = size / k_physical_memory_page_size;
	word *pages = (word *)malloc(page_count * sizeof(word));
	if (!pages)
		return NULL;

	byte *base = (byte *)(physical_address | k_physical_memory_cached_address_bit);
	if (!physical_pages_allocate(base, size, protection == PAGE_READWRITE))
	{
		free(pages);
		return NULL;
	}

	for (unsigned long page = 0; page < page_count; page++)
		pages[page] = (word)protection;

	physical_memory_base = base;
	physical_memory_size = size;
	physical_memory_protection = pages;
	return base;
}

bool __stdcall XPhysicalFree(void *address)
{
	if (!physical_memory_base || address != physical_memory_base ||
		!physical_pages_free(physical_memory_base, physical_memory_size))
		return false;

	free(physical_memory_protection);
	physical_memory_protection = NULL;
	physical_memory_base = NULL;
	physical_memory_size = 0;
	return true;
}

bool __stdcall XPhysicalProtect(void *address, unsigned long size, unsigned long protection)
{
	unsigned long offset = (unsigned long)address - (unsigned long)physical_memory_base;
	if (offset >= physical_memory_size || !size || size > physical_memory_size - offset ||
		(protection != PAGE_READONLY && protection != PAGE_READWRITE &&
		 protection != (PAGE_READWRITE | PAGE_WRITECOMBINE)))
		return false;

	/* A journal entry records the original byte count, including partial pages.
	   Keep the Xbox write-combine flag for queries on ordinary host RAM. */
	unsigned long first = offset & ~k_physical_memory_page_mask;
	unsigned long end = (offset + size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	if (!physical_pages_protect(physical_memory_base + first, end - first, protection != PAGE_READONLY))
		return false;

	for (unsigned long page = first / k_physical_memory_page_size; page < end / k_physical_memory_page_size; page++)
		physical_memory_protection[page] = (word)protection;
	return true;
}

unsigned long __stdcall XQueryMemoryProtect(void const *address)
{
	unsigned long offset = (unsigned long)address - (unsigned long)physical_memory_base;
	if (offset >= physical_memory_size)
		return 0;
	return physical_memory_protection[offset / k_physical_memory_page_size];
}

bool system_pages_guard(void *base, unsigned int size)
{
	unsigned int page = k_physical_memory_page_size;
	return physical_pages_protect(base, page, false) &&
		physical_pages_protect((byte *)base + size - page, page, false);
}
