#ifndef __CACHE_FILE_RESOURCE_DATABASE_H__
#define __CACHE_FILE_RESOURCE_DATABASE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"

/* ---------- forward declarations */

class c_cache_file_resource_database;

/* ---------- types */

/* A resource of a cache file. Its data is read from there when it is compared. */
struct s_cache_file_resource
{
	c_cache_file_resource_database *database;
	long data_size;
	void *data;
	unsigned long hash;
	long cache_file_offset;
};

/* ---------- classes */

/* Finds the offset of a resource in a cache file by its content. New in 2007: the file name, m_cache_file_handle and the names of some locals
are in the programs, the other names are ours. */
class c_cache_file_resource_database
{
public:
	c_cache_file_resource_database();
	~c_cache_file_resource_database();

	bool create(char const *name, long maximum_resource_count);
	void dispose();
	bool load(char const *database_path, char const *cache_file_path);
	bool save(char const *database_path);
	bool find(void const *data, long data_size, long *offset_out);
	bool add(void const *data, long data_size, long const *offset, long *offset_out);

private:
	bool m_valid;
	c_static_string<32> m_name;
	c_hash_table<long, s_cache_file_resource> m_hash_table;
	long m_resource_count;
	long m_maximum_resource_count;
	s_cache_file_resource *m_resources;
	void *m_cache_file_handle;

	bool find_or_add(void const *data, long data_size, long const *offset, long *offset_out);
	void reset();
	void load_resource_data(s_cache_file_resource *resource);

	static unsigned long resource_hash(void const *key);
	static bool resource_compare(void const *key1, void const *key2);
	static unsigned long compute_hash(void const *data, long data_size);
};

#endif // __CACHE_FILE_RESOURCE_DATABASE_H__
