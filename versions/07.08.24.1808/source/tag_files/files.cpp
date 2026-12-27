/* ---------- headers */

#include "architect/architect_directories.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"

#include <stdarg.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\files.cpp"

enum
{
	DATASTORE_MAX_ENTRIES = 512,
	DATASTORE_MAX_FIELD_NAME_SIZE = 256,
	DATASTORE_MAX_DATA_SIZE = 256
};

/* ---------- types */

struct datastore_entry
{
	char name[DATASTORE_MAX_FIELD_NAME_SIZE];
	char data[DATASTORE_MAX_DATA_SIZE];
	s_file_last_modification_date date;
};

struct datastore
{
	datastore_entry entry[DATASTORE_MAX_ENTRIES];
};

/* ---------- globals */

char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][k_maximum_filename_length];

/* ---------- public code */

void file_location_set_volume(short location, char const *volume_name)
{
	match_assert(THIS_FILE, 74, location>0 && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 75, strlen(file_location_volume_names[location])==0);
	match_assert(THIS_FILE, 76, strlen(volume_name)<k_maximum_filename_length);

	csstrnzcpy(file_location_volume_names[location], volume_name, NUMBEROF(file_location_volume_names[location]));
}

s_file_reference *file_reference_create(s_file_reference *reference, short location)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 89, info);
	match_assert(THIS_FILE, 90, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	csmemset(info, 0, sizeof(*reference));
	info->signature = FILE_REFERENCE_SIGNATURE;
	info->location = location;

	return reference;
}

s_file_reference *file_reference_create_from_path(s_file_reference *reference, char const *path, bool directory)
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

s_file_reference *file_reference_copy(s_file_reference *destination, s_file_reference const *source)
{
	csmemcpy(destination, source, sizeof(file_reference_info));

	return destination;
}

s_file_reference *file_reference_add_directory(s_file_reference *reference, char const *directory)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 133, directory);
	match_assert(THIS_FILE, 134, !TEST_BIT(info->flags, _has_filename_bit));

	file_path_add_name(info->path, directory);

	return reference;
}

s_file_reference *file_reference_remove_directory(s_file_reference *reference)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 146, !TEST_BIT(info->flags, _has_filename_bit));

	file_path_remove_name(info->path);

	return reference;
}

s_file_reference *file_reference_set_name(s_file_reference *reference, char const *name)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 159, name);

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		file_path_remove_name(info->path);
	}

	file_path_add_name(info->path, name);

	SET_BIT(info->flags, _has_filename_bit, true);

	return reference;
}

s_file_reference *file_reference_remove_name(s_file_reference *reference)
{
	file_reference_info *info = file_reference_get_info(reference);

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		file_path_remove_name(info->path);
		SET_BIT(info->flags, _has_filename_bit, false);
	}

	return reference;
}

short file_reference_get_location(s_file_reference const *reference)
{
	file_reference_info const *info = file_reference_get_info((s_file_reference *)reference);

	return info->location;
}

char *file_reference_get_fullpath(s_file_reference const *reference, char *full_path)
{
	file_reference_info const *info = file_reference_get_info((s_file_reference *)reference);

	file_location_get_full_path(info->location, info->path, full_path);

	return full_path;
}

char *file_reference_get_name(s_file_reference const *reference, unsigned long flags, char *name)
{
	file_reference_info const *info = file_reference_get_info((s_file_reference *)reference);
	char full_path[k_maximum_filename_length] = "";
	char *directory;
	char *parent_directory;
	char *filename;
	char *extension;

	match_assert(THIS_FILE, 219, name);
	match_assert(THIS_FILE, 220, VALID_BITS(info->flags, NUMBER_OF_NAME_FLAGS));
	match_assert(THIS_FILE, 221, flags);
	match_assert(THIS_FILE, 222, flags!=(FLAG(_name_directory_bit)|FLAG(_name_extension_bit)));
	match_assert(THIS_FILE, 223, !TEST_BIT(flags, _name_directory_bit) || !TEST_BIT(flags, _name_parent_directory_bit));

	file_location_get_full_path(info->location, info->path, full_path);
	file_path_split(full_path, &directory, &parent_directory, &filename, &extension, TEST_BIT(info->flags, _has_filename_bit));

	name[0] = '\0';

	if (TEST_BIT(flags, _name_directory_bit))
	{
		file_path_add_name(name, directory);
	}
	if (TEST_BIT(flags, _name_parent_directory_bit))
	{
		file_path_add_name(name, parent_directory);
	}
	if (TEST_BIT(flags, _name_filename_bit))
	{
		file_path_add_name(name, filename);
	}
	if (TEST_BIT(flags, _name_extension_bit))
	{
		file_path_add_extension(name, extension);
	}

	return name;
}

bool file_references_equal(s_file_reference const *reference0, s_file_reference const *reference1)
{
	file_reference_info const *info0 = file_reference_get_info((s_file_reference *)reference0);
	file_reference_info const *info1 = file_reference_get_info((s_file_reference *)reference1);
	bool equal = false;

	if (info0->location == info1->location && strcmp(info0->path, info1->path) == 0)
	{
		equal = true;
	}

	return equal;
}

long find_files(unsigned long flags, s_file_reference const *directory, long maximum_count, s_file_reference *references)
{
	s_find_file_data temp_find_file_data;
	long count = 0;

	match_assert(THIS_FILE, 292, maximum_count>0);
	match_assert(THIS_FILE, 293, references);

	find_files_start(&temp_find_file_data, flags, directory);

	while (count < maximum_count && find_files_next(&temp_find_file_data, &references[count], NULL))
	{
		count++;
	}

	find_files_end(&temp_find_file_data);

	return count;
}

bool file_is_readable(s_file_reference *reference, unsigned long *pErrorCode)
{
	bool readable = false;

	if (file_open(reference, FLAG(_permission_read_bit), pErrorCode))
	{
		file_close(reference);
		readable = true;
	}

	return readable;
}

void file_trim(s_file_reference *reference, long max_size)
{
	s_file_reference *file = reference;
	bool opened = false;
	bool success;
	void *buffer = match_malloc(THIS_FILE, 329, max_size);
	unsigned long file_error_code;
	unsigned long size;

	if (!buffer)
	{
		goto cleanup;
	}

	success = file_open(file, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &file_error_code);
	opened = success;
	if (!success)
	{
		goto cleanup;
	}

	size = file_get_eof(file);
	if (size > max_size)
	{
		success = file_set_position(file, size - max_size, false);
		if (!success)
		{
			goto cleanup;
		}

		success = file_read(file, max_size, false, buffer);
		if (!success)
		{
			goto cleanup;
		}

		success = file_set_position(file, 0, false);
		if (!success)
		{
			goto cleanup;
		}

		success = file_write(file, max_size, buffer);
		if (!success)
		{
			goto cleanup;
		}

		success = file_set_eof(file, max_size);
		if (!success)
		{
			goto cleanup;
		}
	}

cleanup:
	if (buffer)
	{
		match_free(THIS_FILE, 384, buffer);
	}

	if (file && opened)
	{
		file_close(file);
	}
}

void *file_read_into_memory_with_null_padding(s_file_reference *reference, unsigned long *size, unsigned long padding_size)
{
	void *buffer = NULL;
	unsigned long file_error_code;

	if (file_open(reference, FLAG(_permission_read_bit), &file_error_code))
	{
		unsigned long file_size = file_get_eof(reference);

		*size = file_size + padding_size;
		if (*size > 0)
		{
			buffer = match_malloc(THIS_FILE, 411, *size);
			if (buffer != NULL)
			{
				if (file_read(reference, file_size, false, buffer))
				{
					if (padding_size > 0)
					{
						csmemset(offset_pointer(buffer, file_size), 0, padding_size);
					}
				}
				else
				{
					match_free(THIS_FILE, 424, buffer);
					buffer = NULL;
				}
			}
		}

		file_close(reference);
	}
	else
	{
		*size = NONE;
	}

	return buffer;
}

void *file_read_into_memory(s_file_reference *reference, unsigned long *size)
{
	return file_read_into_memory_with_null_padding(reference, size, 0);
}

bool file_read_into_buffer(s_file_reference *reference, void *buffer, unsigned long size)
{
	bool success = false;
	unsigned long file_error_code;

	match_assert(THIS_FILE, 455, buffer);

	if (file_open(reference, FLAG(_permission_read_bit), &file_error_code))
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

void file_printf(s_file_reference *reference, char const *format, ...)
{
	va_list arglist;

	if (format)
	{
		va_start(arglist, format);
		file_vprintf(reference, format, arglist);
		va_end(arglist);
	}
}

void file_vprintf(s_file_reference *file, char const *format, char *args)
{
	if (format)
	{
		char buffer[1024];

		cvsnzprintf(buffer, NUMBEROF(buffer), NUMBEROF(buffer), format, args);
		file_write(file, strlen(buffer), buffer);
	}
}

void directory_create_or_delete_contents(char const *directory_name)
{
	s_file_reference directory;

	file_reference_create_from_path(&directory, directory_name, true);

	if (file_exists(&directory))
	{
		s_find_file_data temp_find_file_data;
		s_file_reference file;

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
	bool success = false;
	s_file_reference file_ref;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 558, NULL != file_name);
	match_assert(THIS_FILE, 559, NULL != field_name);
	match_assert(THIS_FILE, 560, '\0' != file_name[0]);
	match_assert(THIS_FILE, 561, '\0' != field_name[0]);
	match_assert(THIS_FILE, 562, length <= DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 563, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	length = MIN(length, DATASTORE_MAX_DATA_SIZE);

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
			match_free(THIS_FILE, 580, datastore);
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

			match_free(THIS_FILE, 607, datastore);
		}
	}

	return success;
}

bool datastore_write(char const *file_name, char const *field_name, long length, void const *data)
{
	bool success = false;
	s_file_reference file_ref;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 625, NULL != file_name);
	match_assert(THIS_FILE, 626, NULL != field_name);
	match_assert(THIS_FILE, 627, '\0' != file_name[0]);
	match_assert(THIS_FILE, 628, '\0' != field_name[0]);
	match_assert(THIS_FILE, 629, length <= DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 630, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	length = MIN(length, DATASTORE_MAX_DATA_SIZE);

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
			match_free(THIS_FILE, 647, datastore);
			datastore = NULL;
			datastore_size = 0;
			file_delete(&file_ref);
		}
	}

	if (datastore == NULL)
	{
		datastore = (struct datastore *)match_malloc(THIS_FILE, 658, sizeof(*datastore));
		if (datastore != NULL)
		{
			csmemset(datastore, 0, sizeof(*datastore));
		}
	}

	if (datastore != NULL)
	{
		unsigned long file_error_code;
		datastore_entry *found_entry = datastore->entry;
		long itr;

		for (itr = 0; itr < DATASTORE_MAX_ENTRIES; itr++)
		{
			if (datastore->entry[itr].name[0] == '\0' || strcmp(datastore->entry[itr].name, field_name) == 0)
			{
				found_entry = &datastore->entry[itr];
				break;
			}
			else if (file_compare_last_modification_dates(&found_entry->date, &datastore->entry[itr].date) > 0)
			{
				found_entry = &datastore->entry[itr];
			}
		}

		csstrnzcpy(found_entry->name, field_name, NUMBEROF(found_entry->name));
		csmemcpy(found_entry->data, data, length);
		get_current_file_time(&found_entry->date);
		success = true;

		if (!file_exists(&file_ref))
		{
			file_create(&file_ref);
		}

		if (file_open(&file_ref, FLAG(_permission_write_bit), &file_error_code))
		{
			file_write(&file_ref, sizeof(*datastore), datastore);
			file_close(&file_ref);
		}

		match_free(THIS_FILE, 702, datastore);
	}

	match_assert(THIS_FILE, 705, success);

	return success;
}

#ifdef DEBUG
file_reference_info *file_reference_get_info(s_file_reference *reference)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 718, info);
	match_assert(THIS_FILE, 719, info->signature==FILE_REFERENCE_SIGNATURE);
	match_assert(THIS_FILE, 720, VALID_BITS(info->flags, NUMBER_OF_REFERENCE_INFO_FLAGS));
	match_assert(THIS_FILE, 721, info->location>=NONE && info->location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	return info;
}
#endif

void file_create_parent_directories_if_not_present(s_file_reference *reference)
{
	csstrtok_data data;
	char *subdirectory;
	s_file_reference directory_reference;
	char buffer[k_maximum_filename_length];

	file_reference_create_from_path(&directory_reference, "", true);

#ifdef TAG_BUILD
	if (architect_get_root_directory(buffer, k_maximum_filename_length))
	{
		char directory[260];
		char *tags_directory;

		file_reference_get_name(reference, FLAG(_name_directory_bit), directory);
		tags_directory = strstr(directory, "\\tags\\");
		if (tags_directory)
		{
			strcat_s(buffer, k_maximum_filename_length, tags_directory);
		}
	}
	else
	{
		file_reference_get_name(reference, FLAG(_name_directory_bit), buffer);
	}
#else
	file_reference_get_name(reference, FLAG(_name_directory_bit), buffer);
#endif

	for (subdirectory = csstrtok(buffer, "\\", true, &data); subdirectory && *subdirectory; subdirectory = csstrtok(NULL, "\\", true, &data))
	{
		char directory_buffer[k_maximum_filename_length];

		csstrnzcpy(directory_buffer, subdirectory, sizeof(directory_buffer));
		csstrnzcat(directory_buffer, "\\", sizeof(directory_buffer));
		file_reference_add_directory(&directory_reference, directory_buffer);

		if (!file_exists(&directory_reference))
		{
			file_create(&directory_reference);
		}
	}
}
