/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\hashtable.cpp"

/* ---------- types */

struct s_hash_table_bucket
{
	void const *key;
	unsigned long hash;
	s_hash_table_bucket *next;
	byte user_data[0];
};

struct s_hash_table
{
	c_static_string<32> name;
	long number_of_buckets;
	long maximum_elements;
	unsigned int user_data_size;
	hash_table_hash_function hash_function;
	hash_table_compare_function compare_function;
	c_allocation_base *allocation;
	s_hash_table_bucket *free_list;
	s_hash_table_bucket *buckets[0];
};

/* ---------- prototypes */

s_hash_table_bucket *hash_table_find_internal(s_hash_table *table, void const *key_to_find);
static bool hash_table_valid_bucket_pointer(s_hash_table const *table, s_hash_table_bucket const *bucket);

/* ---------- globals */

static byte const k_hash_polynomial[] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };

#define k_hash_polynomial_count NUMBEROF(k_hash_polynomial)

/* ---------- public code */

s_hash_table *hash_table_new(char const *name, unsigned int user_data_size, long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function, char const *source_file, long source_line, c_allocation_base *allocation)
{
	s_hash_table *new_hash_table = NULL;
	long size_of_new_hash_table;

	match_assert(THIS_FILE, 65, sizeof(s_hash_table_bucket)+user_data_size >= user_data_size && maximum_elements <= ULONG_MAX/(sizeof(s_hash_table_bucket)+user_data_size) && number_of_buckets <= ULONG_MAX/sizeof(s_hash_table_bucket *) && maximum_elements*(sizeof(s_hash_table_bucket) + user_data_size) + sizeof(s_hash_table) >= sizeof(s_hash_table) && maximum_elements*(sizeof(s_hash_table_bucket) + user_data_size) + sizeof(s_hash_table) + number_of_buckets * sizeof(s_hash_table_bucket *) >= number_of_buckets * sizeof(s_hash_table_bucket *));

	size_of_new_hash_table = sizeof(s_hash_table) + number_of_buckets * sizeof(s_hash_table_bucket *) + maximum_elements * (user_data_size + sizeof(s_hash_table_bucket));
	new_hash_table = (s_hash_table *)allocation->ALLOCATE(size_of_new_hash_table, source_file, source_line, "hash_table", NULL, name);

	if (new_hash_table == NULL)
	{
		goto done;
	}

	new_hash_table->name.set(name);
	new_hash_table->number_of_buckets = number_of_buckets;
	new_hash_table->maximum_elements = maximum_elements;
	new_hash_table->hash_function = hash_function;
	new_hash_table->compare_function = compare_function;
	new_hash_table->allocation = allocation;
	new_hash_table->user_data_size = user_data_size;
	hash_table_reset(new_hash_table);

done:
	return new_hash_table;
}

#ifdef DEBUG
void hash_table_verify(s_hash_table *table)
{
	for (long bucket_index = 0; bucket_index < table->number_of_buckets; bucket_index++)
	{
		for (s_hash_table_bucket *current_bucket = table->buckets[bucket_index]; current_bucket != NULL; current_bucket = current_bucket->next)
		{
			match_assert(THIS_FILE, 103, hash_table_valid_bucket_pointer(table, current_bucket));
		}
	}

	for (s_hash_table_bucket *current_bucket = table->free_list; current_bucket != NULL; current_bucket = current_bucket->next)
	{
		match_assert(THIS_FILE, 109, hash_table_valid_bucket_pointer(table, current_bucket));
	}
}
#endif

void hash_table_dispose(s_hash_table *table, char const *source_file, long source_line)
{
	c_allocation_base *allocation = table->allocation;

	hash_table_verify(table);
	allocation->DEALLOCATE(table, source_file, source_line);
}

void hash_table_reset(s_hash_table *table)
{
	long size_of_buckets = table->number_of_buckets * sizeof(s_hash_table_bucket *);

	{
		unsigned int size_of_clear = table->maximum_elements * (table->user_data_size + sizeof(s_hash_table_bucket)) + table->number_of_buckets * sizeof(s_hash_table_bucket *);
		void *clear_location = table->buckets;

		csmemset(clear_location, 0, size_of_clear);
	}

	{
		s_hash_table_bucket *free_list_elements = (s_hash_table_bucket *)offset_pointer(table, sizeof(s_hash_table) + size_of_buckets);
		long free_list_count = table->maximum_elements;
		unsigned int bucket_size = table->user_data_size + sizeof(s_hash_table_bucket);

		table->free_list = NULL;

		for (long free_list_index = 0; free_list_index < free_list_count; free_list_index++)
		{
			s_hash_table_bucket *next_element_to_add = (s_hash_table_bucket *)offset_pointer(free_list_elements, free_list_index * bucket_size);

			match_assert(THIS_FILE, 170, hash_table_valid_bucket_pointer(table, next_element_to_add));

			next_element_to_add->next = table->free_list;
			table->free_list = next_element_to_add;
		}
	}

	hash_table_verify(table);
}

bool hash_table_add(s_hash_table *table, void const *key, void const *in_user_data)
{
	match_assert(THIS_FILE, 187, table != NULL);

	bool success = false;

	match_assert(THIS_FILE, 191, hash_table_find_internal(table, key) == NULL);

	if (table->free_list != NULL)
	{
		unsigned long new_element_hash_value = table->hash_function(key);
		unsigned long target_bucket_index = new_element_hash_value % table->number_of_buckets;
		s_hash_table_bucket *new_element = table->free_list;

		table->free_list = new_element->next;

		match_assert(THIS_FILE, 203, hash_table_valid_bucket_pointer(table, new_element));

		new_element->key = key;
		new_element->hash = new_element_hash_value;
		csmemcpy(new_element->user_data, in_user_data, table->user_data_size);

		s_hash_table_bucket *next_element_in_bucket = table->buckets[target_bucket_index];

		new_element->next = next_element_in_bucket;
		table->buckets[target_bucket_index] = new_element;

		success = true;
	}

	return success;
}

s_hash_table_bucket *hash_table_find_internal(s_hash_table *table, void const *key_to_find)
{
	match_assert(THIS_FILE, 225, table != NULL);

	s_hash_table_bucket *result = NULL;
	unsigned long search_hash_value = table->hash_function(key_to_find);
	unsigned long target_bucket_index = search_hash_value % table->number_of_buckets;

	for (s_hash_table_bucket *current_bucket = table->buckets[target_bucket_index]; current_bucket != NULL; current_bucket = current_bucket->next)
	{
		match_assert(THIS_FILE, 233, hash_table_valid_bucket_pointer(table, current_bucket));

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

	for (s_hash_table_bucket *current_bucket = table->buckets[target_bucket_index]; current_bucket != NULL; current_bucket = current_bucket->next)
	{
		match_assert(THIS_FILE, 259, hash_table_valid_bucket_pointer(table, current_bucket));

		if (table->compare_function(key, current_bucket->key))
		{
			match_assert(THIS_FILE, 263, hash_table_find_internal(table, key) == current_bucket);

			if (previous_bucket == NULL)
			{
				table->buckets[target_bucket_index] = current_bucket->next;
			}
			else
			{
				previous_bucket->next = current_bucket->next;
			}

			current_bucket->next = table->free_list;
			table->free_list = current_bucket;

			success = true;
			break;
		}

		previous_bucket = current_bucket;
	}

	return success;
}

void const *hash_table_find(s_hash_table *table, void const *key_to_find, void *out_user_data)
{
	match_assert(THIS_FILE, 295, table != NULL);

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

/* the name is a guess */
void hash_table_for_each(s_hash_table *table, void (*function)(void const *key, void *user_data))
{
	for (long bucket_index = 0; bucket_index < table->number_of_buckets; bucket_index++)
	{
		for (s_hash_table_bucket *current_bucket = table->buckets[bucket_index]; current_bucket != NULL; current_bucket = current_bucket->next)
		{
			function(current_bucket->key, current_bucket->user_data);
		}
	}
}

unsigned long string_hash_table_hash_function(void const *string)
{
	c_hash hash;
	unsigned long result = 0;

	for (char const *current = (char const *)string; *current; current++)
	{
		hash.add_byte(*current);
	}

	result = hash.get_hash();

	return result;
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
	match_assert(THIS_FILE, 398, (m_polynomial_index >= 0) && (m_polynomial_index < k_hash_polynomial_count));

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
		unsigned int bucket_size = table->user_data_size + sizeof(s_hash_table_bucket);
		long size_of_buckets = table->number_of_buckets * sizeof(s_hash_table_bucket *);
		s_hash_table_bucket const *first_bucket = (s_hash_table_bucket const *)((byte const *)table->buckets + size_of_buckets);
		s_hash_table_bucket const *last_bucket = (s_hash_table_bucket const *)offset_pointer(first_bucket, (table->maximum_elements - 1) * bucket_size);

		valid = bucket >= first_bucket && bucket <= last_bucket;
		valid = valid && ((byte const *)bucket - (byte const *)first_bucket) % bucket_size == 0;
	}

	if (!valid)
	{
		bool bp_here = false;
	}

	return valid;
}
