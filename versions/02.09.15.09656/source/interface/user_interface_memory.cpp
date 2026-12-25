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

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_memory.cpp"

enum
{
	k_user_interface_large_memory_pool_size = 0x100000,
	k_user_interface_medium_memory_pool_size = 0x60000,
	k_user_interface_small_memory_pool_size = 0x18000
};

/* ---------- macros */

// Only debug versions count the blocks.
#ifdef DEBUG
#define ui_memory_statistics_add(size) (g_number_of_blocks_allocated++, g_number_of_bytes_allocated += (size))
#define ui_memory_statistics_remove(size) (g_number_of_blocks_allocated--, g_number_of_bytes_allocated -= (size))
#else
#define ui_memory_statistics_add(size) ((void)(size))
#define ui_memory_statistics_remove(size) ((void)(size))
#endif

/* ---------- types */

class c_user_interface_allocation : public c_allocation_base
{
public:
	c_user_interface_allocation()
	{
	}

	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

/* ---------- prototypes */

#ifdef DEBUG
void user_interface_memory_print_usage(void);
#else
#define user_interface_memory_print_usage() ((void)0)
#endif
void user_interface_memory_pool_verify(void);
static void user_interface_out_of_memory(unsigned int size, char const *file, long line);
#ifdef DEBUG
static void user_interface_memory_update_status_line(void);
#else
#define user_interface_memory_update_status_line() ((void)0)
#endif

/* ---------- globals */

static s_memory_pool *g_ui_memory_pool;
bool g_display_ui_memory;
#ifdef DEBUG
static bool g_ui_memory_status_line_initialized;
static long g_number_of_blocks_allocated;
static long g_number_of_bytes_allocated;
#endif
static c_physical_memory_allocation g_physical_memory_allocation(_memory_stage_map_configuration, "ui");
static c_user_interface_allocation g_user_interface_allocation;
#ifdef DEBUG
s_status_line g_ui_memory_status_line;
#endif

/* ---------- code */

void user_interface_memory_initialize(e_map_memory_configuration memory_configuration)
{
	long size = k_user_interface_large_memory_pool_size;

	switch (memory_configuration)
	{
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
		size = k_user_interface_large_memory_pool_size;
		break;
	case _map_memory_configuration_campaign_online:
		size = k_user_interface_medium_memory_pool_size;
		break;
	case _map_memory_configuration_campaign:
		size = k_user_interface_small_memory_pool_size;
		break;
	default:
		match_unreachable(THIS_FILE, 134);
		break;
	}

	match_assert(THIS_FILE, 138, g_ui_memory_pool==NULL);
	g_ui_memory_pool = memory_pool_new("ui memory pool", size, &g_physical_memory_allocation);

	if (g_ui_memory_pool != NULL)
	{
		memory_pool_toggle_reference_tracking(g_ui_memory_pool, false);
		memory_pool_toggle_allocation_from_anywhere_in_pool(g_ui_memory_pool, true);
	}

#ifdef DEBUG
	if (!g_ui_memory_status_line_initialized)
	{
		status_lines_initialize(&g_ui_memory_status_line, &g_display_ui_memory, 1);
		g_ui_memory_status_line_initialized = true;
	}
#endif
}

void user_interface_memory_dispose(void)
{
	if (g_ui_memory_pool != NULL)
	{
		user_interface_memory_print_usage();
		memory_pool_dispose(g_ui_memory_pool);
		g_ui_memory_pool = NULL;
	}
}

#ifdef DEBUG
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
#endif

c_allocation_base *user_interface_memory_allocation(void)
{
	return &g_user_interface_allocation;
}

void *user_interface_malloc_tracked(unsigned int size, char const *file, long line)
{
	void *ptr;

	match_assert(THIS_FILE, 206, g_ui_memory_pool != NULL);

	if (memory_pool_block_allocate(g_ui_memory_pool, &ptr, size, file, line))
	{
		ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &ptr));
	}
	else
	{
		user_interface_reclaim_memory();

		if (memory_pool_block_allocate(g_ui_memory_pool, &ptr, size, file, line))
		{
			ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &ptr));
		}
		else
		{
			user_interface_out_of_memory(size, file, line);
			ptr = NULL;
		}
	}

	user_interface_memory_update_status_line();

	return ptr;
}

void *user_interface_calloc_tracked(unsigned int size, char const *file, long line)
{
	void *ptr = user_interface_malloc_tracked(size, file, line);

	if (ptr != NULL)
	{
		csmemset(ptr, 0, size);
	}

	return ptr;
}

void *user_interface_realloc_tracked(void *ptr, unsigned int size, char const *file, long line)
{
	match_assert(THIS_FILE, 254, g_ui_memory_pool != NULL);

	if (ptr == NULL)
	{
		ptr = user_interface_malloc_tracked(size, file, line);
	}
	else
	{
		ui_memory_statistics_remove(memory_pool_get_block_size(g_ui_memory_pool, &ptr));

		if (memory_pool_block_reallocate(g_ui_memory_pool, &ptr, size, file, line))
		{
			ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &ptr));
		}
		else
		{
			user_interface_reclaim_memory();

			if (memory_pool_block_reallocate(g_ui_memory_pool, &ptr, size, file, line))
			{
				ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &ptr));
			}
			else
			{
				user_interface_out_of_memory(size, file, line);
				ptr = NULL;
			}
		}
	}

	user_interface_memory_update_status_line();

	return ptr;
}

s_data_array *user_interface_data_new_tracked(char const *name, long maximum_count, long size, char const *file, long line)
{
	s_data_array *result = data_new(name, maximum_count, size, 0, file, line, &g_user_interface_allocation);

	return result;
}

#ifdef DEBUG
void *operator new(unsigned int size, char const *file, long line, e_ui_allocation_marker marker)
{
	return user_interface_malloc_tracked(size, file, line);
}

void operator delete(void *ptr, char const *file, long line, e_ui_allocation_marker marker)
{
	user_interface_free(ptr);
}
#else
void *user_interface_malloc(unsigned int size)
{
	return user_interface_malloc_tracked(size, NULL, 0);
}

void *operator new(unsigned int size, e_ui_allocation_marker marker)
{
	return user_interface_malloc(size);
}

void operator delete(void *ptr, e_ui_allocation_marker marker)
{
	user_interface_free(ptr);
}
#endif

void user_interface_free(void *ptr)
{
	match_assert(THIS_FILE, 373, g_ui_memory_pool != NULL);

	ui_memory_statistics_remove(memory_pool_get_block_size(g_ui_memory_pool, &ptr));
	memory_pool_block_free(g_ui_memory_pool, &ptr);
	user_interface_memory_update_status_line();
}

void user_interface_memory_pool_verify(void)
{
	memory_pool_check_validity(g_ui_memory_pool);
}

void user_interface_memory_dump(char const *prefix)
{
	memory_pool_dump_to_file(g_ui_memory_pool, prefix);
}

static void user_interface_out_of_memory(unsigned int size, char const *file, long line)
{
	user_interface_memory_dump("ui");
	match_vwarn(THIS_FILE, 405, false, csnzprintf(temporary, sizeof(temporary), "OUT OF MEMORY: ui failed to allocate %d bytes at %s(%d)", size, file == NULL ? "NULL" : file, line));
}

c_allocation_base *get_user_interface_allocation(void)
{
	return &g_user_interface_allocation;
}

#ifdef DEBUG
static void user_interface_memory_update_status_line(void)
{
	g_ui_memory_status_line.text.print("ui memory: #%ld blocks : %ld bytes used",
		g_number_of_blocks_allocated,
		g_number_of_bytes_allocated);
}
#endif

inline void *c_user_interface_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
#ifdef DEBUG
	void *ptr = NULL;

	{
		static profile_section profile_section_mem_user_interface_allocate = { "mem_user_interface_allocate", NONE, true };

		profile_enter(profile_section_mem_user_interface_allocate);
		ptr = user_interface_malloc_tracked(size, file, line);
		profile_exit(profile_section_mem_user_interface_allocate);
	}

	return ptr;
#else
	return user_interface_malloc(size);
#endif
}

inline void c_user_interface_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
#ifdef DEBUG
	{
		static profile_section profile_section_mem_user_interface_deallocate = { "mem_user_interface_deallocate", NONE, true };

		profile_enter(profile_section_mem_user_interface_deallocate);
		user_interface_free(pointer);
		profile_exit(profile_section_mem_user_interface_deallocate);
	}
#else
	user_interface_free(pointer);
#endif
}
