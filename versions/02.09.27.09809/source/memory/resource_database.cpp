/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_windows.h"
#include "memory/hashtable.h"
#include "memory/resource_database.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\memory\\resource_database.cpp"

enum
{
	RESOURCE_DATABASE_NAME_LENGTH = 32,
	RESOURCE_DATABASE_FILE_SIGNATURE = 'rddb',
	RESOURCE_DATABASE_FILE_VERSION = 2
};

/* ---------- structures */

/* the user data follows */
struct s_resource_database_bucket
{
	long data_size;
	void *data;
	unsigned long hash;
	bool data_in_mapped_file;
};

struct s_resource_database
{
	char name[RESOURCE_DATABASE_NAME_LENGTH];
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
	long buckets_size = maximum_count * (user_data_size + sizeof(s_resource_database_bucket));
	s_resource_database *database = (s_resource_database *)allocation->ALLOCATE(sizeof(s_resource_database) + buckets_size, file, line, "resource database", NULL, name);

	if (database)
	{
		csmemset(database, 0, sizeof(s_resource_database));
		csstrnzcpy(database->name, name, sizeof(database->name));
		database->user_data_size = user_data_size;
		database->allocation = allocation;
		database->hash_table.create(name, 2 * maximum_count, maximum_count, resource_database_hash, resource_database_hash_compare, file, line, allocation);
		database->count = 0;
		database->maximum_count = maximum_count;
		database->buckets = database + 1;

		if (!database->hash_table.created())
		{
			allocation->DEALLOCATE(database, file, line);
			database = NULL;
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
		match_assert(THIS_FILE, 145, database->count == 0);
		database->allocation->DEALLOCATE(database, file, line);
	}
}

bool resource_database_save(s_resource_database *database, char const *path)
{
	s_file_reference file;
	s_resource_database_file_header header;
	unsigned long error_code;
	bool opened = false;
	bool success;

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

		if (success)
		{
			long bucket_size = resource_database_get_bucket_size(database);

			success = file_write(&file, database->count * bucket_size, database->buckets);
		}
	}

	for (long bucket_index = 0; bucket_index < database->count && success; bucket_index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

		success = file_write(&file, bucket->data_size, bucket->data);
	}

	if (opened)
	{
		file_close(&file);
	}

	return success;
}

bool resource_database_load(s_resource_database *database, char const *path)
{
	bool success = false;
	byte *data = NULL;

	resource_database_reset(database);

	database->file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	GetLastError();

	if (database->file != INVALID_HANDLE_VALUE)
	{
		database->file_mapping = CreateFileMappingA(database->file, NULL, PAGE_READONLY, 0, 0, NULL);
		GetLastError();

		if (database->file_mapping)
		{
			data = (byte *)MapViewOfFile(database->file_mapping, FILE_MAP_READ, 0, 0, 0);

			if (data)
			{
				s_resource_database_file_header header;

				database->file_view = data;
				csmemcpy(&header, data, sizeof(header));
				data += sizeof(header);

				success = header.signature == RESOURCE_DATABASE_FILE_SIGNATURE;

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
					data += buckets_size;
					database->count = header.count;

					for (long bucket_index = 0; bucket_index < database->count; bucket_index++)
					{
						s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

						bucket->data = NULL;
						bucket->data_in_mapped_file = true;
					}
				}
			}
		}
	}

	for (long index = 0; index < database->count && success; index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, index);

		bucket->data = data;
		data += bucket->data_size;
		success = database->hash_table.add(bucket, &index);
	}

	if (!success)
	{
		resource_database_reset(database);
	}

	return success;
}

bool resource_database_find(s_resource_database *database, void const *data, long data_size, void *out_user_data)
{
	return resource_database_find_or_add(database, data, data_size, NULL, out_user_data);
}

/* the user data of data that is there already stays as it is */
bool resource_database_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data)
{
	bool result = resource_database_find_or_add(database, data, data_size, in_user_data, out_user_data);

	match_assert(THIS_FILE, 416, in_user_data != NULL);

	return result;
}

void resource_database_reset(s_resource_database *database)
{
	database->hash_table.reset();

	for (long bucket_index = 0; bucket_index < database->count; bucket_index++)
	{
		s_resource_database_bucket *bucket = resource_database_get_bucket(database, bucket_index);

		if (bucket->data && !bucket->data_in_mapped_file)
		{
			database->allocation->DEALLOCATE(bucket->data, THIS_FILE, 490);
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

/* ---------- private code */

static unsigned long resource_database_hash(void const *key)
{
	return ((s_resource_database_bucket const *)key)->hash;
}

static unsigned long resource_database_hash_data(void const *data, long data_size)
{
	c_hash hash;

	hash.add_data_range(data, data_size);

	return hash.get_hash();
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
	return database->user_data_size + sizeof(s_resource_database_bucket);
}

static s_resource_database_bucket *resource_database_get_bucket(s_resource_database *database, long bucket_index)
{
	return (s_resource_database_bucket *)((byte *)database->buckets + bucket_index * resource_database_get_bucket_size(database));
}

bool resource_database_find_or_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data)
{
	bool result = false;
	unsigned long hash = resource_database_hash_data(data, data_size);
	s_resource_database_bucket search_bucket;
	s_resource_database_bucket const *found_bucket;
	long bucket_index;

	csmemset(&search_bucket, 0, sizeof(search_bucket));
	search_bucket.data = (void *)data;
	search_bucket.data_size = data_size;
	search_bucket.hash = hash;

	found_bucket = database->hash_table.find(&search_bucket, &bucket_index);

	if (found_bucket)
	{
		result = true;
		match_assert(THIS_FILE, 349, resource_database_get_bucket(database, bucket_index) == found_bucket);
		csmemcpy(out_user_data, found_bucket + 1, database->user_data_size);
	}
	else if (in_user_data && database->count < database->maximum_count)
	{
		s_resource_database_bucket *new_bucket = resource_database_get_bucket(database, database->count);

		csmemset(new_bucket, 0, sizeof(*new_bucket));
		new_bucket->data = database->allocation->ALLOCATE(data_size, THIS_FILE, 360, "resource database", NULL, database->name);

		if (new_bucket->data)
		{
			new_bucket->data_size = data_size;
			csmemcpy(new_bucket + 1, in_user_data, database->user_data_size);
			csmemcpy(new_bucket->data, data, data_size);
			new_bucket->hash = hash;
			match_assert(THIS_FILE, 373, resource_database_hash_compare(&search_bucket, new_bucket));

			result = database->hash_table.add(new_bucket, &database->count);

			if (result)
			{
				database->count++;
				csmemcpy(out_user_data, in_user_data, database->user_data_size);
			}
			else
			{
				database->allocation->DEALLOCATE(new_bucket->data, THIS_FILE, 385);
			}
		}
	}

	return result;
}
