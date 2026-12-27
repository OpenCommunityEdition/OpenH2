/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "memory/constant_pool.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/memory_pool.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\constant_pool.cpp"

enum
{
	CONSTANT_POOL_NAME_LENGTH = 32,
	MAXIMUM_CONSTANT_SIZE = 32768
};

/* ---------- structures */

struct s_constant_pool_item
{
	s_datum_header header;
	void *constant;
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

	pool = (s_constant_pool *)allocation->ALLOCATE(sizeof(s_constant_pool), THIS_FILE, 59, "constant pool", "", "");

	if (pool)
	{
		csmemset(pool, 0, sizeof(s_constant_pool));
		csstrnzcpy(pool->name, name, sizeof(pool->name));
		pool->size_function = size_function;
		pool->hash_function = hash_function;
		pool->simplify_function = simplify_function;
		pool->compare_function = compare_function;
		pool->copy_function = copy_function;
		pool->allocation = allocation;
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

		long hash_polynomial_count = NUMBEROF(hash_polynomial);

		for (long byte_index = 0; byte_index < size; byte_index++)
		{
			long polynomial_index = byte_index % NUMBEROF(hash_polynomial);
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
			result = csmemcmp(data1, data2, size1) == 0;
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

void constant_pool_dispose(s_constant_pool *pool)
{
	if (pool)
	{
		c_allocation_base *allocation = pool->allocation;

		constant_pool_reset(pool);

		if (pool->hash_table.created())
		{
			pool->hash_table.dispose(THIS_FILE, 200);
		}

		if (pool->items)
		{
			data_dispose(pool->items, THIS_FILE, 205);
			pool->items = NULL;
		}

		if (pool->memory_pool)
		{
			memory_pool_dispose(pool->memory_pool);
			pool->memory_pool = NULL;
		}

		allocation->DEALLOCATE(pool, THIS_FILE, 216);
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

	match_assert(THIS_FILE, 249, pool->size_function(key) < sizeof(buffer));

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
			s_constant_pool_item *item = DATUM_GET(pool->items, index, s_constant_pool_item);

			if (memory_pool_block_allocate(pool->memory_pool, &item->constant, size))
			{
				constant_pool_copy(pool, data, item->constant);
				constant_pool_simplify(pool, item->constant);

				success = pool->hash_table.add(item->constant, &index);
			}

			if (success)
			{
				result = item->constant;
			}
			else if (!success)
			{
				if (item->constant)
				{
					memory_pool_block_free(pool->memory_pool, &item->constant);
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
	long size = strlen(string) + 1;

	match_assert(THIS_FILE, 311, strlen("") == 0);

	return size;
}
