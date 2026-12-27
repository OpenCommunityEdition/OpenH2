/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_pool.h"
#include "physics/havok_startup_pool.h"

#include <new>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_startup_pool.cpp"

enum
{
	k_startup_pool_size = 0x15000
};

/* ---------- types */

class c_startup_pool :
	public c_havok_memory_pool
{
public:
	c_startup_pool();
	virtual ~c_startup_pool();

private:
	__declspec(align(16)) char m_startup_pool_buffer[k_startup_pool_size + sizeof(s_allocation)];

	friend bool is_startup_pool_memory_address(void *address, hkMemory *pool);
	friend void havok_compute_startup_pool_memory_in_use(s_startup_pool_memory_usage *startup_pool_memory_usage, hkMemory *pool);
};

/* ---------- public code */

long calculate_16byte_aligned_startup_pool_size()
{
	long const size = sizeof(c_startup_pool);

	return (size + 15) & ~15;
}

hkMemory *initialize_startup_pool(void *memory)
{
	match_assert(THIS_FILE, 52, static_cast<long>(reinterpret_cast<long>(memory)&0xFFFFFFF0)==reinterpret_cast<long>(memory));

	return new (memory) c_startup_pool();
}

inline c_startup_pool::c_startup_pool() :
	c_havok_memory_pool(m_startup_pool_buffer, k_startup_pool_size)
{
}

inline c_startup_pool::~c_startup_pool()
{
}

void dispose_startup_pool(hkMemory *startup_pool)
{
	match_assert(THIS_FILE, 60, startup_pool!=NULL);

	static_cast<c_startup_pool *>(startup_pool)->~c_startup_pool();
}

bool is_startup_pool_memory_address(void *address, hkMemory *pool)
{
	c_startup_pool *startup_pool = static_cast<c_startup_pool *>(pool);

	return IN_RANGE((long)address, (long)startup_pool->m_startup_pool_buffer, (long)startup_pool->m_startup_pool_buffer + k_startup_pool_size);
}

void havok_compute_startup_pool_memory_in_use(s_startup_pool_memory_usage *startup_pool_memory_usage, hkMemory *pool)
{
	match_assert(THIS_FILE, 80, startup_pool_memory_usage!=NULL);
	match_assert(THIS_FILE, 81, pool!=NULL);

	c_startup_pool *startup_pool = static_cast<c_startup_pool *>(pool);

	startup_pool_memory_usage->memory_total = calculate_16byte_aligned_startup_pool_size();
	startup_pool_memory_usage->allocation_count = startup_pool->m_current_allocation_count;
	startup_pool_memory_usage->memory_in_use = 0;
	for (long allocation_index = 0; allocation_index < startup_pool->m_current_allocation_count; allocation_index++)
	{
		startup_pool_memory_usage->memory_in_use += startup_pool->get_allocation(allocation_index)->count;
	}
	startup_pool_memory_usage->debug_memory_size = 0;
}
