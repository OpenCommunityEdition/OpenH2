/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/hashtable.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\hashtable.cpp"

/* ---------- types */

struct s_hash_table_bucket
{
	void const *key;
	unsigned long hash;
	unsigned long user_data;
	s_hash_table_bucket *next;
};

struct s_hash_table
{
	long number_of_buckets;
	long maximum_elements;
	hash_table_hash_function hash_function;
	hash_table_compare_function compare_function;
	s_hash_table_bucket *free_list;
	s_hash_table_bucket *buckets[0];
};

/* ---------- globals */

static long const k_hash_polynomial[] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };

/* ---------- public code */

s_hash_table *hash_table_new(long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function)
{
	long size_of_new_hash_table = sizeof(s_hash_table) + number_of_buckets * sizeof(s_hash_table_bucket *) + maximum_elements * sizeof(s_hash_table_bucket);
	s_hash_table *new_hash_table = (s_hash_table *)debug_malloc(size_of_new_hash_table, 0, THIS_FILE, 45, "hash_table", NULL, NULL);

	if (new_hash_table != NULL)
	{
		new_hash_table->number_of_buckets = number_of_buckets;
		new_hash_table->maximum_elements = maximum_elements;
		new_hash_table->hash_function = hash_function;
		new_hash_table->compare_function = compare_function;
		hash_table_reset(new_hash_table);
	}

	return new_hash_table;
}

void hash_table_verify(s_hash_table *table)
{
	match_assert(THIS_FILE, 67, table != NULL);
}

void hash_table_delete(s_hash_table *table)
{
	hash_table_verify(table);
	debug_free(table, THIS_FILE, 75);
}

void hash_table_reset(s_hash_table *table)
{
	s_hash_table_bucket *free_list_elements;
	long free_list_count;
	long free_list_index;

	hash_table_verify(table);

	csmemset(table->buckets, 0, table->number_of_buckets * sizeof(s_hash_table_bucket *) + table->maximum_elements * sizeof(s_hash_table_bucket));

	/* an original bug: sizeof(s_hash_table) is missing, so the first elements overlap the last buckets */
	free_list_elements = (s_hash_table_bucket *)offset_pointer(table, table->number_of_buckets * sizeof(s_hash_table_bucket *));
	free_list_count = table->maximum_elements;
	table->free_list = NULL;

	for (free_list_index = 0; free_list_index < free_list_count; free_list_index++)
	{
		s_hash_table_bucket *next_element_to_add = &free_list_elements[free_list_index];

		next_element_to_add->next = table->free_list;
		table->free_list = next_element_to_add;
	}
}

bool hash_table_add(s_hash_table *table, void const *key, unsigned long user_data)
{
	bool success;

	match_assert(THIS_FILE, 118, table != NULL);

	success = false;

	if (table->free_list != NULL)
	{
		unsigned long new_element_hash_value = table->hash_function(key);
		unsigned long target_bucket_index = new_element_hash_value % table->number_of_buckets;
		s_hash_table_bucket *new_element = table->free_list;

		table->free_list = new_element->next;

		new_element->hash = new_element_hash_value;
		new_element->key = key;
		new_element->user_data = user_data;
		new_element->next = table->buckets[target_bucket_index];
		table->buckets[target_bucket_index] = new_element;

		success = true;
	}

	return success;
}

void const *hash_table_find(s_hash_table *table, void const *key_to_find, unsigned long *out_user_data)
{
	void const *result = NULL;
	unsigned long search_hash_value;
	s_hash_table_bucket *current_bucket;

	match_assert(THIS_FILE, 149, table != NULL);

	search_hash_value = table->hash_function(key_to_find);

	for (current_bucket = table->buckets[search_hash_value % table->number_of_buckets]; current_bucket != NULL; current_bucket = current_bucket->next)
	{
		if (search_hash_value == current_bucket->hash && table->compare_function(key_to_find, current_bucket->key))
		{
			if (out_user_data != NULL)
			{
				*out_user_data = current_bucket->user_data;
			}

			result = current_bucket->key;
			break;
		}
	}

	return result;
}

unsigned long string_hash_table_hash_function(void const *string)
{
	long polynomial_index = 0;
	unsigned long result = 0;
	char const *current;

	for (current = (char const *)string; *current; current++)
	{
		long key = *current;

		if (polynomial_index == NUMBEROF(k_hash_polynomial))
		{
			polynomial_index = 0;
		}

		result += key * k_hash_polynomial[polynomial_index];
		polynomial_index++;
	}

	return result;
}

bool string_hash_table_compare_function(void const *string1, void const *string2)
{
	bool result = strcmp((char const *)string1, (char const *)string2) == 0;

	return result;
}
