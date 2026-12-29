/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/physical_memory.h"
#include "xbox/system_pages.h"
#include "physical_pages.h"

/* ---------- types */

struct s_system_allocation
{
	byte *base;
	unsigned int size;
	bool guarded;
};

/* ---------- globals */

/* A change of access can split one mapping or join adjacent regions.
   Keep the original owner for each of the 32-bit guest pages. */
static_assert(sizeof(void *) == 4);
static s_system_allocation *system_pages[UINT_MAX / k_physical_memory_page_size + 1];

/* ---------- private code */

static s_system_allocation *system_allocation_for_page(void const *address)
{
	return system_pages[(unsigned int)address / k_physical_memory_page_size];
}

/* ---------- public code */

void *system_pages_allocate(unsigned int size)
{
	if (!size || size > UINT_MAX - k_physical_memory_page_mask)
		return NULL;
	size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	s_system_allocation *block = (s_system_allocation *)malloc(sizeof(s_system_allocation));
	if (!block)
		return NULL;
	byte *base = (byte *)system_mapping_allocate(size);
	if (!base)
	{
		free(block);
		return NULL;
	}

	*block = { base, size, false };
	unsigned int first = (unsigned int)base / k_physical_memory_page_size;
	for (unsigned int i = 0; i < size / k_physical_memory_page_size; i++)
		system_pages[first + i] = block;
	return base;
}

bool system_pages_guard(void *base, unsigned int size)
{
	s_system_allocation *block = system_allocation_for_page(base);
	unsigned int page = k_physical_memory_page_size;
	if (!block || block->base != base || block->size != size || size < 3 * page ||
		!physical_pages_protect(base, page, false) ||
		!physical_pages_protect(block->base + size - page, page, false))
		return false;
	block->guarded = true;
	return true;
}

bool system_pages_protect(void *address, long size, bool writable)
{
	if (!address || size <= 0 || (((unsigned int)address | size) & k_physical_memory_page_mask))
		return false;

	s_system_allocation *block = system_allocation_for_page(address);
	if (!block)
		return XPhysicalProtect(address, size, writable ? PAGE_READWRITE : PAGE_READONLY);

	unsigned int offset = (unsigned int)address - (unsigned int)block->base;
	unsigned int guard = block->guarded ? k_physical_memory_page_size : 0;
	unsigned int end = block->size - guard;
	if (offset < guard || offset >= end || (unsigned int)size > end - offset)
		return false;
	return physical_pages_protect(address, size, writable);
}

unsigned int system_pages_size(void *base, bool guarded)
{
	s_system_allocation *block = system_allocation_for_page(base);
	if (!block || guarded != block->guarded ||
		((unsigned int)base & ~k_physical_memory_page_mask) != (unsigned int)block->base)
		return 0;
	return block->size - (guarded ? 2 * k_physical_memory_page_size : 0);
}

void system_pages_free(void *base)
{
	s_system_allocation *block = system_allocation_for_page(base);
	if (!block || block->base != base)
		abort();

	unsigned int first = (unsigned int)base / k_physical_memory_page_size;
	for (unsigned int i = 0; i < block->size / k_physical_memory_page_size; i++)
		system_pages[first + i] = NULL;
	if (!physical_pages_free(base, block->size))
		abort();
	free(block);
}
