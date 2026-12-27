#define CSERIES_ASSERT_ACTION_LOOP
#include "memory/hashtable.h"
#include "saved_games/game_state_allocation.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\hashtable.cpp"
#define ULONG_MAX 0xffffffffUL

/* ---------- types */

struct s_hash_table_bucket
{
	void const *key;
	unsigned long hash;
	long next_ofs;
	byte user_data[0];
};

struct s_hash_table
{
	char name[32];
	long number_of_buckets;
	long maximum_elements;
	size_t user_data_size;
	hash_table_hash_function hash_function;
	hash_table_compare_function compare_function;
	c_allocation_base *allocation;
	long free_list_ofs;
	long buckets[1];
};

static_assert(sizeof(s_hash_table) == 0x50, "s_hash_table");
static_assert(sizeof(s_hash_table_bucket) == 0x10, "s_hash_table_bucket");

/* ---------- prototypes */

s_hash_table_bucket *hash_table_find_internal(s_hash_table *table, void const *key_to_find);
static bool hash_table_valid_bucket_pointer(s_hash_table const *table, s_hash_table_bucket const *bucket);

/* ---------- globals */

static byte const k_hash_polynomial[] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };

#define k_hash_polynomial_count (sizeof(k_hash_polynomial) / sizeof(*k_hash_polynomial))

static inline s_hash_table_bucket *bucket_from_offset(s_hash_table *table, long offset)
{
	return offset ? (s_hash_table_bucket *)((byte *)table + offset) : NULL;
}

// List insertion initializes the head pointer before checking its offset.
// A conditional expression here changes the generated code for hash_table_add.
static inline s_hash_table_bucket *bucket_list_head(s_hash_table *table, long offset)
{
	s_hash_table_bucket *bucket = NULL;

	if (offset)
	{
		bucket = (s_hash_table_bucket *)((byte *)table + offset);
	}

	return bucket;
}

static inline long bucket_offset(s_hash_table *table, s_hash_table_bucket *bucket)
{
	size_t offset = (size_t)bucket - (size_t)table;

	if (!bucket)
	{
		offset = 0;
	}

	return (long)offset;
}

static inline __int64 bucket_copy_offset(s_hash_table *table, long offset)
{
	if (!offset || !bucket_from_offset(table, offset))
	{
		return 0;
	}

	return offset;
}

/* ---------- public code */

s_hash_table *hash_table_new(char const *name, size_t user_data_size, long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function, char const *source_file, long source_line, c_allocation_base *allocation)
{
	s_hash_table *new_hash_table = NULL;
	unsigned int size_of_new_hash_table;

	match_assert(THIS_FILE, 79, sizeof(s_hash_table_bucket)+user_data_size >= user_data_size && maximum_elements <= ULONG_MAX/(sizeof(s_hash_table_bucket)+user_data_size) && number_of_buckets <= ULONG_MAX/sizeof(long) && maximum_elements*(sizeof(s_hash_table_bucket) + user_data_size) + sizeof(s_hash_table) >= sizeof(s_hash_table) && maximum_elements*(sizeof(s_hash_table_bucket) + user_data_size) + sizeof(s_hash_table) + number_of_buckets * sizeof(long) >= number_of_buckets * sizeof(long));

	size_of_new_hash_table = sizeof(s_hash_table) + number_of_buckets * sizeof(long) + maximum_elements * (user_data_size + sizeof(s_hash_table_bucket));
	new_hash_table = (s_hash_table *)allocation->allocate(size_of_new_hash_table, source_file, source_line, "hash_table", NULL, name);

	if (new_hash_table == NULL)
	{
		goto done;
	}

	csmemset(new_hash_table, 0, sizeof(*new_hash_table));
	csstrnzcpy(new_hash_table->name, name, sizeof(new_hash_table->name));
	new_hash_table->number_of_buckets = number_of_buckets;
	new_hash_table->maximum_elements = maximum_elements;
	new_hash_table->hash_function = hash_function;
	new_hash_table->compare_function = compare_function;
	if (allocation != g_gamestate_allocation)
	{
		new_hash_table->allocation = allocation;
	}
	new_hash_table->user_data_size = user_data_size;
	hash_table_reset(new_hash_table);

done:
	return new_hash_table;
}

void hash_table_verify(s_hash_table *table)
{
	for (long bucket_index = 0; bucket_index < table->number_of_buckets; bucket_index++)
	{
		for (s_hash_table_bucket *current_bucket = bucket_from_offset(table, table->buckets[bucket_index]); current_bucket != NULL; current_bucket = bucket_from_offset(table, current_bucket->next_ofs))
		{
			match_assert(THIS_FILE, 118, hash_table_valid_bucket_pointer(table, current_bucket));
		}
	}

	for (s_hash_table_bucket *current_bucket = bucket_from_offset(table, table->free_list_ofs); current_bucket != NULL; current_bucket = bucket_from_offset(table, current_bucket->next_ofs))
	{
		match_assert(THIS_FILE, 124, hash_table_valid_bucket_pointer(table, current_bucket));
	}
}

void hash_table_dispose(s_hash_table *table, char const *source_file, long source_line)
{
	if (table)
	{
		c_allocation_base *allocation = table->allocation;

		hash_table_verify(table);
		if (allocation)
		{
			allocation->deallocate(table, source_file, source_line);
		}
	}
}

void hash_table_reset(s_hash_table *table)
{
	long size_of_buckets = table->number_of_buckets * sizeof(long);

	{
		unsigned int size_of_clear = table->maximum_elements * (table->user_data_size + sizeof(s_hash_table_bucket)) + table->number_of_buckets * sizeof(long);
		void *clear_location = table + 1;

		csmemset(clear_location, 0, size_of_clear);
	}

	{
		s_hash_table_bucket *free_list_elements = (s_hash_table_bucket *)((byte *)(table + 1) + size_of_buckets);
		__int64 free_list_count = table->maximum_elements;
		size_t bucket_size = table->user_data_size + sizeof(s_hash_table_bucket);

		table->buckets[0] = 0;
		table->free_list_ofs = 0;

		for (__int64 free_list_index = 0; free_list_index < free_list_count; free_list_index++)
		{
			s_hash_table_bucket *next_element_to_add = (s_hash_table_bucket *)((byte *)free_list_elements + free_list_index * bucket_size);

			match_assert(THIS_FILE, 194, hash_table_valid_bucket_pointer(table, next_element_to_add));

			next_element_to_add->next_ofs = (long)bucket_copy_offset(table, table->free_list_ofs);
			table->free_list_ofs = bucket_offset(table, next_element_to_add);
		}
	}

	hash_table_verify(table);
}

bool hash_table_add(s_hash_table *table, void const *key, void const *in_user_data)
{
	match_assert(THIS_FILE, 211, table != NULL);

	bool success = false;

	match_assert(THIS_FILE, 215, hash_table_find_internal(table, key) == NULL);

	if (bucket_list_head(table, table->free_list_ofs) != NULL)
	{
		unsigned long new_element_hash_value = table->hash_function(key);
		unsigned long target_bucket_index = new_element_hash_value % table->number_of_buckets;
		s_hash_table_bucket *new_element = bucket_list_head(table, table->free_list_ofs);

		table->free_list_ofs = (long)bucket_copy_offset(table, new_element->next_ofs);

		match_assert(THIS_FILE, 227, hash_table_valid_bucket_pointer(table, new_element));

		new_element->key = key;
		new_element->hash = new_element_hash_value;
		csmemcpy(new_element->user_data, in_user_data, table->user_data_size);

		s_hash_table_bucket *next_element_in_bucket = bucket_list_head(table, table->buckets[target_bucket_index]);

		new_element->next_ofs = bucket_offset(table, next_element_in_bucket);
		table->buckets[target_bucket_index] = bucket_offset(table, new_element);

		success = true;
	}

	return success;
}

s_hash_table_bucket *hash_table_find_internal(s_hash_table *table, void const *key_to_find)
{
	match_assert(THIS_FILE, 249, table != NULL);

	s_hash_table_bucket *result = NULL;
	unsigned long search_hash_value = table->hash_function(key_to_find);
	unsigned long target_bucket_index = search_hash_value % table->number_of_buckets;

	for (s_hash_table_bucket *current_bucket = bucket_from_offset(table, table->buckets[target_bucket_index]); current_bucket != NULL; current_bucket = bucket_from_offset(table, current_bucket->next_ofs))
	{
		match_assert(THIS_FILE, 257, hash_table_valid_bucket_pointer(table, current_bucket));

		if (search_hash_value == current_bucket->hash && table->compare_function(key_to_find, current_bucket->key))
		{
			result = current_bucket;
			break;
		}
	}

	return result;
}

bool hash_table_remove(s_hash_table *table, void const *key)
{
	bool success = false;
	unsigned long new_element_hash_value = table->hash_function(key);
	unsigned long target_bucket_index = new_element_hash_value % table->number_of_buckets;
	s_hash_table_bucket *previous_bucket = NULL;

	for (s_hash_table_bucket *current_bucket = bucket_from_offset(table, table->buckets[target_bucket_index]); current_bucket != NULL; current_bucket = bucket_from_offset(table, current_bucket->next_ofs))
	{
		match_assert(THIS_FILE, 283, hash_table_valid_bucket_pointer(table, current_bucket));

		if (table->compare_function(key, current_bucket->key))
		{
			match_assert(THIS_FILE, 287, hash_table_find_internal(table, key) == current_bucket);

			if (previous_bucket == NULL)
			{
				table->buckets[target_bucket_index] = (long)bucket_copy_offset(table, current_bucket->next_ofs);
			}
			else
			{
				previous_bucket->next_ofs = (long)bucket_copy_offset(table, current_bucket->next_ofs);
			}

			current_bucket->next_ofs = (long)bucket_copy_offset(table, table->free_list_ofs);
			table->free_list_ofs = bucket_offset(table, current_bucket);

			success = true;
			break;
		}

		previous_bucket = current_bucket;
	}

	return success;
}

void const *hash_table_find(s_hash_table *table, void const *key_to_find, void *out_user_data)
{
	match_assert(THIS_FILE, 319, table != NULL);

	void const *result = NULL;
	s_hash_table_bucket *bucket = hash_table_find_internal(table, key_to_find);

	if (bucket != NULL)
	{
		if (out_user_data != NULL)
		{
			csmemcpy(out_user_data, bucket->user_data, table->user_data_size);
		}

		result = bucket->key;
	}

	return result;
}

bool hash_table_set_data(s_hash_table *table, void const *key, void const *in_user_data)
{
	s_hash_table_bucket *bucket = hash_table_find_internal(table, key);
	bool success = false;

	if (bucket != NULL)
	{
		csmemcpy(bucket->user_data, in_user_data, table->user_data_size);
		success = true;
	}

	return success;
}

void hash_table_set_functions(s_hash_table *table, hash_table_hash_function hash_function, hash_table_compare_function compare_function)
{
	table->hash_function = hash_function;
	table->compare_function = compare_function;
}

void hash_table_for_each(s_hash_table *table, void (*function)(void const *key, void *user_data))
{
	for (long bucket_index = 0; bucket_index < table->number_of_buckets; bucket_index++)
	{
		for (s_hash_table_bucket *current_bucket = bucket_from_offset(table, table->buckets[bucket_index]); current_bucket != NULL; current_bucket = bucket_from_offset(table, current_bucket->next_ofs))
		{
			function(current_bucket->key, current_bucket->user_data);
		}
	}
}

bool string_hash_table_compare_function(void const *string1, void const *string2)
{
	bool result = strcmp_debug((char const *)string1, (char const *)string2) == 0;

	return result;
}

c_hash::c_hash()
{
	m_hash = 0;
	m_polynomial_index = 0;
}

c_hash::~c_hash()
{
}

unsigned long c_hash::add_byte(byte value)
{
	match_assert(THIS_FILE, 417, (m_polynomial_index >= 0) && (m_polynomial_index < k_hash_polynomial_count));

	unsigned long key = value;
	unsigned long hash_polynomial = k_hash_polynomial[m_polynomial_index];

	m_polynomial_index++;

	if (m_polynomial_index == k_hash_polynomial_count)
	{
		m_polynomial_index = 0;
	}

	m_hash += key * hash_polynomial;

	return m_hash;
}

unsigned long c_hash::add_data_range(void const *data, long count)
{
	byte const *bytes = (byte const *)data;

	for (long index = 0; index < count; index++)
	{
		add_byte(bytes[index]);
	}

	return m_hash;
}

unsigned long c_hash::get_hash() const
{
	return m_hash;
}

/* ---------- private code */

static bool hash_table_valid_bucket_pointer(s_hash_table const *table, s_hash_table_bucket const *bucket)
{
	bool valid = true;

	if (bucket != NULL)
	{
		size_t bucket_size = table->user_data_size + sizeof(s_hash_table_bucket);
		long size_of_buckets = table->number_of_buckets * sizeof(long);
		s_hash_table_bucket const *first_bucket = (s_hash_table_bucket const *)((byte const *)(table + 1) + size_of_buckets);
		s_hash_table_bucket const *last_bucket = (s_hash_table_bucket const *)((byte const *)first_bucket + (table->maximum_elements - 1) * bucket_size);

		valid = bucket >= first_bucket && bucket <= last_bucket;
		valid = valid && ((byte const *)bucket - (byte const *)first_bucket) % bucket_size == 0;
	}

	return valid;
}
