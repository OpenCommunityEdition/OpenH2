#pragma once

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_allocation_base;
struct s_hash_table;

/* ---------- types */

typedef unsigned long (*hash_table_hash_function)(void const *key);
typedef bool (*hash_table_compare_function)(void const *key1, void const *key2);

class c_hash
{
public:
	c_hash();
	~c_hash();

	unsigned long add_byte(unsigned char value);
	unsigned long add_data_range(void const *data, long count);
	unsigned long get_hash() const;

private:
	unsigned long m_hash;
	long m_polynomial_index;
};

/* ---------- prototypes */

s_hash_table *hash_table_new(char const *name, size_t user_data_size, long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function, char const *source_file, long source_line, c_allocation_base *allocation);
void hash_table_verify(s_hash_table *table);
void hash_table_dispose(s_hash_table *table, char const *source_file, long source_line);
void hash_table_reset(s_hash_table *table);
bool hash_table_add(s_hash_table *table, void const *key, void const *in_user_data);
bool hash_table_remove(s_hash_table *table, void const *key);
void const *hash_table_find(s_hash_table *table, void const *key_to_find, void *out_user_data);
bool hash_table_set_data(s_hash_table *table, void const *key, void const *in_user_data);
void hash_table_set_functions(s_hash_table *table, hash_table_hash_function hash_function, hash_table_compare_function compare_function);
void hash_table_for_each(s_hash_table *table, void (*function)(void const *key, void *user_data));
bool string_hash_table_compare_function(void const *string1, void const *string2);

/* ---------- templates */

#define HASHTABLE_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\hashtable.h"

template<typename t_type, typename t_key>
class c_hash_table
{
public:
	c_hash_table()
	{
		m_hash_table = NULL;
	}

	~c_hash_table()
	{
		if (m_hash_table)
		{
			hash_table_dispose(m_hash_table, HASHTABLE_H, 233);
			m_hash_table = NULL;
		}
	}

	bool create(char const *name, long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function, char const *file, long line, c_allocation_base *allocation)
	{
		match_assert(HASHTABLE_H, 254, m_hash_table == NULL);
		m_hash_table = hash_table_new(name, sizeof(t_type), number_of_buckets, maximum_elements, hash_function, compare_function, file, line, allocation);
		return m_hash_table != NULL;
	}

	void dispose(char const *file, long line)
	{
		if (m_hash_table)
		{
			hash_table_dispose(m_hash_table, file, line);
			m_hash_table = NULL;
		}
	}

	void set_functions(hash_table_hash_function hash_function, hash_table_compare_function compare_function)
	{
		hash_table_set_functions(m_hash_table, hash_function, compare_function);
	}

	void reset()
	{
		hash_table_reset(m_hash_table);
	}

	bool add(t_key const *key, t_type const *data)
	{
		return hash_table_add(m_hash_table, key, data);
	}

	bool remove(t_key const *key)
	{
		return hash_table_remove(m_hash_table, key);
	}

	t_key const *find(t_key const *key, t_type *data)
	{
		return (t_key const *)hash_table_find(m_hash_table, key, data);
	}

	bool set_data(t_key const *key, t_type const *data)
	{
		return hash_table_set_data(m_hash_table, key, data);
	}

	void for_each(void (*function)(t_key const *key, t_type *data))
	{
		hash_table_for_each(m_hash_table, (void (*)(void const *, void *))function);
	}

	bool created()
	{
		return m_hash_table != NULL;
	}

private:
	s_hash_table *m_hash_table;
};
