#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_allocation_base;
struct s_memory_pool;

/* ---------- prototypes */

s_memory_pool *memory_pool_new(char const *name, size_t size, c_allocation_base *allocation);
void memory_pool_dispose(s_memory_pool *pool);
s_memory_pool *fixed_memory_pool_new(char const *name, void *scratch_buffer, size_t scratch_size);
void fixed_memory_pool_free(s_memory_pool *pool);
void memory_pool_toggle_reference_tracking(s_memory_pool *pool, bool track_references);
void memory_pool_toggle_allocation_from_anywhere_in_pool(s_memory_pool *pool, bool can_allocate_from_anywhere);
void memory_pool_toggle_verification(s_memory_pool *pool, bool use_verification);
long memory_pool_allocation_size(size_t size);
void memory_pool_initialize(s_memory_pool *pool, char const *name, size_t size, c_allocation_base *allocation);
void memory_pool_clear(s_memory_pool *pool);
inline bool memory_pool_block_allocate(s_memory_pool *pool, long *reference, size_t size);
bool memory_pool_block_allocate(s_memory_pool *pool, long *reference, size_t size, char const *file, long line);
inline bool memory_pool_block_reallocate(s_memory_pool *pool, long *reference, size_t new_size);
bool memory_pool_block_reallocate(s_memory_pool *pool, long *reference, size_t new_size, char const *file, long line);
void memory_pool_block_free(s_memory_pool *pool, long *reference);
bool memory_pool_block_verify(s_memory_pool *pool, long const *reference);
long memory_pool_get_block_size(s_memory_pool *pool, long *reference);
void memory_pool_compact(s_memory_pool *pool);
void memory_pool_check_validity(s_memory_pool *pool);
long memory_pool_get_free_size(s_memory_pool *pool);
size_t memory_pool_get_used_size(s_memory_pool *pool);
void *memory_pool_block_address(s_memory_pool *pool, long offset);
long memory_pool_get_number_of_blocks(s_memory_pool *pool);
long memory_pool_get_contiguous_free_size(s_memory_pool *pool);
void memory_pool_dump_to_file(s_memory_pool *pool, char const *dump_prefix);

/* ---------- inline code */

inline bool memory_pool_block_allocate(s_memory_pool *pool, long *reference, size_t size)
{
	return memory_pool_block_allocate(pool, reference, size, NULL, 0);
}

inline bool memory_pool_block_reallocate(s_memory_pool *pool, long *reference, size_t new_size)
{
	return memory_pool_block_reallocate(pool, reference, new_size, NULL, 0);
}
