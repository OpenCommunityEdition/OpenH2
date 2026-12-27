#include "cseries/cseries.h"
#include "cseries/cseries_system_memory.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries_system_memory.cpp"

extern "C"
{
	__declspec(dllimport) void *GetProcessHeap(void);
	__declspec(dllimport) void *HeapAlloc(void *, dword, size_t);
	__declspec(dllimport) void *HeapReAlloc(void *, dword, void *, size_t);
	__declspec(dllimport) int HeapFree(void *, dword, void *);
	__declspec(dllimport) size_t HeapSize(void *, dword, void *);
}

extern void *(*h2a2_on_system_malloc)(size_t size, long alignment, char const *file, long line);
extern void *(*h2a2_on_system_realloc)(void *pointer, size_t size, long alignment, char const *file, long line);
extern void (*h2a2_on_system_free)(void *pointer);

void system_heap_validate(void)
{
}

void *system_malloc(size_t size, char const *file, long line)
{
	size_t allocation_size = size;
	size_t guard_page_allocation_size = 0;

	match_assert(THIS_FILE, 59, size>0);

	if (h2a2_on_system_malloc)
	{
		return h2a2_on_system_malloc(size, 1, file, line);
	}

	void *result = HeapAlloc(GetProcessHeap(), 0, allocation_size);

	if (result)
	{
		match_assert(THIS_FILE, 102, (system_get_used_memory_size(result) + guard_page_allocation_size) >= allocation_size);
	}

	return result;
}

void system_free(void *pointer)
{
	match_assert(THIS_FILE, 112, pointer);

	if (h2a2_on_system_free)
	{
		h2a2_on_system_free(pointer);
	}
	else
	{
		HeapFree(GetProcessHeap(), 0, pointer);
	}
}

void *system_realloc(void *pointer, size_t size, char const *file, long line)
{
	if (h2a2_on_system_realloc)
	{
		return h2a2_on_system_realloc(pointer, size, 0, file, line);
	}

	void *result = NULL;

	if (size > 0)
	{
		if (pointer)
		{
			result = HeapReAlloc(GetProcessHeap(), 0, pointer, size);
		}
	}

	if (!result)
	{
		if (size > 0)
		{
			void *new_pointer = system_malloc(size, file, line);

			if (pointer && new_pointer)
			{
				size_t old_size = system_get_used_memory_size(pointer);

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

	return result;
}

size_t system_get_used_memory_size(void *pointer)
{
	match_assert(THIS_FILE, 239, h2a2_on_system_malloc == 0);
	return HeapSize(GetProcessHeap(), 0, pointer);
}

unsigned long system_memory_get_alignment_bits(void)
{
	return 3;
}
