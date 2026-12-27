#ifndef __HAVOK_OVERFLOW_POOL_H__
#define __HAVOK_OVERFLOW_POOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_memory_pool.h"

/* ---------- forward declarations */

class hkMemory;
struct s_overflow_pool_memory_usage;

/* ---------- prototypes */

long calculate_16byte_aligned_overflow_pool_size();
hkMemory *initialize_overflow_pool(void *memory, char *buffer, long buffer_count);
void dispose_overflow_pool(hkMemory *overflow_pool);
bool is_overflow_pool_memory_address(void *address, hkMemory *pool);
void havok_compute_overflow_pool_memory_in_use(s_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
unsigned long havok_get_overflow_pool_memory_usage(hkMemory *pool);

#endif // __HAVOK_OVERFLOW_POOL_H__
