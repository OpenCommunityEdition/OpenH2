#ifndef __MEMORY_POOL_H__
#define __MEMORY_POOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct memory_pool;

/* ---------- prototypes */

memory_pool *memory_pool_new(char const *name, long size);
void memory_pool_dispose(memory_pool *pool);
void memory_pool_toggle_reference_tracking(memory_pool *pool, bool track_references);
long memory_pool_allocation_size(long size);
void memory_pool_initialize(memory_pool *pool, char const *name, long size);
void memory_pool_clear(memory_pool *pool);
bool memory_pool_block_allocate(memory_pool *pool, void **reference, long size);
bool memory_pool_block_reallocate(memory_pool *pool, void **reference, long new_size);
void memory_pool_block_free(memory_pool *pool, void **reference);
long memory_pool_get_block_size(memory_pool *pool, void **reference);
void memory_pool_compact(memory_pool *pool);
void memory_pool_check_validity(memory_pool *pool);
long memory_pool_get_free_size(memory_pool *pool);
long memory_pool_get_used_size(memory_pool *pool);
long memory_pool_get_contiguous_free_size(memory_pool *pool);

#endif // __MEMORY_POOL_H__
