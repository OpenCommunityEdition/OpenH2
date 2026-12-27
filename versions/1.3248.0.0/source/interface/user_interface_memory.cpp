#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"

class c_user_interface_allocation : public c_allocation_base
{
public:
	c_user_interface_allocation()
	{
	}

	virtual void *ALLOCATE(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

static s_memory_pool *g_ui_memory_pool;

void *operator new(size_t size, char const *file, long line, e_ui_allocation_marker marker)
{
	return user_interface_malloc_tracked(size, file, line);
}

void user_interface_memory_dump(char const *prefix)
{
	memory_pool_dump_to_file(g_ui_memory_pool, prefix);
}

static c_user_interface_allocation g_user_interface_allocation;

s_data_array *user_interface_data_new_tracked(char const *name, long maximum_count, long size, char const *file, long line)
{
	s_data_array *result = data_new(name, maximum_count, size, 0, file, line, &g_user_interface_allocation);

	return result;
}

static long g_number_of_bytes_allocated;

static long g_number_of_blocks_allocated;

void user_interface_memory_print_usage(void);

void user_interface_memory_dispose(void)
{
	if (g_ui_memory_pool != NULL)
	{
		user_interface_memory_print_usage();
		memory_pool_dispose(g_ui_memory_pool);
		g_ui_memory_pool = NULL;
	}
}

void user_interface_memory_print_usage(void)
{
	console_printf("ui memory: #%ld blocks : %ld bytes used",
		g_number_of_blocks_allocated,
		g_number_of_bytes_allocated);

	if (g_number_of_blocks_allocated != 0)
	{
		user_interface_memory_dump("ui_leak");
	}
}

void user_interface_memory_pool_verify(void)
{
	memory_pool_check_validity(g_ui_memory_pool);
}

void operator delete(void *ptr, char const *file, long line, e_ui_allocation_marker marker)
{
	user_interface_free(ptr);
}
