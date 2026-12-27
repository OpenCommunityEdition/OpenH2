/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "rasterizer/rasterizer_memory.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_memory.cpp"

#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS 28
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS 3
#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET_MASK MASK(RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK (MASK(RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS) << RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT 31

#define RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator) ((designator) & FLAG(RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT))
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator) ((unsigned long)((designator) & RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK) >> RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator) ((designator) & RASTERIZER_MEMORY_DESIGNATOR_OFFSET_MASK)

#define k_rasterizer_GPU_frontend_budget 98304.0f

enum
{
	k_rasterizer_memory_block_size_in_bytes = 64,
	k_rasterizer_CPU_memory_pool_size_in_bytes = 0x40000,
	k_rasterizer_CPU_puddle_size_in_bytes = 1,
	k_rasterizer_GPU_memory_pool_count = 2,
	k_rasterizer_GPU_memory_pool_alignment = 64,
	k_rasterizer_GPU_memory_size_in_bytes = 0x100000,
	k_rasterizer_vertex_buffer_pool_size = 768
};

/* ---------- types */

struct s_rasterizer_GPU_memory_pool
{
	byte *base_address;
	unsigned long fence;
	bool fence_inserted;
};

struct s_rasterizer_memory_globals
{
	bool initialized;
	byte *physical_memory;
	long CPU_memory_pool_size;
	byte CPU_memory_pool[k_rasterizer_CPU_memory_pool_size_in_bytes];
	long CPU_memory_puddle_size;
	byte CPU_memory_puddle[k_rasterizer_CPU_puddle_size_in_bytes];
	long GPU_memory_pool_index;
	long GPU_memory_pool_size;
	long GPU_memory_pool_size_max;
	s_rasterizer_GPU_memory_pool GPU_memory_pools[k_rasterizer_GPU_memory_pool_count];
	bool GPU_cache_dirty;
	real GPU_frontend_remaining;
	long vertex_buffer_index;
	rasterizer_vertex_buffer vertex_buffers[k_rasterizer_vertex_buffer_pool_size];
};

/* ---------- globals */

static s_rasterizer_memory_globals rasterizer_memory_globals;

/* ---------- public code */

void rasterizer_memory_initialize(void)
{
	long pool_index;

	match_assert(THIS_FILE, 67, !rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 70, k_rasterizer_GPU_memory_pool_count<=(1<<RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS));

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
	rasterizer_memory_globals.CPU_memory_puddle_size= 0;
	csmemset(rasterizer_memory_globals.CPU_memory_pool, 0, sizeof(rasterizer_memory_globals.CPU_memory_pool));
	csmemset(rasterizer_memory_globals.CPU_memory_puddle, 0, sizeof(rasterizer_memory_globals.CPU_memory_puddle));
#ifdef _XBOX
	rasterizer_memory_globals.physical_memory= (byte *)_physical_memory_malloc(_memory_stage_game_initialize, "rasterizer memory pool", k_rasterizer_GPU_memory_size_in_bytes, 0, THIS_FILE, 87);
	match_assert(THIS_FILE, 88, rasterizer_memory_globals.physical_memory);
	match_assert(THIS_FILE, 89, ((dword)rasterizer_memory_globals.physical_memory&(k_rasterizer_GPU_memory_pool_alignment - 1))==0);
	rasterizer_memory_globals.GPU_memory_pool_index= 0;
	rasterizer_memory_globals.GPU_memory_pool_size= 0;
	rasterizer_memory_globals.GPU_memory_pool_size_max= k_rasterizer_GPU_memory_size_in_bytes/k_rasterizer_GPU_memory_pool_count;
	rasterizer_memory_globals.GPU_memory_pool_size_max&= ~(k_rasterizer_memory_block_size_in_bytes - 1);
	for (pool_index= 0; pool_index<k_rasterizer_GPU_memory_pool_count; pool_index++)
	{
		s_rasterizer_GPU_memory_pool *pool= &rasterizer_memory_globals.GPU_memory_pools[pool_index];

		pool->base_address= rasterizer_memory_globals.physical_memory + rasterizer_memory_globals.GPU_memory_pool_size_max*pool_index;
		pool->fence= 0;
		pool->fence_inserted= false;
	}
#endif // _XBOX
	rasterizer_memory_globals.vertex_buffer_index= 0;
	csmemset(rasterizer_memory_globals.vertex_buffers, 0, sizeof(rasterizer_memory_globals.vertex_buffers));
	rasterizer_memory_globals.initialized= true;
}

void rasterizer_memory_set_cost(s_rasterizer_memory_cost *cost, real cost_scale, long CPU_memory_in_bytes, long GPU_memory_in_bytes, real GPU_frontend_cost)
{
	match_assert(THIS_FILE, 123, cost);
	match_assert(THIS_FILE, 124, cost_scale>0.0f && cost_scale<=1.0f);
	match_assert(THIS_FILE, 125, CPU_memory_in_bytes>=0);
	match_assert(THIS_FILE, 126, GPU_memory_in_bytes>=0);
	match_assert(THIS_FILE, 127, GPU_frontend_cost>=0.0f);

	if (cost_scale!=1.0f)
	{
		CPU_memory_in_bytes= (long)ceilf((real)CPU_memory_in_bytes*cost_scale);
		GPU_memory_in_bytes= (long)ceilf((real)GPU_memory_in_bytes*cost_scale);
		GPU_frontend_cost*= cost_scale;
	}

	match_assert(THIS_FILE, 137, CPU_memory_in_bytes<=UNSIGNED_SHORT_MAX*k_rasterizer_memory_block_size_in_bytes);
	match_assert(THIS_FILE, 138, GPU_memory_in_bytes<=UNSIGNED_SHORT_MAX*k_rasterizer_memory_block_size_in_bytes);

	cost->CPU_memory_in_blocks= (word)(CPU_memory_in_bytes/k_rasterizer_memory_block_size_in_bytes);
	cost->GPU_memory_in_blocks= (word)(GPU_memory_in_bytes/k_rasterizer_memory_block_size_in_bytes);
	cost->GPU_frontend_cost= GPU_frontend_cost;
}

void rasterizer_memory_zero_cost(s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 151, result);

	csmemset(result, 0, sizeof(*result));
}

void rasterizer_memory_add_cost(s_rasterizer_memory_cost const *cost, s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 161, cost);
	match_assert(THIS_FILE, 162, result);

	result->CPU_memory_in_blocks+= cost->CPU_memory_in_blocks;
	result->GPU_memory_in_blocks+= cost->GPU_memory_in_blocks;
	result->GPU_frontend_cost+= cost->GPU_frontend_cost;
}

void rasterizer_memory_add_cost_difference(s_rasterizer_memory_cost const *higher_cost, s_rasterizer_memory_cost const *lower_cost, s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 176, higher_cost);
	match_assert(THIS_FILE, 177, lower_cost);
	match_assert(THIS_FILE, 178, result);

	result->CPU_memory_in_blocks+= higher_cost->CPU_memory_in_blocks - lower_cost->CPU_memory_in_blocks;
	result->GPU_memory_in_blocks+= higher_cost->GPU_memory_in_blocks - lower_cost->GPU_memory_in_blocks;
	result->GPU_frontend_cost+= higher_cost->GPU_frontend_cost - lower_cost->GPU_frontend_cost;
}

bool rasterizer_memory_compare_costs(s_rasterizer_memory_cost const *cost, s_rasterizer_memory_cost const *target_cost, bool ignore_GPU_frontend_cost)
{
	bool result= false;

	match_assert(THIS_FILE, 195, cost);
	match_assert(THIS_FILE, 196, target_cost);

	if (cost->CPU_memory_in_blocks<=target_cost->CPU_memory_in_blocks &&
		cost->GPU_memory_in_blocks<=target_cost->GPU_memory_in_blocks &&
		(cost->GPU_frontend_cost<=target_cost->GPU_frontend_cost || ignore_GPU_frontend_cost))
	{
		result= true;
	}

	return result;
}

long rasterizer_memory_bytes_remaining(long pool)
{
	long bytes_available= 0;

	match_assert(THIS_FILE, 216, rasterizer_memory_globals.initialized);

	switch (pool)
	{
	case _rasterizer_memory_pool_CPU:
		bytes_available= k_rasterizer_CPU_memory_pool_size_in_bytes - rasterizer_memory_globals.CPU_memory_pool_size;
		break;
	case _rasterizer_memory_pool_GPU:
		bytes_available= rasterizer_memory_globals.GPU_memory_pool_size_max - rasterizer_memory_globals.GPU_memory_pool_size;
		break;
	default:
		match_unreachable(THIS_FILE, 229);
	}

	match_assert(THIS_FILE, 232, bytes_available>=0);

	return bytes_available;
}

void rasterizer_memory_reset(bool swap_GPU_memory_pools)
{
	match_assert(THIS_FILE, 239, rasterizer_memory_globals.initialized);

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
	rasterizer_memory_globals.CPU_memory_puddle_size= 0;
	if (swap_GPU_memory_pools)
	{
		s_rasterizer_GPU_memory_pool *pool= &rasterizer_memory_globals.GPU_memory_pools[rasterizer_memory_globals.GPU_memory_pool_index];

		pool->fence= rasterizer_insert_fence();
		pool->fence_inserted= true;
		rasterizer_memory_globals.GPU_memory_pool_size= 0;
		rasterizer_memory_globals.GPU_memory_pool_index++;
		if (rasterizer_memory_globals.GPU_memory_pool_index>=k_rasterizer_GPU_memory_pool_count)
		{
			rasterizer_memory_globals.GPU_memory_pool_index= 0;
		}
		pool= &rasterizer_memory_globals.GPU_memory_pools[rasterizer_memory_globals.GPU_memory_pool_index];
		if (pool->fence_inserted)
		{
			rasterizer_block_on_fence(pool->fence);
			pool->fence= 0;
			pool->fence_inserted= false;
		}
		rasterizer_memory_globals.GPU_frontend_remaining= k_rasterizer_GPU_frontend_budget;
	}
}

real rasterizer_memory_GPU_frontend_remaining(void)
{
	match_assert(THIS_FILE, 283, rasterizer_memory_globals.GPU_frontend_remaining>=0.0f);

	return rasterizer_memory_globals.GPU_frontend_remaining;
}

void rasterizer_memory_GPU_frontend_allocate_from_cost(s_rasterizer_memory_cost const *cost)
{
	match_assert(THIS_FILE, 290, cost);
	match_assert(THIS_FILE, 291, cost->GPU_frontend_cost>=0.0f);

	rasterizer_memory_globals.GPU_frontend_remaining-= cost->GPU_frontend_cost;
	if (rasterizer_memory_globals.GPU_frontend_remaining<0.0f)
	{
		rasterizer_memory_globals.GPU_frontend_remaining= 0.0f;
	}
}

long rasterizer_memory_allocate(long pool, long element_count, long element_size)
{
	long result= NONE;
	long block_size= element_count*element_size;

	match_assert(THIS_FILE, 312, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 313, element_count>=0);
	match_assert(THIS_FILE, 314, element_size>0);

	if (element_count>0)
	{
		switch (pool)
		{
		case _rasterizer_memory_pool_CPU:
			result= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(rasterizer_memory_globals.CPU_memory_pool_size);
			rasterizer_memory_globals.CPU_memory_pool_size+= block_size;
			match_assert(THIS_FILE, 323, rasterizer_memory_globals.CPU_memory_pool_size<=k_rasterizer_CPU_memory_pool_size_in_bytes);
			break;
		case _rasterizer_memory_pool_GPU:
			result= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(rasterizer_memory_globals.GPU_memory_pool_size) |
				((rasterizer_memory_globals.GPU_memory_pool_index<<RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS) & RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK) |
				FLAG(RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT);
			rasterizer_memory_globals.GPU_memory_pool_size+= block_size;
			rasterizer_memory_globals.GPU_cache_dirty= true;
			match_assert(THIS_FILE, 330, rasterizer_memory_globals.GPU_memory_pool_size<=rasterizer_memory_globals.GPU_memory_pool_size_max);
			break;
		default:
			match_unreachable(THIS_FILE, 334);
		}
	}

	return result;
}

long rasterizer_memory_allocate_vertex_buffer(long vertex_type, long vertex_size, long vertex_count, long vertex_data_designator, long actual_vertex_offset_bytes)
{
	long vertex_buffer_index= NONE;
	rasterizer_vertex_buffer *vertex_buffer= NULL;
	void *data= rasterizer_memory_get(vertex_data_designator);

	match_assert(THIS_FILE, 351, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 352, rasterizer_memory_globals.vertex_buffer_index>=0 && rasterizer_memory_globals.vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);
	match_assert(THIS_FILE, 353, vertex_count>0);
	match_assert(THIS_FILE, 354, RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(vertex_data_designator));
	match_assert(THIS_FILE, 355, data);

	vertex_buffer_index= rasterizer_memory_globals.vertex_buffer_index;
	vertex_buffer= &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];
	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
	vertex_buffer->declaration_index= (byte)vertex_type;
	vertex_buffer->stride= (byte)vertex_size;
	vertex_buffer->count= (word)vertex_count;
	vertex_buffer->actual_vertex_offset_bytes= actual_vertex_offset_bytes;
	vertex_buffer->hardware_format= &vertex_buffer->local_d3d_vertex_buffer;
	rasterizer_vertex_buffer_register(vertex_buffer, data, true);

	rasterizer_memory_globals.vertex_buffer_index++;
	if (rasterizer_memory_globals.vertex_buffer_index>=k_rasterizer_vertex_buffer_pool_size)
	{
		rasterizer_memory_globals.vertex_buffer_index= 0;
	}

	return vertex_buffer_index;
}

void *rasterizer_memory_allocate_from_CPU_puddle(long element_count, long element_size)
{
	void *result= NULL;

	match_assert(THIS_FILE, 383, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 384, element_count>=0);
	match_assert(THIS_FILE, 385, element_size>0);

	if (rasterizer_memory_globals.CPU_memory_puddle_size + element_count*element_size<=k_rasterizer_CPU_puddle_size_in_bytes)
	{
		result= &rasterizer_memory_globals.CPU_memory_puddle[rasterizer_memory_globals.CPU_memory_puddle_size];
		rasterizer_memory_globals.CPU_memory_puddle_size+= element_count*element_size;
	}

	return result;
}

void *rasterizer_memory_get(long designator)
{
	void *result= NULL;

	match_assert(THIS_FILE, 401, rasterizer_memory_globals.initialized);

	if (designator!=NONE)
	{
		long offset_in_bytes= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator);
		long pool_index= RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator);

		if (RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator))
		{
			s_rasterizer_GPU_memory_pool *pool= &rasterizer_memory_globals.GPU_memory_pools[pool_index];

			match_assert(THIS_FILE, 412, pool_index>=0 && pool_index<k_rasterizer_GPU_memory_pool_count);
			match_assert(THIS_FILE, 413, offset_in_bytes>=0 && offset_in_bytes<rasterizer_memory_globals.GPU_memory_pool_size);

			result= pool->base_address + offset_in_bytes;
		}
		else
		{
			match_assert(THIS_FILE, 418, pool_index==0);
			match_assert(THIS_FILE, 419, offset_in_bytes>=0 && offset_in_bytes<rasterizer_memory_globals.CPU_memory_pool_size);

			result= &rasterizer_memory_globals.CPU_memory_pool[offset_in_bytes];
		}
	}

	return result;
}

rasterizer_vertex_buffer *rasterizer_memory_get_vertex_buffer(long vertex_buffer_index)
{
	match_assert(THIS_FILE, 430, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 431, vertex_buffer_index>=0 && vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);

	return &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];
}

void *rasterizer_memory_get_vertex_buffer_data(long vertex_buffer_index)
{
	rasterizer_vertex_buffer *vertex_buffer= NULL;

	match_assert(THIS_FILE, 441, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 442, vertex_buffer_index>=0 && vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);

	vertex_buffer= &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];

	return vertex_buffer->base_address;
}

void rasterizer_memory_flush_cache(void)
{
	if (rasterizer_memory_globals.GPU_cache_dirty)
	{
#ifdef _XBOX
		__asm wbinvd
#endif
		rasterizer_memory_globals.GPU_cache_dirty= false;
	}
}
