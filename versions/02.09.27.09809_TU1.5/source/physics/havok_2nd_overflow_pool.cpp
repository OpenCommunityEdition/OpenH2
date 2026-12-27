/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_2nd_overflow_pool.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_pool.h"

#include <new>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_2nd_overflow_pool.cpp"

/* ---------- types */

class c_2nd_overflow_pool :
	public c_havok_memory_pool
{
public:
	c_2nd_overflow_pool(char *buffer, long buffer_count);
	virtual ~c_2nd_overflow_pool();

	friend bool is_2nd_overflow_pool_memory_address(void *address, hkMemory *pool);
	friend void havok_compute_2nd_overflow_pool_memory_in_use(s_2nd_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
	friend e_havok_memory_condition_type havok_get_2nd_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
};

/* ---------- public code */

long calculate_16byte_aligned_2nd_overflow_pool_size()
{
	long const size = sizeof(c_2nd_overflow_pool);

	return (size + 15) & ~15;
}

hkMemory *initialize_2nd_overflow_pool(void *memory, char *buffer, long buffer_count)
{
	return new (memory) c_2nd_overflow_pool(buffer, buffer_count);
}

inline c_2nd_overflow_pool::c_2nd_overflow_pool(char *buffer, long buffer_count) :
	c_havok_memory_pool(buffer, buffer_count)
{
}

inline c_2nd_overflow_pool::~c_2nd_overflow_pool()
{
}

void dispose_2nd_overflow_pool(hkMemory *overflow_pool)
{
	static_cast<c_2nd_overflow_pool *>(overflow_pool)->~c_2nd_overflow_pool();
}

bool is_2nd_overflow_pool_memory_address(void *address, hkMemory *pool)
{
	c_2nd_overflow_pool *overflow_pool = static_cast<c_2nd_overflow_pool *>(pool);

	return IN_RANGE((long)address, (long)overflow_pool->m_buffer, (long)overflow_pool->m_buffer + overflow_pool->m_buffer_count);
}

void havok_compute_2nd_overflow_pool_memory_in_use(s_2nd_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool)
{
	match_assert(THIS_FILE, 78, overflow_pool_memory_usage!=NULL);

	if (pool)
	{
		c_2nd_overflow_pool *overflow_pool = static_cast<c_2nd_overflow_pool *>(pool);

		overflow_pool_memory_usage->memory_total = calculate_16byte_aligned_2nd_overflow_pool_size();
		overflow_pool_memory_usage->allocation_count = overflow_pool->m_current_allocation_count;
		overflow_pool_memory_usage->memory_in_use = 0;
		for (long allocation_index = 0; allocation_index < overflow_pool->m_current_allocation_count; allocation_index++)
		{
			overflow_pool_memory_usage->memory_in_use += overflow_pool->get_allocation(allocation_index)->count;
		}
		overflow_pool_memory_usage->debug_memory_size = 0;
	}
	else
	{
		csmemset(overflow_pool_memory_usage, 0, sizeof(*overflow_pool_memory_usage));
	}
}

e_havok_memory_condition_type havok_get_2nd_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step)
{
	e_havok_memory_condition_type havok_memory_condition_type = _havok_memory_condition_type_green;

	if (pool)
	{
		c_2nd_overflow_pool *overflow_pool = static_cast<c_2nd_overflow_pool *>(pool);

		if (overflow_pool->m_current_allocation_count > 0)
		{
			havok_memory_condition_type = _havok_memory_condition_type_red;
		}
	}

	return havok_memory_condition_type;
}

unsigned long havok_get_2nd_overflow_pool_memory_usage(hkMemory *pool)
{
	unsigned long memory_usage = 0;

	if (pool)
	{
		c_havok_memory_pool *overflow_pool = static_cast<c_havok_memory_pool *>(pool);

		memory_usage = overflow_pool->get_total_bytes_allocated();
	}

	return memory_usage;
}
