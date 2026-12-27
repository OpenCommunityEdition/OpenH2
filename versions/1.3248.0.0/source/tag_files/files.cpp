#include "tag_files/files.h"

extern "C" char *strchr(char *string, int character);

#define strlen strlen_debug
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\files.cpp"

/* ---------- globals */

char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][k_maximum_filename_length];

struct csstrtok_data
{
	char *next_string;
};

char *csstrtok(char *s, char const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data);
char *csstrnzcat(char *destination, char const *source, size_t size);
void *debug_malloc(size_t size, long alignment_bits, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *file, long line);

#define match_malloc(file, line, size) debug_malloc(size, 0, file, line, NULL, NULL, NULL)
#define match_free(file, line, pointer) debug_free(pointer, file, line)

/* ---------- public code */

void file_location_set_volume(short location, char const *volume_name)
{
	match_assert(THIS_FILE, 77, location>_file_reference_application_relative && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 78, location != _file_reference_absolute);
	match_assert(THIS_FILE, 79, strlen(file_location_volume_names[location])==0);
	match_assert(THIS_FILE, 80, strlen(volume_name)<k_maximum_filename_length);

	csstrnzcpy(file_location_volume_names[location], volume_name, NUMBEROF(file_location_volume_names[location]));
}

s_file_reference *file_reference_create(s_file_reference *reference, short location)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 93, info);
	match_assert(THIS_FILE, 94, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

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

s_file_reference *file_reference_create_from_absolute_path(s_file_reference *reference, char const *path, bool directory)
{
	file_reference_create(reference, _file_reference_absolute);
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

	match_assert(THIS_FILE, 156, directory);
	match_assert(THIS_FILE, 157, !TEST_BIT(info->flags, _has_filename_bit));

	file_path_add_name(info->path, directory);

	return reference;
}

s_file_reference *file_reference_remove_directory(s_file_reference *reference)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 169, !TEST_BIT(info->flags, _has_filename_bit));

	file_path_remove_name(info->path);

	return reference;
}

s_file_reference *file_reference_set_name(s_file_reference *reference, char const *name)
{
	file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 182, name);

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

	match_assert(THIS_FILE, 242, name);
	match_assert(THIS_FILE, 243, VALID_BITS(info->flags, NUMBER_OF_NAME_FLAGS));
	match_assert(THIS_FILE, 244, flags);
	match_assert(THIS_FILE, 245, flags!=(FLAG(_name_directory_bit)|FLAG(_name_extension_bit)));
	match_assert(THIS_FILE, 246, !TEST_BIT(flags, _name_directory_bit) || !TEST_BIT(flags, _name_parent_directory_bit));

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

	if (info0->location == info1->location && strcmp_debug(info0->path, info1->path) == 0)
	{
		equal = true;
	}

	return equal;
}

long find_files(unsigned long flags, s_file_reference const *directory, long maximum_count, s_file_reference *references)
{
	s_find_file_data temp_find_file_data;
	long count = 0;

	match_assert(THIS_FILE, 315, maximum_count>0);
	match_assert(THIS_FILE, 316, references);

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
	void *buffer = match_malloc(THIS_FILE, 352, max_size);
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
		match_free(THIS_FILE, 407, buffer);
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
			buffer = match_malloc(THIS_FILE, 434, *size);
			if (buffer != NULL)
			{
				if (file_read(reference, file_size, false, buffer))
				{
					if (padding_size > 0)
					{
						csmemset((byte *)buffer + file_size, 0, padding_size);
					}
				}
				else
				{
					match_free(THIS_FILE, 447, buffer);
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

	match_assert(THIS_FILE, 478, buffer);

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
		file_write(file, (unsigned long)strlen_debug(buffer), buffer);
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

file_reference_info *file_reference_get_info(s_file_reference *reference)
{
	file_reference_info *info = (file_reference_info *)reference;

	match_assert(THIS_FILE, 634, info);
	match_assert(THIS_FILE, 635, info->signature==FILE_REFERENCE_SIGNATURE);
	match_assert(THIS_FILE, 636, VALID_BITS(info->flags, NUMBER_OF_REFERENCE_INFO_FLAGS));
	match_assert(THIS_FILE, 637, info->location>=NONE && info->location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	return info;
}

void file_create_parent_directories_if_not_present(s_file_reference *reference)
{
	csstrtok_data data;
	char *subdirectory;
	s_file_reference directory_reference;
	char buffer[k_maximum_filename_length];

	file_reference_create_from_path(&directory_reference, "", true);

	file_reference_get_name(reference, FLAG(_name_directory_bit), buffer);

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

// Names inferred from the path operations and assertion text.
bool path_add_trailing_directory_character(char *path, char directory_character)
{
	match_assert(THIS_FILE, 560, path);
	match_assert(THIS_FILE, 561, directory_character==FILE_DIRECTORY_CHARACTER||directory_character==TAG_FILE_DIRECTORY_CHARACTER);

	size_t length = strlen(path);
	if (length > 0 && length < k_maximum_filename_length && path[length - 1] != directory_character)
	{
		path[length] = directory_character;
		path[length + 1] = '\0';
		return true;
	}

	return false;
}

bool path_replace_directory_character(char *path, char find_character, char replace_character)
{
	match_assert(THIS_FILE, 609, path);
	match_assert(THIS_FILE, 610, find_character=='/'||find_character=='\\');
	match_assert(THIS_FILE, 611, replace_character=='/'||replace_character=='\\');

	if (find_character != replace_character)
	{
		char *current = strchr(path, find_character);
		if (current)
		{
			do
			{
				*current = replace_character;
				current = strchr(current, find_character);
			} while (current);

			return true;
		}
	}

	return false;
}

// The original tests the upper bound only and assumes a nonempty path.
bool path_strip_trailing_directory_character(char *path, char directory_character)
{
	match_assert(THIS_FILE, 585, path);
	match_assert(THIS_FILE, 586, directory_character==FILE_DIRECTORY_CHARACTER||directory_character==TAG_FILE_DIRECTORY_CHARACTER);

	size_t length = strlen(path);
	if (length <= k_maximum_filename_length && path[length - 1] == directory_character)
	{
		path[length - 1] = '\0';
		return true;
	}

	return false;
}
