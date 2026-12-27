#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_state_allocation.h"
#include "memory/constant_pool.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/memory_pool.h"

extern c_normal_allocation *g_normal_allocation;
extern "C" int memcmp(void const *s1, void const *s2, size_t size);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\constant_pool.cpp"

enum
{
	CONSTANT_POOL_NAME_LENGTH = 32,
	MAXIMUM_CONSTANT_SIZE = 32768
};

/* ---------- structures */

struct s_constant_pool_item
{
	s_datum_header header;
	long constant_offset;
};

struct s_constant_pool
{
	char name[CONSTANT_POOL_NAME_LENGTH];
	constant_pool_size_function size_function;
	constant_pool_hash_function hash_function;
	constant_pool_simplify_function simplify_function;
	constant_pool_compare_function compare_function;
	constant_pool_copy_function copy_function;
	c_allocation_base *allocation;
	c_hash_table<long, void> hash_table;
	s_data_array *items;
	s_memory_pool *memory_pool;
};

/* ---------- public code */

s_constant_pool *constant_pool_new(char const *name, long max_items, long max_size, constant_pool_size_function size_function, constant_pool_hash_function hash_function, constant_pool_simplify_function simplify_function, constant_pool_compare_function compare_function, constant_pool_copy_function copy_function, c_allocation_base *allocation)
{
	s_constant_pool *pool;

	match_assert(THIS_FILE, 51, size_function != NULL);

	if (!allocation)
	{
		allocation = g_normal_allocation;
	}

	pool = (s_constant_pool *)allocation->allocate(sizeof(s_constant_pool), THIS_FILE, 59, "constant pool", "", "");

	if (pool)
	{
		csmemset(pool, 0, sizeof(s_constant_pool));
		csstrnzcpy(pool->name, name, sizeof(pool->name));
		pool->size_function = size_function;
		pool->hash_function = hash_function;
		pool->simplify_function = simplify_function;
		pool->compare_function = compare_function;
		pool->copy_function = copy_function;
		if (allocation != g_gamestate_allocation)
		{
			pool->allocation = allocation;
		}
		pool->hash_table.create(name, 2 * max_items, max_items, hash_function, compare_function, THIS_FILE, 77, allocation);
		pool->items = data_new(name, max_items, sizeof(s_constant_pool_item), 0, THIS_FILE, 79, allocation);

		if (pool->items)
		{
			data_make_valid(pool->items);
		}

		pool->memory_pool = memory_pool_new("constant pool", max_size, allocation);

		if (pool->memory_pool)
		{
			memory_pool_toggle_reference_tracking(pool->memory_pool, false);
		}

		if (!pool->items || !pool->hash_table.created() || !pool->memory_pool)
		{
			constant_pool_dispose(pool);
			pool = NULL;
		}
	}

	return pool;
}

long constant_pool_size(s_constant_pool *pool, void const *data)
{
	long size;

	match_assert(THIS_FILE, 106, pool->size_function);

	size = pool->size_function(data);

	return size;
}

void constant_pool_simplify(s_constant_pool *pool, void *data)
{
	if (pool->simplify_function)
	{
		pool->simplify_function(data);
	}
}

unsigned long constant_pool_hash(s_constant_pool *pool, void *data)
{
	unsigned long hash = 0;

	if (pool->hash_function)
	{
		hash = pool->hash_function(data);
	}
	else
	{
		long size = constant_pool_size(pool, data);
		long hash_polynomial[] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };

		unsigned long hash_polynomial_count = NUMBEROF(hash_polynomial);

		for (long byte_index = 0; byte_index < size; byte_index++)
		{
			long polynomial_index = byte_index % hash_polynomial_count;
			long value = ((byte const *)data)[byte_index];

			hash += value * hash_polynomial[polynomial_index];
		}
	}

	return hash;
}

bool constant_pool_compare(s_constant_pool *pool, void const *data1, void const *data2)
{
	bool result = false;

	if (pool->compare_function)
	{
		result = pool->compare_function(data1, data2);
	}
	else
	{
		long size1 = constant_pool_size(pool, data1);
		long size2 = constant_pool_size(pool, data2);

		if (size1 == size2)
		{
			result = memcmp(data1, data2, size1) == 0;
		}
	}

	return result;
}

void constant_pool_copy(s_constant_pool *pool, void const *src, void *dst)
{
	if (pool->copy_function)
	{
		pool->copy_function(src, dst);
	}
	else
	{
		long size = constant_pool_size(pool, src);

		csmemcpy(dst, src, size);
	}
}

long constant_pool_item_count(s_constant_pool *pool)
{
	match_assert(THIS_FILE, 193, pool);

	return pool->items->actual_count;
}

size_t constant_pool_used_size(s_constant_pool *pool)
{
	match_assert(THIS_FILE, 200, pool);

	return memory_pool_get_used_size(pool->memory_pool);
}

void constant_pool_dispose(s_constant_pool *pool)
{
	if (pool)
	{
		c_allocation_base *allocation = pool->allocation;

		constant_pool_reset(pool);

		if (pool->hash_table.created())
		{
			pool->hash_table.dispose(THIS_FILE, 215);
		}

		if (pool->items)
		{
			data_dispose(pool->items, THIS_FILE, 220);
			pool->items = NULL;
		}

		if (pool->memory_pool)
		{
			memory_pool_dispose(pool->memory_pool);
			pool->memory_pool = NULL;
		}

		if (allocation)
		{
			allocation->deallocate(pool, THIS_FILE, 233);
		}
	}
}

void constant_pool_reset(s_constant_pool *pool)
{
	pool->hash_table.reset();
	memory_pool_clear(pool->memory_pool);
	data_delete_all(pool->items);
}

void const *constant_pool_find(s_constant_pool *pool, void const *key)
{
	byte buffer[MAXIMUM_CONSTANT_SIZE];
	void const *result;

	match_assert(THIS_FILE, 266, pool->size_function(key) < sizeof(buffer));

	constant_pool_copy(pool, key, buffer);
	constant_pool_simplify(pool, buffer);

	result = pool->hash_table.find(buffer, NULL);

	return result;
}

void const *constant_pool_add(s_constant_pool *pool, void const *data)
{
	void const *result = constant_pool_find(pool, data);

	if (result)
	{
		/* it is there already */
	}
	else
	{
		long index = datum_new(pool->items);

		if (index != NONE)
		{
			bool success = false;
			long size = constant_pool_size(pool, data);
			s_constant_pool_item *item = (s_constant_pool_item *)datum_get(pool->items, index);

			if (memory_pool_block_allocate(pool->memory_pool, &item->constant_offset, size))
			{
				constant_pool_copy(pool, data, memory_pool_block_address(pool->memory_pool, item->constant_offset));
				constant_pool_simplify(pool, memory_pool_block_address(pool->memory_pool, item->constant_offset));

				success = pool->hash_table.add(memory_pool_block_address(pool->memory_pool, item->constant_offset), &index);
			}

			if (success)
			{
				result = memory_pool_block_address(pool->memory_pool, item->constant_offset);
			}
			else if (!success)
			{
				if (memory_pool_block_address(pool->memory_pool, item->constant_offset))
				{
					memory_pool_block_free(pool->memory_pool, &item->constant_offset);
				}

				datum_delete(pool->items, index);
			}
		}
	}

	return result;
}

long constant_pool_string_size_function(void const *data)
{
	char const *string = (char const *)data;
	return (long)strlen_debug(string) + 1;
}
