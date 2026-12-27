/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_resource_database.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/allocation.h"
#include "tag_files/files.h"

#include <new>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\cache_file_resource_database.cpp"

enum
{
	k_resource_database_signature = 'crdb',
	k_resource_database_version = 1
};

/* ---------- types */

struct s_resource_database_header
{
	unsigned long signature;
	long version;
	long resource_count;
};

/* ---------- code */

c_cache_file_resource_database::c_cache_file_resource_database() :
	m_valid(false),
	m_resource_count(0),
	m_maximum_resource_count(0),
	m_resources(NULL),
	m_cache_file_handle(INVALID_HANDLE_VALUE)
{
}

c_cache_file_resource_database::~c_cache_file_resource_database()
{
	if (m_valid)
	{
		dispose();
	}
}

bool c_cache_file_resource_database::create(char const *name, long maximum_resource_count)
{
	if (m_valid)
	{
		dispose();
	}

	m_name.set(name);
	m_resource_count = 0;
	m_maximum_resource_count = maximum_resource_count;

	long resources_size = m_maximum_resource_count * sizeof(s_cache_file_resource);

	m_resources = new s_cache_file_resource[m_maximum_resource_count];

	if (m_resources)
	{
		csmemset(m_resources, 0, resources_size);
		m_hash_table.create(name, 2 * m_maximum_resource_count, m_maximum_resource_count, resource_hash, resource_compare, "cache_file_resource_database.cpp", 0, g_normal_allocation);

		if (!m_hash_table.created())
		{
			delete [] m_resources;
			m_resources = NULL;

			return false;
		}
	}

	m_valid = true;

	return true;
}

void c_cache_file_resource_database::dispose()
{
	if (m_valid)
	{
		reset();
		delete [] m_resources;
		m_resources = NULL;
		m_hash_table.dispose("cache_file_resource_database.cpp", 0);
		m_valid = false;
	}
}

bool c_cache_file_resource_database::load(char const *database_path, char const *cache_file_path)
{
	bool success = true;
	bool file_opened = false;
	s_file_reference file;
	unsigned long error_code;
	s_resource_database_header header;

	reset();
	file_reference_create_from_path(&file, database_path, false);

	if (!file_open(&file, FLAG(_permission_read_bit), &error_code))
	{
		success = false;
	}
	else
	{
		file_opened = true;
	}

	if (success && !file_read(&file, sizeof(header), false, &header))
	{
		success = false;
	}

	success = success && header.signature == k_resource_database_signature;
	success = success && header.version == k_resource_database_version;
	success = success && header.resource_count <= m_maximum_resource_count;

	if (success)
	{
		long resources_size = header.resource_count * sizeof(s_cache_file_resource);

		if (!file_read(&file, resources_size, false, m_resources))
		{
			success = false;
		}
	}

	if (file_opened)
	{
		file_close(&file);
		file_opened = false;
	}

	if (success)
	{
		m_cache_file_handle = CreateFileA(cache_file_path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
		success = m_cache_file_handle != INVALID_HANDLE_VALUE;
	}

	if (success)
	{
		m_resource_count = header.resource_count;

		for (long bucket_index = 0; bucket_index < m_resource_count; bucket_index++)
		{
			s_cache_file_resource *resource = &m_resources[bucket_index];

			resource->database = this;
			resource->data = NULL;
			m_hash_table.add(resource, &bucket_index);
		}
	}

	return success;
}

bool c_cache_file_resource_database::save(char const *database_path)
{
	bool success = false;
	bool file_opened = false;
	s_file_reference file;
	unsigned long error_code;
	s_resource_database_header header;
	long resources_size;

	file_reference_create_from_path(&file, database_path, false);
	success = file_create(&file);

	if (success)
	{
		if (!file_open(&file, FLAG(_permission_write_bit), &error_code))
		{
			success = false;
		}
		else
		{
			file_opened = true;
		}
	}

	header.signature = k_resource_database_signature;
	header.version = k_resource_database_version;
	header.resource_count = m_resource_count;
	success = success && file_write(&file, sizeof(header), &header);
	resources_size = header.resource_count * sizeof(s_cache_file_resource);
	success = success && file_write(&file, resources_size, m_resources);

	if (file_opened)
	{
		file_close(&file);
	}

	return success;
}

bool c_cache_file_resource_database::find(void const *data, long data_size, long *offset_out)
{
	return find_or_add(data, data_size, NULL, offset_out);
}

bool c_cache_file_resource_database::add(void const *data, long data_size, long const *offset, long *offset_out)
{
	return find_or_add(data, data_size, offset, offset_out);
}

/* Without an offset nothing is added. */
bool c_cache_file_resource_database::find_or_add(void const *data, long data_size, long const *offset, long *offset_out)
{
	s_cache_file_resource search_bucket;
	s_cache_file_resource const *found_resource = NULL;
	long bucket_index;
	unsigned long hash = compute_hash(data, data_size);
	bool success = false;

	match_assert(THIS_FILE, 265, offset_out);
	csmemset(&search_bucket, 0, sizeof(search_bucket));
	search_bucket.data = (void *)data;
	search_bucket.data_size = data_size;
	search_bucket.hash = hash;
	found_resource = m_hash_table.find(&search_bucket, &bucket_index);

	if (found_resource)
	{
		success = true;
		*offset_out = found_resource->cache_file_offset;
	}
	else if (offset && m_resource_count < m_maximum_resource_count)
	{
		s_cache_file_resource *resource = &m_resources[m_resource_count];

		csmemset(resource, 0, sizeof(*resource));
		resource->data = new byte[data_size];

		if (resource->data)
		{
			resource->database = this;
			resource->data_size = data_size;
			resource->cache_file_offset = *offset;
			resource->hash = hash;
			csmemcpy(resource->data, data, data_size);
			success = m_hash_table.add(resource, &m_resource_count);

			if (success)
			{
				m_resource_count++;
				*offset_out = *offset;
			}
			else
			{
				delete [] resource->data;
				resource->data = NULL;
			}
		}
	}

	return success;
}

void c_cache_file_resource_database::reset()
{
	if (!m_valid)
	{
		return;
	}

	m_hash_table.reset();

	for (long resource_index = 0; resource_index < m_resource_count; resource_index++)
	{
		s_cache_file_resource *resource = &m_resources[resource_index];

		delete [] resource->data;
		resource->data = NULL;
	}

	m_resource_count = 0;

	if (m_cache_file_handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_cache_file_handle);
		m_cache_file_handle = INVALID_HANDLE_VALUE;
	}
}

unsigned long c_cache_file_resource_database::resource_hash(void const *key)
{
	s_cache_file_resource const *resource = (s_cache_file_resource const *)key;

	return resource->hash;
}

bool c_cache_file_resource_database::resource_compare(void const *key1, void const *key2)
{
	s_cache_file_resource *resource1 = (s_cache_file_resource *)key1;
	s_cache_file_resource *resource2 = (s_cache_file_resource *)key2;
	bool equal = resource1->data_size == resource2->data_size;

	if (equal)
	{
		resource1->database->load_resource_data(resource1);
		resource2->database->load_resource_data(resource2);

		if (!resource1->data || !resource2->data)
		{
			equal = false;
		}
		else
		{
			equal = csmemcmp(resource1->data, resource2->data, resource1->data_size) == 0;
		}
	}

	return equal;
}

unsigned long c_cache_file_resource_database::compute_hash(void const *data, long data_size)
{
	c_hash hash;

	hash.add_data_range(data, data_size);

	unsigned long result = hash.get_hash();

	return result;
}

/* When no memory is left, it takes the smallest buffer of another resource that is large enough. */
void c_cache_file_resource_database::load_resource_data(s_cache_file_resource *resource)
{
	bool success = true;
	long bucket_index;
	long closest_bucket_index;
	long closest_bucket_size;

	if (!resource->data)
	{
		resource->data = new byte[resource->data_size];

		if (!resource->data)
		{
			closest_bucket_index = NONE;

			for (bucket_index = 0; bucket_index < m_resource_count; bucket_index++)
			{
				s_cache_file_resource *bucket = &m_resources[bucket_index];

				if (bucket->data && bucket->data_size >= resource->data_size)
				{
					if (bucket->data_size == resource->data_size)
					{
						closest_bucket_index = bucket_index;
						break;
					}

					if (closest_bucket_index == NONE || bucket->data_size < closest_bucket_size)
					{
						closest_bucket_index = bucket_index;
						closest_bucket_size = bucket->data_size;
					}
				}
			}

			/* an original bug: without a buffer it goes on with the index NONE */
			if (closest_bucket_index == NONE)
			{
				error(_error_silent, "out of memory poking around in shared map. map size will be sub-optimal");
				success = false;
			}

			resource->data = m_resources[closest_bucket_index].data;
			m_resources[closest_bucket_index].data = NULL;
		}

		match_assert(THIS_FILE, 465, m_cache_file_handle != INVALID_HANDLE_VALUE);

		if (success)
		{
			if (SetFilePointer(m_cache_file_handle, cache_file_offset_make_not_shared(resource->cache_file_offset), NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
			{
				success = false;
			}
		}

		if (success)
		{
			unsigned long bytes_read;

			if (!ReadFile(m_cache_file_handle, resource->data, resource->data_size, &bytes_read, NULL) || bytes_read != resource->data_size)
			{
				success = false;
			}
		}

		if (!success)
		{
			delete [] resource->data;
			resource->data = NULL;
		}
	}
}
