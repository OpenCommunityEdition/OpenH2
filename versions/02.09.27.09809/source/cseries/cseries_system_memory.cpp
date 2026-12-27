/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_system_memory.h"

#include "cseries/system_headers.h"

/* ---------- constants */

/* Without the heap, every allocation is made of whole pages. */
#ifdef _XBOX
#define USE_SYSTEM_HEAP false
#else
#define USE_SYSTEM_HEAP true
#endif
#if defined(DEBUG) && defined(_XBOX)
#define USE_GUARD_PAGES true
#else
#define USE_GUARD_PAGES false
#endif
#define VALIDATE_SYSTEM_HEAP false

enum
{
#ifdef _XBOX
	k_heap_alignment_bits = 4,
#else
	k_heap_alignment_bits = 3,
#endif
	k_physical_memory_page_size_bits = 12,

	k_windows_guard_page_protection = PAGE_READONLY
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\cseries_system_memory.cpp"

/* ---------- prototypes */

static unsigned int system_get_used_memory_size_internal(void *adjusted_pointer);

/* ---------- code */

void system_heap_validate(void)
{
	if (VALIDATE_SYSTEM_HEAP)
	{
		match_assert(THIS_FILE, 42, HeapValidate(GetProcessHeap(), 0, NULL));
	}
}

void *system_malloc(unsigned int size)
{
	void *result = NULL;
	unsigned int allocation_size = size;
	unsigned int guard_page_allocation_size = 0;

	match_assert(THIS_FILE, 56, size>0);

	if (USE_GUARD_PAGES)
	{
		guard_page_allocation_size = 2 * k_physical_memory_page_size;
		allocation_size = (allocation_size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
		allocation_size += guard_page_allocation_size;
	}

	if (USE_SYSTEM_HEAP)
	{
		result = HeapAlloc(GetProcessHeap(), 0, allocation_size);
	}
	else
	{
		result = VirtualAlloc(NULL, allocation_size, MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
		if (!result)
		{
			unsigned long error = GetLastError();

			error = error;
		}
	}

	if (result)
	{
		if (USE_GUARD_PAGES)
		{
			memory_set_protection(result, k_physical_memory_page_size, _memory_protection_readonly);
			memory_set_protection(offset_pointer(result, allocation_size - k_physical_memory_page_size), k_physical_memory_page_size, _memory_protection_readonly);
			result = offset_pointer(result, k_physical_memory_page_size);
		}

		match_assert(THIS_FILE, 95, (system_get_used_memory_size(result) + guard_page_allocation_size) >= allocation_size);
	}

	return result;
}

void system_free(void *pointer)
{
	void *adjusted_pointer = pointer;

	match_assert(THIS_FILE, 105, pointer);

	if (USE_GUARD_PAGES)
	{
		adjusted_pointer = offset_pointer(adjusted_pointer, -k_physical_memory_page_size);
	}

	if (USE_SYSTEM_HEAP)
	{
		HeapFree(GetProcessHeap(), 0, adjusted_pointer);
	}
	else
	{
		BOOL resultCode = VirtualFree(adjusted_pointer, 0, MEM_RELEASE);

		if (!resultCode)
		{
			unsigned long error = GetLastError();
		}
	}
}

void *system_realloc(void *pointer, unsigned int size)
{
	void *result = NULL;

#ifdef _XBOX
	if (size > 0 && !USE_SYSTEM_HEAP)
#else
	if (size > 0)
#endif
	{
		void *adjusted_pointer = pointer;
		unsigned int allocation_size = size;

		if (USE_GUARD_PAGES)
		{
			allocation_size = (allocation_size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
			allocation_size += 2 * k_physical_memory_page_size;
		}

		if (USE_GUARD_PAGES && adjusted_pointer)
		{
			adjusted_pointer = offset_pointer(adjusted_pointer, -k_physical_memory_page_size);
		}

		if (USE_SYSTEM_HEAP)
		{
			if (adjusted_pointer)
			{
				result = HeapReAlloc(GetProcessHeap(), 0, adjusted_pointer, size);
			}
		}
		else
		{
			if (adjusted_pointer)
			{
				MEMORY_BASIC_INFORMATION memory_basic_information;

				VirtualQuery(adjusted_pointer, &memory_basic_information, sizeof(memory_basic_information));
				if (allocation_size == memory_basic_information.RegionSize)
				{
					result = adjusted_pointer;
				}
			}
		}

		if (USE_GUARD_PAGES && result)
		{
			result = offset_pointer(result, k_physical_memory_page_size);
		}
	}

	if (!result)
	{
		if (size > 0)
		{
			void *new_pointer = system_malloc(size);

			if (pointer && new_pointer)
			{
				unsigned int old_size = system_get_used_memory_size(pointer);

				csmemcpy(new_pointer, pointer, MIN(old_size, size));
			}

			result = new_pointer;
			if (result)
			{
				system_free(pointer);
			}
		}
		else if (pointer)
		{
			system_free(pointer);
		}
	}

	if ((result == NULL) != (size == 0))
	{
		bool bp_here = true;
	}

	return result;
}

unsigned int system_get_used_memory_size(void *pointer)
{
	unsigned int result = 0;
	void *adjusted_pointer = pointer;

	if (USE_GUARD_PAGES && pointer)
	{
		adjusted_pointer = offset_pointer(adjusted_pointer, -k_physical_memory_page_size);
	}

	result = system_get_used_memory_size_internal(adjusted_pointer);

	return result;
}

static unsigned int system_get_used_memory_size_internal(void *adjusted_pointer)
{
	unsigned int result = 0;

	if (USE_SYSTEM_HEAP)
	{
		result = HeapSize(GetProcessHeap(), 0, adjusted_pointer);
	}
	else if (USE_GUARD_PAGES)
	{
		MEMORY_BASIC_INFORMATION memory_basic_information;
		unsigned int structure_size;
		void *local_pointer = adjusted_pointer;

		structure_size = VirtualQuery(local_pointer, &memory_basic_information, sizeof(memory_basic_information));
		match_assert(THIS_FILE, 238, structure_size == sizeof(memory_basic_information));
		match_assert(THIS_FILE, 239, memory_basic_information.RegionSize == k_physical_memory_page_size);
		match_assert(THIS_FILE, 240, memory_basic_information.Protect == k_windows_guard_page_protection);

		local_pointer = offset_pointer(local_pointer, k_physical_memory_page_size);
		structure_size = VirtualQuery(local_pointer, &memory_basic_information, sizeof(memory_basic_information));
		match_assert(THIS_FILE, 248, structure_size == sizeof(memory_basic_information));
		match_assert(THIS_FILE, 249, memory_basic_information.Protect == PAGE_READWRITE);
		result = memory_basic_information.RegionSize;

		local_pointer = offset_pointer(local_pointer, memory_basic_information.RegionSize);
		structure_size = VirtualQuery(local_pointer, &memory_basic_information, sizeof(memory_basic_information));
		match_assert(THIS_FILE, 258, structure_size == sizeof(memory_basic_information));
		match_assert(THIS_FILE, 259, memory_basic_information.RegionSize == k_physical_memory_page_size);
		match_assert(THIS_FILE, 260, memory_basic_information.Protect == k_windows_guard_page_protection);
	}
	else
	{
		MEMORY_BASIC_INFORMATION memory_basic_information;
		unsigned int structure_size = VirtualQuery(adjusted_pointer, &memory_basic_information, sizeof(memory_basic_information));

		match_assert(THIS_FILE, 267, structure_size == sizeof(memory_basic_information));
		result = memory_basic_information.RegionSize;
	}

	return result;
}

unsigned long system_memory_get_alignment_bits(void)
{
	unsigned long alignment_bits = 0;

	if (USE_SYSTEM_HEAP)
	{
		alignment_bits = k_heap_alignment_bits;
	}
	else
	{
		alignment_bits = k_physical_memory_page_size_bits;
	}

	return alignment_bits;
}
