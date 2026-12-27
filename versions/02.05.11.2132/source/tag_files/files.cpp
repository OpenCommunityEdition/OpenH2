/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\files.cpp"

enum
{
	DATASTORE_MAX_ENTRIES = 200,
	DATASTORE_MAX_FIELD_NAME_SIZE = 255,
	DATASTORE_MAX_DATA_SIZE = 255
};

/* ---------- types */

struct datastore_entry
{
	char name[DATASTORE_MAX_FIELD_NAME_SIZE];
	char data[DATASTORE_MAX_DATA_SIZE];
};

struct datastore
{
	datastore_entry entry[DATASTORE_MAX_ENTRIES];
};

/* ---------- globals */

char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][MAXIMUM_FILENAME_LENGTH + 1];

/* ---------- public code */

void file_location_set_volume(short location, char const *volume_name)
{
	match_assert(THIS_FILE, 71, location>0 && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 72, strlen(file_location_volume_names[location])==0);
	match_assert(THIS_FILE, 73, strlen(volume_name)<=MAXIMUM_FILENAME_LENGTH);

	strncpy(file_location_volume_names[location], volume_name, MAXIMUM_FILENAME_LENGTH);
	file_location_volume_names[location][MAXIMUM_FILENAME_LENGTH] = '\0';
}

file_reference *file_reference_create(file_reference *reference, short location)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 87, info);
	match_assert(THIS_FILE, 88, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	csmemset(info, 0, sizeof(*reference));
	info->signature = FILE_REFERENCE_SIGNATURE;
	info->location = location;

	return reference;
}

file_reference *file_reference_create_from_path(file_reference *reference, char const *path, bool directory)
{
	file_reference_create(reference, NONE);
	if (directory)
	{
		file_reference_add_directory(reference, path);
	}
	else
	{
		file_reference_set_name(reference, path);
	}
	return reference;
}

file_reference *file_reference_copy(file_reference *destination, file_reference const *source)
{
	csmemcpy(destination, source, sizeof(file_reference_info));

	return destination;
}

file_reference *file_reference_add_directory(file_reference *reference, char const *directory)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 131, directory);
	match_assert(THIS_FILE, 132, !TEST_FLAG(info->flags, _has_filename_bit));

	file_path_add_name(info->path, directory);

	return reference;
}

file_reference *file_reference_remove_directory(file_reference *reference)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 144, !TEST_FLAG(info->flags, _has_filename_bit));

	file_path_remove_name(info->path);

	return reference;
}

file_reference *file_reference_set_name(file_reference *reference, char const *name)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 157, name);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		file_path_remove_name(info->path);
	}

	file_path_add_name(info->path, name);

	SET_FLAG(info->flags, _has_filename_bit, true);

	return reference;
}

file_reference *file_reference_remove_name(file_reference *reference)
{
	file_reference_info *info = file_reference_get_info(reference);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		file_path_remove_name(info->path);
		SET_FLAG(info->flags, _has_filename_bit, false);
	}

	return reference;
}

short file_reference_get_location(file_reference const *reference)
{
	file_reference_info const *info = file_reference_get_info((file_reference *)reference);

	return info->location;
}

char *file_reference_get_fullpath(file_reference const *reference, char *full_path)
{
	file_reference_info const *info = file_reference_get_info((file_reference *)reference);

	file_location_get_full_path(info->location, info->path, full_path);

	return full_path;
}

char *file_reference_get_name(file_reference const *reference, unsigned long flags, char *name)
{
	file_reference_info const *info = file_reference_get_info((file_reference *)reference);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	char *directory;
	char *parent_directory;
	char *filename;
	char *extension;

	match_assert(THIS_FILE, 215, name);
	match_assert(THIS_FILE, 216, VALID_FLAGS(info->flags, NUMBER_OF_NAME_FLAGS));
	match_assert(THIS_FILE, 217, flags);
	match_assert(THIS_FILE, 218, flags!=(FLAG(_name_directory_bit)|FLAG(_name_extension_bit)));
	match_assert(THIS_FILE, 219, !TEST_FLAG(flags, _name_directory_bit) || !TEST_FLAG(flags, _name_parent_directory_bit));

	file_location_get_full_path(info->location, info->path, full_path);
	file_path_split(full_path, &directory, &parent_directory, &filename, &extension, TEST_FLAG(info->flags, _has_filename_bit));

	name[0] = '\0';

	if (TEST_FLAG(flags, _name_directory_bit))
	{
		file_path_add_name(name, directory);
	}
	if (TEST_FLAG(flags, _name_parent_directory_bit))
	{
		file_path_add_name(name, parent_directory);
	}
	if (TEST_FLAG(flags, _name_filename_bit))
	{
		file_path_add_name(name, filename);
	}
	if (TEST_FLAG(flags, _name_extension_bit))
	{
		file_path_add_extension(name, extension);
	}

	return name;
}

bool file_references_equal(file_reference const *reference0, file_reference const *reference1)
{
	file_reference_info const *info0 = file_reference_get_info((file_reference *)reference0);
	file_reference_info const *info1 = file_reference_get_info((file_reference *)reference1);
	bool equal = false;

	if (info0->location == info1->location && strcmp(info0->path, info1->path) == 0)
	{
		equal = true;
	}

	return equal;
}

long find_files(unsigned long flags, file_reference const *directory, long maximum_count, file_reference *references)
{
	find_file_data temp_find_file_data;
	long count = 0;

	match_assert(THIS_FILE, 288, maximum_count>0);
	match_assert(THIS_FILE, 289, references);

	find_files_start(&temp_find_file_data, flags, directory);

	while (count < maximum_count && find_files_next(&temp_find_file_data, &references[count], NULL))
	{
		count++;
	}

	find_files_end(&temp_find_file_data);

	return count;
}

bool file_is_readable(file_reference *reference, unsigned long *pErrorCode)
{
	bool readable = false;

	if (file_open(reference, FLAG(_permission_read_bit), pErrorCode))
	{
		file_close(reference);
		readable = true;
	}

	return readable;
}

void *file_read_into_memory(file_reference *reference, unsigned long *size)
{
	void *buffer = NULL;
	unsigned long file_error_code = 0;

	if (file_open(reference, FLAG(_permission_read_bit), &file_error_code))
	{
		*size = file_get_eof(reference);
		buffer = match_malloc(THIS_FILE, 328, *size);
		if (buffer != NULL)
		{
			if (!file_read(reference, *size, false, buffer))
			{
				match_free(THIS_FILE, 334, buffer);
				buffer = NULL;
			}
		}

		file_close(reference);
	}

	return buffer;
}

bool file_read_into_buffer(file_reference *reference, void *buffer, unsigned long size)
{
	bool success = false;
	unsigned long error_code;

	match_assert(THIS_FILE, 352, buffer);

	error_code = 0;
	if (file_open(reference, FLAG(_permission_read_bit), &error_code))
	{
		unsigned long actual_size = file_get_eof(reference);
		if (actual_size <= size)
		{
			success = file_read(reference, actual_size, false, buffer);
		}

		file_close(reference);
	}

	return success;
}

void file_printf(file_reference *reference, char *format, ...)
{
	if (format)
	{
		char buffer[1024];
		va_list arglist;

		va_start(arglist, format);
		vsprintf(buffer, format, arglist);
		va_end(arglist);

		file_write(reference, strlen(buffer), buffer);
		file_set_eof(reference, file_get_position(reference));
	}
}

void directory_create_or_delete_contents(char const *directory_name)
{
	file_reference directory;

	file_reference_create_from_path(&directory, directory_name, true);

	if (file_exists(&directory))
	{
		file_reference file;
		find_file_data temp_find_file_data;

		find_files_start(&temp_find_file_data, 0, &directory);
		while (find_files_next(&temp_find_file_data, &file, NULL))
		{
			file_delete(&file);
		}
		find_files_end(&temp_find_file_data);
	}
	else
	{
		file_create(&directory);
	}
}

bool datastore_read(char const *file_name, char const *field_name, long length, void *data)
{
	bool success;
	file_reference file_ref;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 444, NULL != file_name);
	match_assert(THIS_FILE, 445, NULL != field_name);
	match_assert(THIS_FILE, 446, '\0' != file_name[0]);
	match_assert(THIS_FILE, 447, '\0' != field_name[0]);
	match_assert(THIS_FILE, 448, length < DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 449, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	file_reference_create_from_path(&file_ref, file_name, false);

	if (file_exists(&file_ref))
	{
		datastore = (struct datastore *)file_read_into_memory(&file_ref, &datastore_size);
		if (datastore == NULL)
		{
			file_delete(&file_ref);
		}

		if (datastore_size != sizeof(*datastore))
		{
			match_free(THIS_FILE, 464, datastore);
			datastore = NULL;
			datastore_size = 0;
			file_delete(&file_ref);
		}

		if (datastore != NULL)
		{
			for (long itr = 0; itr < DATASTORE_MAX_ENTRIES; itr++)
			{
				if (strcmp(datastore->entry[itr].name, field_name) == 0)
				{
					csmemcpy(data, datastore->entry[itr].data, length);
					success = true;
					break;
				}
				if (datastore->entry[itr].name[0] == '\0')
				{
					break;
				}
			}

			match_free(THIS_FILE, 491, datastore);
		}
	}

	return success;
}

bool datastore_write(char const *file_name, char const *field_name, long length, void const *data)
{
	bool success = false;
	file_reference file_ref;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 505, NULL != file_name);
	match_assert(THIS_FILE, 506, NULL != field_name);
	match_assert(THIS_FILE, 507, '\0' != file_name[0]);
	match_assert(THIS_FILE, 508, '\0' != field_name[0]);
	match_assert(THIS_FILE, 509, length < DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 510, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	file_reference_create_from_path(&file_ref, file_name, false);

	if (file_exists(&file_ref))
	{
		datastore = (struct datastore *)file_read_into_memory(&file_ref, &datastore_size);
		if (datastore == NULL)
		{
			file_delete(&file_ref);
		}

		if (datastore_size != sizeof(*datastore))
		{
			match_free(THIS_FILE, 525, datastore);
			datastore = NULL;
			datastore_size = 0;
			file_delete(&file_ref);
		}
	}

	if (datastore == NULL)
	{
		datastore = (struct datastore *)match_malloc(THIS_FILE, 536, sizeof(*datastore));
		if (datastore != NULL)
		{
			csmemset(datastore, 0, sizeof(*datastore));
		}
	}

	if (datastore != NULL)
	{
		long itr;

		for (itr = 0; itr < DATASTORE_MAX_ENTRIES; itr++)
		{
			if (datastore->entry[itr].name[0] == '\0' || strcmp(datastore->entry[itr].name, field_name) == 0)
			{
				strcpy(datastore->entry[itr].name, field_name);
				csmemcpy(datastore->entry[itr].data, data, length);
				success = true;
				break;
			}
		}

		if (!file_exists(&file_ref))
		{
			file_create(&file_ref);
		}

		unsigned long error_code = 0;
		if (file_open(&file_ref, FLAG(_permission_write_bit), &error_code))
		{
			file_write(&file_ref, sizeof(*datastore), datastore);
			file_close(&file_ref);
		}

		match_free(THIS_FILE, 569, datastore);
	}

	match_assert(THIS_FILE, 572, success);

	return success;
}

#ifdef DEBUG
file_reference_info *file_reference_get_info(file_reference *reference)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 585, info);
	match_assert(THIS_FILE, 586, info->signature==FILE_REFERENCE_SIGNATURE);
	match_assert(THIS_FILE, 587, VALID_FLAGS(info->flags, NUMBER_OF_REFERENCE_INFO_FLAGS));
	match_assert(THIS_FILE, 588, info->location>=NONE && info->location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	return info;
}
#endif

void file_create_parent_directories_if_not_present(file_reference *reference)
{
	file_reference directory_reference;
	char buffer[MAXIMUM_FILENAME_LENGTH + 1];
	csstrtok_data data;
	char *subdirectory;

	file_reference_create_from_path(&directory_reference, "", true);
	file_reference_get_name(reference, FLAG(_name_directory_bit), buffer);

	for (subdirectory = csstrtok(buffer, "\\", true, &data); subdirectory && *subdirectory; subdirectory = csstrtok(NULL, "\\", true, &data))
	{
		char directory_buffer[MAXIMUM_FILENAME_LENGTH + 1];

		csstrnzcpy(directory_buffer, subdirectory, sizeof(directory_buffer));
		csstrnzcat(directory_buffer, "\\", sizeof(directory_buffer));
		file_reference_add_directory(&directory_reference, directory_buffer);

		if (!file_exists(&directory_reference))
		{
			file_create(&directory_reference);
		}
	}
}
