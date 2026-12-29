/* ---------- headers */

#include "cseries/cseries.h"
#include "xbox/tu_shell.h"
#include "xbox/physical_memory.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* ---------- types */

/* Keep the requested byte count independent of the host allocator. */
struct s_xmem_heap_block
{
	void *allocation;
	SIZE_T size;
};

static_assert(sizeof(void *) == sizeof(DWORD));

/* ---------- private code */

static XALLOC_ATTRIBUTES allocation_attributes(DWORD attributes)
{
	XALLOC_ATTRIBUTES flags;
	memcpy(&flags, &attributes, sizeof(flags));
	return flags;
}

/* ---------- public code */

void *WINAPI XMemAllocDefault(SIZE_T size, DWORD attributes)
{
	XALLOC_ATTRIBUTES flags = allocation_attributes(attributes);
	if (flags.physical)
	{
		static DWORD const protection[] =
		{
			PAGE_READONLY, PAGE_READWRITE | PAGE_NOCACHE, PAGE_READWRITE, PAGE_READWRITE | PAGE_WRITECOMBINE
		};
		/* Alignment code 1 requires a physical range below 16 MiB. */
		if (flags.dwAlignment == 1)
			return XPhysicalAllocEx(size, 0, 0xffffffUL, k_physical_memory_page_size, protection[flags.protection_index]);
		DWORD alignment = flags.dwAlignment ? 1UL << flags.dwAlignment : k_physical_memory_page_size;
		return XPhysicalAlloc(size, 0xffffffffUL, alignment, protection[flags.protection_index]);
	}

	/* Leave room for the host header even when the heap returns an address between boundaries. */
	unsigned long const mask = 15;
	if (size > ULONG_MAX - sizeof(s_xmem_heap_block) - mask)
		return NULL;
	void *allocation = malloc(size + sizeof(s_xmem_heap_block) + mask);
	if (!allocation)
		return NULL;
	void *address = (void *)(((unsigned long)allocation + sizeof(s_xmem_heap_block) + mask) & ~mask);
	s_xmem_heap_block *block = (s_xmem_heap_block *)address - 1;
	block->allocation = allocation;
	block->size = size;
	if (flags.dwZeroInitialize)
		memset(address, 0, size);
	return address;
}

SIZE_T WINAPI XMemSizeDefault(void *address, DWORD attributes)
{
	if (!address)
		return 0;
	if (allocation_attributes(attributes).physical)
		return XPhysicalSize(address);
	return ((s_xmem_heap_block *)address)[-1].size;
}

void WINAPI XMemFreeDefault(void *address, DWORD attributes)
{
	if (!address)
		return;
	if (allocation_attributes(attributes).physical)
		XPhysicalFree(address);
	else
		free(((s_xmem_heap_block *)address)[-1].allocation);
}
