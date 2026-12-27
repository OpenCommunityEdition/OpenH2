#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_memory.cpp"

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
	byte unknown4[0xC];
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

void *rasterizer_memory_get(
	long designator)
{
	void *result= NULL;

	match_assert(THIS_FILE, 141, rasterizer_memory_globals.initialized);

	if (designator!=NONE)
	{
		long offset_in_bytes= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator);
		long pool_index= RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator);

		if (RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator))
		{
			match_assert(THIS_FILE, 153, false);
		}
		else
		{
			match_assert(THIS_FILE, 158, pool_index==0);
			match_assert(THIS_FILE, 159, offset_in_bytes>=0 && offset_in_bytes<rasterizer_memory_globals.CPU_memory_pool_size);

			result= &rasterizer_memory_globals.CPU_memory_pool[offset_in_bytes];
		}
	}

	return result;
}

void rasterizer_memory_flush_cache(void)
{
}
