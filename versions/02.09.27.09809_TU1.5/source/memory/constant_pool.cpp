/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "memory/constant_pool.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/memory_pool.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\constant_pool.cpp"

enum
{
	MAXIMUM_CONSTANT_SIZE = 32768
};

/* ---------- types */

struct s_constant_pool_element : public s_datum_header
{
	void *constant;
};

struct s_constant_pool
{
	char name[32];
	constant_pool_size_function size_function;
	constant_pool_hash_function hash_function;
	constant_pool_simplify_function simplify_function;
	constant_pool_compare_function compare_function;
	constant_pool_copy_function copy_function;
	c_allocation_base *allocation;
	c_hash_table<long, void> hash_table;
	s_data_array *data;
	s_memory_pool *memory_pool;
};

/* ---------- public code */

s_constant_pool *constant_pool_new(char const *name, long max_items, long max_size, constant_pool_size_function size_function, constant_pool_hash_function hash_function, constant_pool_simplify_function simplify_function, constant_pool_compare_function compare_function, constant_pool_copy_function copy_function, c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 51, size_function != NULL);

	if (allocation == NULL)
	{
		allocation = g_normal_allocation;
	}

	s_constant_pool *pool = (s_constant_pool *)allocation->ALLOCATE(sizeof(s_constant_pool), THIS_FILE, 59, "constant pool", "", "");

	if (pool != NULL)
	{
		csmemset(pool, 0, sizeof(s_constant_pool));
		csstrnzcpy(pool->name, name, sizeof(pool->name));
		pool->size_function = size_function;
		pool->hash_function = hash_function;
		pool->simplify_function = simplify_function;
		pool->compare_function = compare_function;
		pool->copy_function = copy_function;
		pool->allocation = allocation;

		pool->hash_table.create(name, max_items * 2, max_items, hash_function, compare_function, THIS_FILE, 77, allocation);

		pool->data = data_new(name, max_items, sizeof(s_constant_pool_element), 0, THIS_FILE, 79, allocation);

		if (pool->data != NULL)
		{
			data_make_valid(pool->data);
		}

		pool->memory_pool = memory_pool_new("constant pool", max_size, allocation);

		if (pool->memory_pool != NULL)
		{
			memory_pool_toggle_reference_tracking(pool->memory_pool, false);
		}

		if (pool->data == NULL || !pool->hash_table.created() || pool->memory_pool == NULL)
		{
			constant_pool_dispose(pool);
			pool = NULL;
		}
	}

	return pool;
}

long constant_pool_size(s_constant_pool *pool, void const *data)
{
	match_assert(THIS_FILE, 106, pool->size_function);

	long size = pool->size_function(data);

	return size;
}

void constant_pool_simplify(s_constant_pool *pool, void *data)
{
	if (pool->simplify_function != NULL)
	{
		pool->simplify_function(data);
	}
}

unsigned long constant_pool_hash(s_constant_pool *pool, void *data)
{
	unsigned long hash = 0;

	if (pool->hash_function != NULL)
	{
		hash = pool->hash_function(data);
	}
	else
	{
		long size = constant_pool_size(pool, data);
		unsigned long hash_polynomial[] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };
		unsigned long const prime_count = NUMBEROF(hash_polynomial);
		long byte_index;

		for (byte_index = 0; byte_index < size; byte_index++)
		{
			unsigned long prime_index = byte_index % prime_count;
			unsigned long value = ((byte const *)data)[byte_index];

			hash += value * hash_polynomial[prime_index];
		}
	}

	return hash;
}

bool constant_pool_compare(s_constant_pool *pool, void const *data1, void const *data2)
{
	bool is_equal = false;

	if (pool->compare_function != NULL)
	{
		is_equal = pool->compare_function(data1, data2);
	}
	else
	{
		long size1 = constant_pool_size(pool, data1);
		long size2 = constant_pool_size(pool, data2);

		if (size1 == size2)
		{
			is_equal = csmemcmp(data1, data2, size1) == 0;
		}
	}

	return is_equal;
}

void constant_pool_copy(s_constant_pool *pool, void const *src, void *dst)
{
	if (pool->copy_function != NULL)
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
	if (pool != NULL)
	{
		c_allocation_base *allocation = pool->allocation;

		constant_pool_reset(pool);

		if (pool->hash_table.created())
		{
			pool->hash_table.dispose(THIS_FILE, 200);
		}

		if (pool->data != NULL)
		{
			data_dispose(pool->data, THIS_FILE, 205);
			pool->data = NULL;
		}

		if (pool->memory_pool != NULL)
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
	data_delete_all(pool->data);
}

void const *constant_pool_find(s_constant_pool *pool, void const *key)
{
	byte buffer[MAXIMUM_CONSTANT_SIZE];

	match_assert(THIS_FILE, 249, pool->size_function(key) < sizeof(buffer));

	constant_pool_copy(pool, key, buffer);
	constant_pool_simplify(pool, buffer);

	void const *result = pool->hash_table.find(buffer, NULL);

	return result;
}

void const *constant_pool_add(s_constant_pool *pool, void const *data)
{
	void const *result = constant_pool_find(pool, data);

	if (result != NULL)
	{
		/* the pool already has this constant */
	}
	else
	{
		long index = datum_new(pool->data);

		if (index != NONE)
		{
			bool success = false;
			long size = constant_pool_size(pool, data);
			s_constant_pool_element *element = DATUM_GET(pool->data, index, s_constant_pool_element);

			if (memory_pool_block_allocate(pool->memory_pool, &element->constant, size))
			{
				constant_pool_copy(pool, data, element->constant);
				constant_pool_simplify(pool, element->constant);
				success = pool->hash_table.add(element->constant, &index);
			}

			if (success)
			{
				result = element->constant;
			}
			else if (!success)
			{
				if (element->constant != NULL)
				{
					memory_pool_block_free(pool->memory_pool, &element->constant);
				}

				datum_delete(pool->data, index);
			}
		}
	}

	return result;
}

long constant_pool_string_size_function(void const *data)
{
	char const *string = (char const *)data;
	long length = strlen_debug(string) + 1;

	match_assert(THIS_FILE, 311, strlen("") == 0);

	return length;
}
