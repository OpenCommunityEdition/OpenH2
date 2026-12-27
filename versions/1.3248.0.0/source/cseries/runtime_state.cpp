#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/runtime_state.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"

extern c_no_allocation *g_no_allocation;

inline size_t align_address(size_t address, long alignment_bits)
{
	size_t mask = (long)((1ULL << alignment_bits) - 1);

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return (void *)align_address((size_t)pointer, alignment_bits);
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\runtime_state.cpp"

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
	g_runtime_state_globals.allocated_size = 0;
}

void runtime_state_shell_dispose(void)
{
	if (g_runtime_state_globals.base_address)
	{
		runtime_state_free_buffer(g_runtime_state_globals.base_address);
		csmemset(&g_runtime_state_globals, 0, sizeof(g_runtime_state_globals));
	}
}

void runtime_state_initialize(void)
{
	match_assert(THIS_FILE, 69, g_runtime_state_globals.base_address);
}

// The runtime_state entry in the game system table identifies the two empty callbacks.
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

	match_assert(THIS_FILE, 106, !g_runtime_state_globals.locked);

	base_address = offset_pointer(g_runtime_state_globals.base_address, g_runtime_state_globals.allocated_size);
	aligned_address = align_pointer(base_address, alignment_bits);
	true_size = ((byte *)aligned_address - (byte *)base_address) + size;
	match_assert(THIS_FILE, 113, g_runtime_state_globals.allocated_size+true_size<=k_runtime_state_size);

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
	long allocation_size = memory_pool_allocation_size((unsigned int)size);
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
