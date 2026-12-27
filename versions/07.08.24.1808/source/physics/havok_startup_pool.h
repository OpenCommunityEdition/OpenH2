#ifndef __HAVOK_STARTUP_POOL_H__
#define __HAVOK_STARTUP_POOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class hkMemory;
struct s_startup_pool_memory_usage;

/* ---------- prototypes */

long calculate_16byte_aligned_startup_pool_size();
hkMemory *initialize_startup_pool(void *memory);
void dispose_startup_pool(hkMemory *startup_pool);
bool is_startup_pool_memory_address(void *address, hkMemory *pool);
void havok_compute_startup_pool_memory_in_use(s_startup_pool_memory_usage *startup_pool_memory_usage, hkMemory *pool);

#endif // __HAVOK_STARTUP_POOL_H__
