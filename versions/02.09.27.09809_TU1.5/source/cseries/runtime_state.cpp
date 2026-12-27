/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\cseries\\runtime_state.cpp"

/* ---------- types */

struct s_runtime_state_globals
{
	bool locked;
	void *base_address;
	long allocated_size;
	unsigned long size_checksum;
};

/* ---------- globals */

s_runtime_state_globals g_runtime_state_globals;

/* ---------- public code */

void runtime_state_shell_initialize(void)
{
	match_assert(THIS_FILE, 46, !g_runtime_state_globals.base_address);
	g_runtime_state_globals.base_address = runtime_state_allocate_buffer(k_runtime_state_size);
	match_assert(THIS_FILE, 48, g_runtime_state_globals.base_address);
	debug_track_nonheap_alloc(g_runtime_state_globals.base_address, k_runtime_state_size, _debug_memory_type_normal, THIS_FILE, 49, "runtime state buffer", "", NULL);
	g_runtime_state_globals.allocated_size = 0;
}

void runtime_state_shell_dispose(void)
{
	if (g_runtime_state_globals.base_address)
	{
		debug_track_nonheap_free(g_runtime_state_globals.base_address, THIS_FILE, 61);
		runtime_state_free_buffer(g_runtime_state_globals.base_address);
		csmemset(&g_runtime_state_globals, 0, sizeof(g_runtime_state_globals));
	}
}

void runtime_state_initialize(void)
{
	match_assert(THIS_FILE, 71, g_runtime_state_globals.base_address);
}

void runtime_state_dispose(void)
{
}

void runtime_state_initialize_for_new_map(void)
{
	g_runtime_state_globals.locked = true;
}

void runtime_state_dispose_from_old_map(void)
{
}

void *runtime_state_malloc(char const *name, char const *type, long size)
{
	return runtime_state_malloc_aligned(name, type, size, 2);
}

void *runtime_state_malloc_aligned(char const *name, char const *type, long size, long alignment_bits)
{
	void *base_address;
	void *aligned_address;
	long true_size;

	match_assert(THIS_FILE, 108, !g_runtime_state_globals.locked);

	base_address = offset_pointer(g_runtime_state_globals.base_address, g_runtime_state_globals.allocated_size);
	aligned_address = align_pointer(base_address, alignment_bits);
	true_size = pointer_difference(base_address, aligned_address) + size;
	match_assert(THIS_FILE, 115, g_runtime_state_globals.allocated_size+true_size<=k_runtime_state_size);

	g_runtime_state_globals.allocated_size += true_size;
	crc_checksum_buffer(&g_runtime_state_globals.size_checksum, &true_size, sizeof(true_size));

	return aligned_address;
}

s_data_array *runtime_state_data_new(char const *name, long maximum_count, long size)
{
	long allocation_size = data_allocation_size(maximum_count, size, 0);
	s_data_array *data = (s_data_array *)runtime_state_malloc(name, "data array", allocation_size);

	data_initialize(data, name, maximum_count, size, 0, g_no_allocation);

	return data;
}

s_memory_pool *runtime_state_memory_pool_new(char const *name, long size)
{
	long allocation_size = memory_pool_allocation_size(size);
	s_memory_pool *pool = (s_memory_pool *)runtime_state_malloc(name, "memory pool", allocation_size);

	memory_pool_initialize(pool, name, size, NULL);

	return pool;
}

void const *runtime_state_get_buffer_address(long *buffer_size)
{
	match_assert(THIS_FILE, 206, buffer_size);

	*buffer_size = g_runtime_state_globals.allocated_size;

	return g_runtime_state_globals.base_address;
}
