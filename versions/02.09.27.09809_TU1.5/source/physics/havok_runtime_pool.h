#ifndef __HAVOK_RUNTIME_POOL_H__
#define __HAVOK_RUNTIME_POOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_memory_pool.h"

/* ---------- forward declarations */

class hkMemory;
struct s_runtime_pool_memory_usage;

/* ---------- prototypes */

long calculate_16byte_aligned_runtime_pool_size();
hkMemory *initialize_runtime_pool(void *memory);
void dispose_runtime_pool(hkMemory *runtime_pool);
bool is_runtime_pool_memory_address(void *address, hkMemory *pool);
void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);

#endif // __HAVOK_RUNTIME_POOL_H__
