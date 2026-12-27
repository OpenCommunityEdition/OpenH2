/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_memory.h"
#include "math/real_math.h"
#include "memory/memory_pool.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_memory.cpp"

/* ---------- globals */

static memory_pool *g_ui_memory_pool;
#ifdef DEBUG
static long g_number_of_blocks_allocated;
static long g_number_of_bytes_allocated;
#endif

/* ---------- code */

bool user_interface_memory_initialize(unsigned int size)
{
	match_assert(THIS_FILE, 38, g_ui_memory_pool == NULL);
	g_ui_memory_pool = memory_pool_new("ui memory pool", size);

	if (g_ui_memory_pool != NULL)
	{
		memory_pool_toggle_reference_tracking(g_ui_memory_pool, false);
	}

	return g_ui_memory_pool != NULL;
}

void user_interface_memory_dispose(void)
{
	if (g_ui_memory_pool != NULL)
	{
		memory_pool_dispose(g_ui_memory_pool);
		g_ui_memory_pool = NULL;
	}
}

void *user_interface_malloc(unsigned int size)
{
	void *ptr;

	match_assert(THIS_FILE, 65, g_ui_memory_pool != NULL);

	if (memory_pool_block_allocate(g_ui_memory_pool, &ptr, size))
	{
#ifdef DEBUG
		g_number_of_blocks_allocated++;
		g_number_of_bytes_allocated += size;
#endif
	}
	else
	{
		match_vwarn(THIS_FILE, 84, false, "the ui is running out of memory!");
		ptr = NULL;
	}

	return ptr;
}

void *user_interface_calloc(unsigned int size)
{
	void *ptr = user_interface_malloc(size);

	if (ptr != NULL)
	{
		csmemset(ptr, 0, size);
	}

	return ptr;
}

void *user_interface_realloc(void *ptr, unsigned int size)
{
	match_assert(THIS_FILE, 109, g_ui_memory_pool != NULL);

	if (ptr == NULL)
	{
		ptr = user_interface_malloc(size);
	}
	else
	{
#ifdef DEBUG
		g_number_of_blocks_allocated--;
		g_number_of_bytes_allocated -= memory_pool_get_block_size(g_ui_memory_pool, &ptr);
#endif

		if (memory_pool_block_reallocate(g_ui_memory_pool, &ptr, size))
		{
#ifdef DEBUG
			g_number_of_blocks_allocated++;
			g_number_of_bytes_allocated += size;
#endif
		}
		else
		{
			match_vwarn(THIS_FILE, 124, false, "the ui is running out of memory!");
			ptr = NULL;
		}
	}

	return ptr;
}

void user_interface_free(void *ptr)
{
	match_assert(THIS_FILE, 135, g_ui_memory_pool != NULL);

#ifdef DEBUG
	g_number_of_blocks_allocated--;
	g_number_of_bytes_allocated -= memory_pool_get_block_size(g_ui_memory_pool, &ptr);
#endif
	memory_pool_block_free(g_ui_memory_pool, &ptr);
}

void user_interface_memory_pool_verify(void)
{
	memory_pool_check_validity(g_ui_memory_pool);
}

void *operator new(unsigned int size, long unused0, long unused1)
{
	return user_interface_malloc(size);
}

void operator delete(void *ptr, long unused0, long unused1)
{
	user_interface_free(ptr);
}
