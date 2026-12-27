/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_memory.cpp"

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
	k_rasterizer_CPU_memory_pool_size_in_bytes = 0x27000,
	k_rasterizer_CPU_puddle_size_in_bytes = 1,
	k_rasterizer_GPU_memory_pool_count = 1,
	k_rasterizer_vertex_buffer_pool_size = 768
};

/* ---------- types */

struct s_rasterizer_memory_cost
{
	word CPU_memory_in_blocks;
	word GPU_memory_in_blocks;
	real GPU_frontend_cost;
};

struct s_rasterizer_memory_globals
{
	bool initialized;
	long unknown4; /* 0x04 */
	long CPU_memory_pool_size;
	byte CPU_memory_pool[k_rasterizer_CPU_memory_pool_size_in_bytes];
	long CPU_memory_puddle_size;
	byte CPU_memory_puddle[k_rasterizer_CPU_puddle_size_in_bytes];
	long GPU_memory_pool_index;
	long GPU_memory_pool_size;
	long GPU_memory_pool_size_max;
	byte unknown27020[0x18]; /* 0x27020 */
	bool GPU_cache_dirty;
	real GPU_frontend_remaining;
	long vertex_buffer_index;
	rasterizer_vertex_buffer vertex_buffers[k_rasterizer_vertex_buffer_pool_size];
};

/* ---------- prototypes */

void rasterizer_memory_set_cost(s_rasterizer_memory_cost *cost, real cost_scale, long CPU_memory_in_bytes, long GPU_memory_in_bytes, real GPU_frontend_cost);
void rasterizer_memory_zero_cost(s_rasterizer_memory_cost *result);
void rasterizer_memory_add_cost(s_rasterizer_memory_cost const *cost, s_rasterizer_memory_cost *result);
void rasterizer_memory_add_cost_difference(s_rasterizer_memory_cost const *higher_cost, s_rasterizer_memory_cost const *lower_cost, s_rasterizer_memory_cost *result);
bool rasterizer_memory_compare_costs(s_rasterizer_memory_cost const *cost, s_rasterizer_memory_cost const *target_cost, bool ignore_GPU_frontend_cost);
long rasterizer_memory_bytes_remaining(long pool);
real rasterizer_memory_GPU_frontend_remaining(void);
void rasterizer_memory_GPU_frontend_allocate_from_cost(s_rasterizer_memory_cost const *cost);
long rasterizer_memory_allocate_vertex_buffer(long vertex_declaration_index, long vertex_stride, long vertex_count, long vertex_data_designator, long actual_vertex_offset_bytes);
void *rasterizer_memory_allocate_from_CPU_puddle(long element_count, long element_size);
rasterizer_vertex_buffer *rasterizer_memory_get_vertex_buffer(long vertex_buffer_index);
void *rasterizer_memory_get_vertex_buffer_data(long vertex_buffer_index);

/* ---------- globals */

static s_rasterizer_memory_globals rasterizer_memory_globals;

/* ---------- public code */

void rasterizer_memory_initialize(
	void)
{
	static bool initialize= true;

	if (initialize)
	{
		initialize= false;
	}
	else
	{
		return;
	}

	match_assert(THIS_FILE, 79, !rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 82, k_rasterizer_GPU_memory_pool_count<=(1<<RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS));

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
	rasterizer_memory_globals.CPU_memory_puddle_size= 0;
	csmemset(rasterizer_memory_globals.CPU_memory_pool, 0, sizeof(rasterizer_memory_globals.CPU_memory_pool));
	csmemset(rasterizer_memory_globals.CPU_memory_puddle, 0, sizeof(rasterizer_memory_globals.CPU_memory_puddle));
#ifdef _XBOX
	rasterizer_memory_globals.GPU_memory_pool_index= 0;
	rasterizer_memory_globals.GPU_memory_pool_size= 0;
	rasterizer_memory_globals.GPU_memory_pool_size_max= 0;
	rasterizer_memory_globals.GPU_memory_pool_size_max&= ~(k_rasterizer_memory_block_size_in_bytes - 1);
#endif
	rasterizer_memory_globals.vertex_buffer_index= 0;
	csmemset(rasterizer_memory_globals.vertex_buffers, 0, sizeof(rasterizer_memory_globals.vertex_buffers));
	rasterizer_memory_globals.initialized= true;
}

void rasterizer_memory_set_cost(
	s_rasterizer_memory_cost *cost,
	real cost_scale,
	long CPU_memory_in_bytes,
	long GPU_memory_in_bytes,
	real GPU_frontend_cost)
{
	match_assert(THIS_FILE, 135, cost);
	match_assert(THIS_FILE, 136, cost_scale>0.0f && cost_scale<=1.0f);
	match_assert(THIS_FILE, 137, CPU_memory_in_bytes>=0);
	match_assert(THIS_FILE, 138, GPU_memory_in_bytes>=0);
	match_assert(THIS_FILE, 139, GPU_frontend_cost>=0.0f);

	if (cost_scale!=1.0f)
	{
		CPU_memory_in_bytes= (long)ceilf((real)CPU_memory_in_bytes*cost_scale);
		GPU_memory_in_bytes= (long)ceilf((real)GPU_memory_in_bytes*cost_scale);
		GPU_frontend_cost*= cost_scale;
	}

	match_assert(THIS_FILE, 149, CPU_memory_in_bytes<=UNSIGNED_SHORT_MAX*k_rasterizer_memory_block_size_in_bytes);
	match_assert(THIS_FILE, 150, GPU_memory_in_bytes<=UNSIGNED_SHORT_MAX*k_rasterizer_memory_block_size_in_bytes);

	cost->CPU_memory_in_blocks= (word)(CPU_memory_in_bytes/k_rasterizer_memory_block_size_in_bytes);
	cost->GPU_memory_in_blocks= (word)(GPU_memory_in_bytes/k_rasterizer_memory_block_size_in_bytes);
	cost->GPU_frontend_cost= GPU_frontend_cost;
}

void rasterizer_memory_zero_cost(
	s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 163, result);

	csmemset(result, 0, sizeof(*result));
}

void rasterizer_memory_add_cost(
	s_rasterizer_memory_cost const *cost,
	s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 173, cost);
	match_assert(THIS_FILE, 174, result);

	result->CPU_memory_in_blocks+= cost->CPU_memory_in_blocks;
	result->GPU_memory_in_blocks+= cost->GPU_memory_in_blocks;
	result->GPU_frontend_cost+= cost->GPU_frontend_cost;
}

void rasterizer_memory_add_cost_difference(
	s_rasterizer_memory_cost const *higher_cost,
	s_rasterizer_memory_cost const *lower_cost,
	s_rasterizer_memory_cost *result)
{
	match_assert(THIS_FILE, 188, higher_cost);
	match_assert(THIS_FILE, 189, lower_cost);
	match_assert(THIS_FILE, 190, result);

	result->CPU_memory_in_blocks+= higher_cost->CPU_memory_in_blocks - lower_cost->CPU_memory_in_blocks;
	result->GPU_memory_in_blocks+= higher_cost->GPU_memory_in_blocks - lower_cost->GPU_memory_in_blocks;
	result->GPU_frontend_cost+= higher_cost->GPU_frontend_cost - lower_cost->GPU_frontend_cost;
}

bool rasterizer_memory_compare_costs(
	s_rasterizer_memory_cost const *cost,
	s_rasterizer_memory_cost const *target_cost,
	bool ignore_GPU_frontend_cost)
{
	bool result= false;

	match_assert(THIS_FILE, 207, cost);
	match_assert(THIS_FILE, 208, target_cost);

	if (cost->CPU_memory_in_blocks<=target_cost->CPU_memory_in_blocks &&
		cost->GPU_memory_in_blocks<=target_cost->GPU_memory_in_blocks &&
		(cost->GPU_frontend_cost<=target_cost->GPU_frontend_cost || ignore_GPU_frontend_cost))
	{
		result= true;
	}

	return result;
}

long rasterizer_memory_bytes_remaining(
	long pool)
{
	long bytes_available= 0;

	match_assert(THIS_FILE, 228, rasterizer_memory_globals.initialized);

	switch (pool)
	{
	case _rasterizer_memory_pool_CPU:
		bytes_available= k_rasterizer_CPU_memory_pool_size_in_bytes - rasterizer_memory_globals.CPU_memory_pool_size;
		break;
	case _rasterizer_memory_pool_GPU:
		bytes_available= rasterizer_memory_globals.GPU_memory_pool_size_max - rasterizer_memory_globals.GPU_memory_pool_size;
		break;
	default:
		match_unreachable(THIS_FILE, 241);
	}

	match_assert(THIS_FILE, 244, bytes_available>=0);

	return bytes_available;
}

void rasterizer_memory_reset(
	void)
{
	match_assert(THIS_FILE, 253, rasterizer_memory_globals.initialized);

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
	rasterizer_memory_globals.CPU_memory_puddle_size= 0;
	rasterizer_memory_globals.GPU_memory_pool_size= 0;
	rasterizer_memory_globals.GPU_frontend_remaining= k_rasterizer_GPU_frontend_budget;
}

real rasterizer_memory_GPU_frontend_remaining(
	void)
{
	match_assert(THIS_FILE, 294, rasterizer_memory_globals.GPU_frontend_remaining>=0.0f);

	return rasterizer_memory_globals.GPU_frontend_remaining;
}

void rasterizer_memory_GPU_frontend_allocate_from_cost(
	s_rasterizer_memory_cost const *cost)
{
	match_assert(THIS_FILE, 301, cost);
	match_assert(THIS_FILE, 302, cost->GPU_frontend_cost>=0.0f);

	rasterizer_memory_globals.GPU_frontend_remaining-= cost->GPU_frontend_cost;
	if (rasterizer_memory_globals.GPU_frontend_remaining<0.0f)
	{
		rasterizer_memory_globals.GPU_frontend_remaining= 0.0f;
	}
}

long rasterizer_memory_allocate(
	long pool,
	long element_count,
	long element_size)
{
	static long CPU_memory_pool_warning_size= 32*1024;
	long result= NONE;
	long block_size= element_count*element_size;

	if (block_size%4!=0)
	{
		block_size+= 4 - block_size%4;
	}

	match_assert(THIS_FILE, 333, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 334, element_count>=0);
	match_assert(THIS_FILE, 335, element_size>0);

	if (element_count>0)
	{
		switch (pool)
		{
		case _rasterizer_memory_pool_CPU:
			if (rasterizer_memory_globals.CPU_memory_pool_size + block_size<=k_rasterizer_CPU_memory_pool_size_in_bytes)
			{
				result= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(rasterizer_memory_globals.CPU_memory_pool_size);
				rasterizer_memory_globals.CPU_memory_pool_size+= block_size;
				if (rasterizer_memory_globals.CPU_memory_pool_size>CPU_memory_pool_warning_size)
				{
					long k_reached= (long)((real)rasterizer_memory_globals.CPU_memory_pool_size/1024.0f);

					data_mine_insert_memory_usage("CPU MEMORY POOL", k_reached);
					CPU_memory_pool_warning_size= rasterizer_memory_globals.CPU_memory_pool_size + 2048;
				}
			}
			break;
		case _rasterizer_memory_pool_GPU:
			result= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(rasterizer_memory_globals.GPU_memory_pool_size) |
				((rasterizer_memory_globals.GPU_memory_pool_index<<RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS) & RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK) |
				FLAG(RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT);
			rasterizer_memory_globals.GPU_memory_pool_size+= block_size;
			rasterizer_memory_globals.GPU_cache_dirty= true;
			match_assert(THIS_FILE, 365, rasterizer_memory_globals.GPU_memory_pool_size<=rasterizer_memory_globals.GPU_memory_pool_size_max);
			break;
		default:
			match_unreachable(THIS_FILE, 369);
		}
	}

	return result;
}

long rasterizer_memory_allocate_vertex_buffer(
	long vertex_declaration_index,
	long vertex_stride,
	long vertex_count,
	long vertex_data_designator,
	long actual_vertex_offset_bytes)
{
	long vertex_buffer_index= NONE;
	rasterizer_vertex_buffer *vertex_buffer= NULL;
	void *data= rasterizer_memory_get(vertex_data_designator);

	match_assert(THIS_FILE, 388, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 389, rasterizer_memory_globals.vertex_buffer_index>=0 && rasterizer_memory_globals.vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);
	match_assert(THIS_FILE, 390, vertex_count>0);
	match_assert(THIS_FILE, 391, vertex_stride>0 && vertex_stride<=UNSIGNED_CHAR_MAX);
	match_assert(THIS_FILE, 392, vertex_stride==rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_get_declaration(vertex_declaration_index)));
	match_assert(THIS_FILE, 393, RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(vertex_data_designator));
	match_assert(THIS_FILE, 394, data);

	vertex_buffer_index= rasterizer_memory_globals.vertex_buffer_index;
	vertex_buffer= &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];
	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
	vertex_buffer->type= (byte)vertex_declaration_index;
	vertex_buffer->stride= (byte)vertex_stride;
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

void *rasterizer_memory_allocate_from_CPU_puddle(
	long element_count,
	long element_size)
{
	void *result= NULL;

	match_assert(THIS_FILE, 423, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 424, element_count>=0);
	match_assert(THIS_FILE, 425, element_size>0);
	match_assert(THIS_FILE, 428, element_count <= LONG_MAX/element_size && (element_count*element_size) + rasterizer_memory_globals.CPU_memory_puddle_size > rasterizer_memory_globals.CPU_memory_puddle_size);

	if (element_count*element_size + rasterizer_memory_globals.CPU_memory_puddle_size<=k_rasterizer_CPU_puddle_size_in_bytes)
	{
		result= &rasterizer_memory_globals.CPU_memory_puddle[rasterizer_memory_globals.CPU_memory_puddle_size];
		rasterizer_memory_globals.CPU_memory_puddle_size+= element_count*element_size;
	}

	return result;
}

void *rasterizer_memory_get(
	long designator)
{
	void *result= NULL;

	match_assert(THIS_FILE, 444, rasterizer_memory_globals.initialized);

	if (designator!=NONE)
	{
		long offset_in_bytes= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator);
		long pool_index= RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator);

		if (RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator))
		{
			match_assert(THIS_FILE, 455, false);
		}
		else
		{
			match_assert(THIS_FILE, 464, pool_index==0);
			match_assert(THIS_FILE, 465, offset_in_bytes>=0 && offset_in_bytes<rasterizer_memory_globals.CPU_memory_pool_size);

			result= &rasterizer_memory_globals.CPU_memory_pool[offset_in_bytes];
		}
	}

	return result;
}

rasterizer_vertex_buffer *rasterizer_memory_get_vertex_buffer(
	long vertex_buffer_index)
{
	match_assert(THIS_FILE, 476, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 477, vertex_buffer_index>=0 && vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);

	return &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];
}

void *rasterizer_memory_get_vertex_buffer_data(
	long vertex_buffer_index)
{
	rasterizer_vertex_buffer *vertex_buffer= NULL;

	match_assert(THIS_FILE, 487, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 488, vertex_buffer_index>=0 && vertex_buffer_index<k_rasterizer_vertex_buffer_pool_size);

	vertex_buffer= &rasterizer_memory_globals.vertex_buffers[vertex_buffer_index];

	return vertex_buffer->base_address;
}

void rasterizer_memory_flush_cache(
	void)
{
	if (rasterizer_memory_globals.GPU_cache_dirty)
	{
#ifdef _XBOX
		__asm wbinvd
#endif
		rasterizer_memory_globals.GPU_cache_dirty= false;
	}
}
