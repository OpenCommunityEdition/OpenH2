/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_windows.h"
#include "memory/hashtable.h"
#include "memory/resource_database.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\resource_database.cpp"

enum
{
	RESOURCE_DATABASE_NAME_LENGTH = 32,
	RESOURCE_DATABASE_FILE_SIGNATURE = 'rddb',
	RESOURCE_DATABASE_FILE_VERSION = 2
};

/* ---------- structures */

struct s_resource_database_bucket
{
	long data_size;
	void *data;
	unsigned long hash;
	bool data_in_mapped_file;
	byte pad[3];
	byte user_data[0];
};

struct s_resource_database
{
	c_static_string<RESOURCE_DATABASE_NAME_LENGTH> name;
	long user_data_size;
	c_allocation_base *allocation;
	c_hash_table<long, s_resource_database_bucket> hash_table;
	long count;
	long maximum_count;
	HANDLE file;
	HANDLE file_mapping;
	void *file_view;
	void *buckets;
};

struct s_resource_database_file_header
{
	unsigned long signature;
	long version;
	long user_data_size;
	long count;
};

/* ---------- prototypes */

static unsigned long resource_database_hash(void const *key);
static unsigned long resource_database_hash_data(void const *data, long data_size);
static bool resource_database_hash_compare(void const *key1, void const *key2);
static long resource_database_get_bucket_size(s_resource_database const *database);
static s_resource_database_bucket *resource_database_get_bucket(s_resource_database *database, long bucket_index);
bool resource_database_find_or_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data);

/* ---------- public code */

s_resource_database *resource_database_new(char const *name, long user_data_size, long maximum_count, char const *file, long line, c_allocation_base *allocation)
{
	long bucket_size = user_data_size + sizeof(s_resource_database_bucket);
	long allocation_size;
	s_resource_database *database;

	match_assert(THIS_FILE, 86, bucket_size <= LONG_MAX/maximum_count && (bucket_size*maximum_count)+sizeof(s_resource_database) >= sizeof(s_resource_database));

	allocation_size = bucket_size * maximum_count + sizeof(s_resource_database);
	database = (s_resource_database *)allocation->ALLOCATE(allocation_size, file, line, "resource database", NULL, name);

	if (database)
	{
		csmemset(database, 0, sizeof(s_resource_database));
		database->name.set(name);
		database->user_data_size = user_data_size;
		database->allocation = allocation;
		database->hash_table.create(name, 2 * maximum_count, maximum_count, resource_database_hash, resource_database_hash_compare, file, line, allocation);
		database->count = 0;
		database->maximum_count = maximum_count;
		database->buckets = offset_pointer(database, sizeof(s_resource_database));

		if (!database->hash_table.created())
		{
			allocation->DEALLOCATE(database, file, line);

			return NULL;
		}

		database->file = INVALID_HANDLE_VALUE;
		database->file_mapping = NULL;
		database->file_view = NULL;
	}

	return database;
}

void resource_database_dispose(s_resource_database *database, char const *file, long line)
{
	if (database)
	{
		resource_database_reset(database);
		database->hash_table.dispose(file, line);
		match_assert(THIS_FILE, 150, database->count == 0);
		database->allocation->DEALLOCATE(database, file, line);
	}
}

bool resource_database_load(s_resource_database *database, char const *path)
{
	unsigned long error = 0;
	bool success = false;
	s_resource_database_file_header header;
	void *data = NULL;

	resource_database_reset(database);

	database->file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	error = GetLastError();

	if (database->file != INVALID_HANDLE_VALUE)
	{
		database->file_mapping = CreateFileMappingW(database->file, NULL, PAGE_READONLY, 0, 0, NULL);
		error = GetLastError();

		if (database->file_mapping)
		{
			data = MapViewOfFile(database->file_mapping, FILE_MAP_READ, 0, 0, 0);

			if (data)
			{
				database->file_view = data;
				success = true;
			}
		}
	}

	if (success)
	{
		csmemcpy(&header, data, sizeof(header));
		data = offset_pointer(data, sizeof(header));
	}

	if (success)
	{
		success = header.signature == RESOURCE_DATABASE_FILE_SIGNATURE;
	}

	if (success)
	{
		success = header.version == RESOURCE_DATABASE_FILE_VERSION;
	}

	if (success)
	{
		success = header.user_data_size == database->user_data_size;
	}

	if (success)
	{
		success = header.count <= database->maximum_count;
	}

	if (success)
	{
		long buckets_size = header.count * resource_database_get_bucket_size(database);

		csmemcpy(database->buckets, data, buckets_size);
		data = offset_pointer(data, buckets_size);
		database->count = header.count;

		for (long bucket_index = 0; bucket_index < database->count; bucket_index++)
		{
			s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

			bucket->data = NULL;
			bucket->data_in_mapped_file = true;
		}
	}

	for (long index = 0; index < database->count && success; index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, index);

		bucket->data = data;
		data = offset_pointer(data, bucket->data_size);

		if (success)
		{
			success = database->hash_table.add(bucket, &index);
		}
	}

	if (!success)
	{
		resource_database_reset(database);
	}

	return success;
}

bool resource_database_save(s_resource_database *database, char const *path)
{
	bool success = true;
	s_resource_database_file_header header;
	unsigned long error_code;
	bool opened = false;
	s_file_reference file;

	file_reference_create_from_path(&file, path, false);
	success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
		opened = success;
	}

	header.signature = RESOURCE_DATABASE_FILE_SIGNATURE;
	header.version = RESOURCE_DATABASE_FILE_VERSION;
	header.user_data_size = database->user_data_size;
	header.count = database->count;

	if (success)
	{
		success = file_write(&file, sizeof(header), &header);
	}

	if (success)
	{
		success = file_write(&file, database->count * resource_database_get_bucket_size(database), database->buckets);
	}

	for (long bucket_index = 0; bucket_index < database->count && success; bucket_index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

		if (success)
		{
			success = file_write(&file, bucket->data_size, bucket->data);
		}
	}

	if (opened)
	{
		file_close(&file);
	}

	return success;
}

bool resource_database_find_or_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data)
{
	s_resource_database_bucket search_bucket;
	s_resource_database_bucket const *found_bucket = NULL;
	long bucket_index;
	unsigned long hash = resource_database_hash_data(data, data_size);
	bool result = false;

	csmemset(&search_bucket, 0, sizeof(search_bucket));
	search_bucket.data = (void *)data;
	search_bucket.data_size = data_size;
	search_bucket.hash = hash;

	found_bucket = database->hash_table.find(&search_bucket, &bucket_index);

	if (found_bucket)
	{
		result = true;
		match_assert(THIS_FILE, 354, resource_database_get_bucket(database, bucket_index) == found_bucket);
		csmemcpy(out_user_data, found_bucket->user_data, database->user_data_size);
	}
	else if (in_user_data && database->count < database->maximum_count)
	{
		s_resource_database_bucket *new_bucket = resource_database_get_bucket(database, database->count);

		csmemset(new_bucket, 0, sizeof(*new_bucket));
		new_bucket->data = database->allocation->ALLOCATE(data_size, THIS_FILE, 365, "resource database", NULL, database->name);

		if (new_bucket->data)
		{
			new_bucket->data_size = data_size;
			csmemcpy(new_bucket->user_data, in_user_data, database->user_data_size);
			csmemcpy(new_bucket->data, data, data_size);
			new_bucket->hash = hash;
			match_assert(THIS_FILE, 378, resource_database_hash_compare(&search_bucket, new_bucket));

			result = database->hash_table.add(new_bucket, &database->count);

			if (result)
			{
				database->count++;
				csmemcpy(out_user_data, in_user_data, database->user_data_size);
			}
			else
			{
				database->allocation->DEALLOCATE(new_bucket->data, THIS_FILE, 390);
			}
		}
	}

	return result;
}

bool resource_database_find(s_resource_database *database, void const *data, long data_size, void *out_user_data)
{
	bool result = resource_database_find_or_add(database, data, data_size, NULL, out_user_data);

	return result;
}

/* the user data of data that is there already stays as it is */
bool resource_database_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data)
{
	bool result = resource_database_find_or_add(database, data, data_size, in_user_data, out_user_data);

	match_assert(THIS_FILE, 421, in_user_data != NULL);

	return result;
}

/* ---------- private code */

static unsigned long resource_database_hash(void const *key)
{
	s_resource_database_bucket const *bucket = (s_resource_database_bucket const *)key;

	return bucket->hash;
}

static unsigned long resource_database_hash_data(void const *data, long data_size)
{
	c_hash hash;
	unsigned long result;

	hash.add_data_range(data, data_size);

	result = hash.get_hash();

	return result;
}

static bool resource_database_hash_compare(void const *key1, void const *key2)
{
	s_resource_database_bucket const *bucket1 = (s_resource_database_bucket const *)key1;
	s_resource_database_bucket const *bucket2 = (s_resource_database_bucket const *)key2;
	bool result = bucket1->data_size == bucket2->data_size;

	if (result)
	{
		result = csmemcmp(bucket1->data, bucket2->data, bucket1->data_size) == 0;
	}

	return result;
}

static long resource_database_get_bucket_size(s_resource_database const *database)
{
	long bucket_size = database->user_data_size + sizeof(s_resource_database_bucket);

	return bucket_size;
}

static s_resource_database_bucket *resource_database_get_bucket(s_resource_database *database, long bucket_index)
{
	void *buckets = database->buckets;
	long bucket_size = resource_database_get_bucket_size(database);
	long bucket_offset = bucket_index * bucket_size;
	s_resource_database_bucket *bucket = (s_resource_database_bucket *)offset_pointer(buckets, bucket_offset);

	return bucket;
}

void resource_database_reset(s_resource_database *database)
{
	database->hash_table.reset();

	for (long bucket_index = 0; bucket_index < database->count; bucket_index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

		if (bucket->data && !bucket->data_in_mapped_file)
		{
			database->allocation->DEALLOCATE(bucket->data, THIS_FILE, 495);
		}

		bucket->data = NULL;
	}

	database->count = 0;

	if (database->file_view)
	{
		UnmapViewOfFile(database->file_view);
		database->file_view = NULL;
	}

	if (database->file_mapping)
	{
		CloseHandle(database->file_mapping);
		database->file_mapping = NULL;
	}

	if (database->file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(database->file);
		database->file = INVALID_HANDLE_VALUE;
	}
}
