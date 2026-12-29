/* ---------- headers */

#include <limits.h>
#include <mutex>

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

/* ---------- types */

struct s_physical_allocation
{
	s_physical_allocation *next;
	byte *mapping;
	unsigned long mapping_size;
	byte *base;
	unsigned long size;
	word *protection;
};

/* ---------- globals */

static std::mutex physical_memory_lock;
static s_physical_allocation *physical_allocations;
static s_physical_allocation *fixed_allocation;

/* ---------- private code */

static s_physical_allocation *find_allocation(void const *address)
{
	for (s_physical_allocation *block = physical_allocations; block; block = block->next)
	{
		if ((unsigned long)address - (unsigned long)block->base < block->size)
			return block;
	}
	return NULL;
}

static bool valid_protection(unsigned long protection)
{
	return protection == PAGE_READONLY || protection == PAGE_READWRITE ||
		protection == (PAGE_READWRITE | PAGE_WRITECOMBINE) || protection == (PAGE_READWRITE | PAGE_NOCACHE);
}

static byte *allocate_low_pages(unsigned long size, unsigned long maximum, bool writable)
{
	/* XMem uses the low 16 MiB. Never displace the stage map or any host reservation. */
	unsigned long offset = 0;
	while (offset + size <= maximum + 1)
	{
		byte *base = (byte *)(offset | k_physical_memory_cached_address_bit);
		s_physical_allocation *block = find_allocation(base);
		if (block)
		{
			offset = (unsigned long)block->base - k_physical_memory_cached_address_bit + block->size;
			continue;
		}
		if (physical_pages_allocate(base, size, writable))
			return base;
		offset += k_physical_memory_page_size;
	}
	return NULL;
}

static void *allocate_physical_memory(unsigned long size, unsigned long physical_address, unsigned long alignment,
	unsigned long protection, unsigned long maximum)
{
	if (!size || !valid_protection(protection))
		return NULL;

	std::lock_guard<std::mutex> lock(physical_memory_lock);
	byte *base = NULL;
	unsigned long padding = 0;
	if (physical_address == 0xffffffffUL)
	{
		/* XMem requests independent pages. Retain the original mapping for alignments over one page. */
		if ((alignment & (alignment - 1)) || size > ULONG_MAX - k_physical_memory_page_mask)
			return NULL;
		size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
		if (alignment > k_physical_memory_page_size)
			padding = alignment - k_physical_memory_page_size;
		if (size > ULONG_MAX - padding)
			return NULL;
	}
	else
	{
		/* TU Debug reserves read-only pages. September verification starts writable. */
		if (fixed_allocation || alignment || (protection != PAGE_READONLY && protection != PAGE_READWRITE) ||
			((size | physical_address) & k_physical_memory_page_mask) ||
			physical_address >= k_physical_memory_cached_address_bit ||
			size > k_physical_memory_cached_address_bit - physical_address)
			return NULL;
		base = (byte *)(physical_address | k_physical_memory_cached_address_bit);
	}

	s_physical_allocation *block = (s_physical_allocation *)malloc(sizeof(s_physical_allocation));
	if (!block)
		return NULL;
	unsigned long page_count = size / k_physical_memory_page_size;
	block->protection = (word *)malloc(page_count * sizeof(word));
	if (!block->protection)
	{
		free(block);
		return NULL;
	}
	block->mapping_size = size + padding;
	if (maximum == 0xffffffffUL)
		block->mapping = (byte *)physical_pages_allocate(base, block->mapping_size, protection != PAGE_READONLY);
	else
		block->mapping = allocate_low_pages(size, maximum, protection != PAGE_READONLY);
	if (!block->mapping)
	{
		free(block->protection);
		free(block);
		return NULL;
	}

	block->size = size;
	block->base = block->mapping;
	if (padding)
		block->base += (-(unsigned long)block->mapping) & (alignment - 1);
	for (unsigned long page = 0; page < page_count; page++)
		block->protection[page] = (word)protection;
	/* Keep the stage map first for the game's frequent protection queries. */
	s_physical_allocation **link = fixed_allocation ? &fixed_allocation->next : &physical_allocations;
	block->next = *link;
	*link = block;
	if (base)
		fixed_allocation = block;
	return block->base;
}

/* ---------- public code */

void *__stdcall XPhysicalAlloc(unsigned long size, unsigned long physical_address, unsigned long alignment, unsigned long protection)
{
	return allocate_physical_memory(size, physical_address, alignment, protection, 0xffffffffUL);
}

void *__stdcall XPhysicalAllocEx(unsigned long size, unsigned long minimum, unsigned long maximum, unsigned long alignment, unsigned long protection)
{
	/* The only constrained request observed in TU XMemAllocDefault. */
	if (minimum || maximum != 0xffffffUL || size > maximum + 1 || alignment != k_physical_memory_page_size)
		return NULL;
	return allocate_physical_memory(size, 0xffffffffUL, alignment, protection, maximum);
}

unsigned long __stdcall XPhysicalSize(void *address)
{
	std::lock_guard<std::mutex> lock(physical_memory_lock);
	s_physical_allocation *block = find_allocation(address);
	return block && block->base == address ? block->size : 0;
}

bool __stdcall XPhysicalFree(void *address)
{
	std::lock_guard<std::mutex> lock(physical_memory_lock);
	s_physical_allocation **link = &physical_allocations;
	while (*link && (*link)->base != address)
		link = &(*link)->next;
	s_physical_allocation *block = *link;
	if (!block || !physical_pages_free(block->mapping, block->mapping_size))
		return false;
	*link = block->next;
	if (block == fixed_allocation)
		fixed_allocation = NULL;
	free(block->protection);
	free(block);
	return true;
}

bool __stdcall XPhysicalProtect(void *address, unsigned long size, unsigned long protection)
{
	std::lock_guard<std::mutex> lock(physical_memory_lock);
	s_physical_allocation *block = find_allocation(address);
	if (!block || !size || !valid_protection(protection))
		return false;

	unsigned long offset = (unsigned long)address - (unsigned long)block->base;
	if (size > block->size - offset)
		return false;
	/* A journal entry records the original byte count, including partial pages.
	   Keep Xbox cache flags for queries on ordinary host RAM. */
	unsigned long first = offset & ~k_physical_memory_page_mask;
	unsigned long end = (offset + size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	if (!physical_pages_protect(block->base + first, end - first, protection != PAGE_READONLY))
		return false;

	for (unsigned long page = first / k_physical_memory_page_size; page < end / k_physical_memory_page_size; page++)
		block->protection[page] = (word)protection;
	return true;
}

unsigned long __stdcall XQueryMemoryProtect(void const *address)
{
	std::lock_guard<std::mutex> lock(physical_memory_lock);
	s_physical_allocation *block = find_allocation(address);
	if (!block)
		return 0;
	unsigned long offset = (unsigned long)address - (unsigned long)block->base;
	return block->protection[offset / k_physical_memory_page_size];
}

bool system_pages_guard(void *base, unsigned int size)
{
	unsigned int page = k_physical_memory_page_size;
	return physical_pages_protect(base, page, false) &&
		physical_pages_protect((byte *)base + size - page, page, false);
}
