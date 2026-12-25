#ifndef __RASTERIZER_MEMORY_H__
#define __RASTERIZER_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_rasterizer_memory_pool
{
	_rasterizer_memory_pool_CPU = 0,
	_rasterizer_memory_pool_GPU,

	k_number_of_rasterizer_memory_pools
};

/* ---------- prototypes */

void *rasterizer_memory_get(long designator);
void rasterizer_memory_flush_cache(void);
long rasterizer_memory_allocate(long pool, long element_count, long element_size);
void rasterizer_memory_reset(void);
void rasterizer_memory_initialize(void);

#endif // __RASTERIZER_MEMORY_H__
