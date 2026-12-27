#ifndef __FILES_H__
#define __FILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_BIT(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define VALID_BITS(flags, count) (!((count) < SIZEOF_BITS(flags) && (count) > 0 && (((flags) >> ((count) ? (count) - 1 : 0)) >> 1) != 0))

/* ---------- constants */

enum
{
	k_maximum_filename_length = 256,
	FILE_DIRECTORY_CHARACTER = '\\',
	TAG_FILE_DIRECTORY_CHARACTER = '\\'
};

enum
{
	_permission_read_bit = 0,
	_permission_write_bit,
	_permission_write_append_bit,
	_permission_write_allow_read_bit,
	NUMBER_OF_PERMISSION_FLAGS
};

enum
{
	FILE_REFERENCE_SIZE = 280,
	FIND_FILE_DATA_SIZE = 1240
};

enum
{
	_file_reference_application_relative = 0,
	_file_reference_cd_relative,
	_file_reference_absolute,
	NUMBER_OF_FILE_REFERENCE_LOCATIONS
};

enum
{
	FILE_REFERENCE_SIGNATURE = 'filo'
};

enum
{
	_has_filename_bit = 0,
	NUMBER_OF_REFERENCE_INFO_FLAGS
};

enum
{
	_name_directory_bit = 0,
	_name_parent_directory_bit,
	_name_filename_bit,
	_name_extension_bit,
	NUMBER_OF_NAME_FLAGS
};

enum
{
	_find_files_recursive_bit = 0,
	_find_files_enumerate_directories_bit,
	_find_files_enumerate_files_with_directories_bit,
	NUMBER_OF_FIND_FILES_FLAGS
};

enum
{
	_file_open_silent_bit = NUMBER_OF_PERMISSION_FLAGS,
	_file_open_temporary_bit,
	_file_open_delete_on_close_bit,
	_file_open_random_access_bit,
	_file_open_sequential_scan_bit,
	_file_open_truncate_existing_bit,
	NUMBER_OF_FILE_OPEN_FLAGS
};

enum
{
	_file_open_ok = 0,
	_file_open_no_exist,
	_file_open_access_denied,
	_file_open_bad_path,
	_file_open_bad_drive,
	_file_open_sharing_violation,
	_file_open_unknown_error,
	NUMBER_OF_FILE_OPEN_ERROR_FLAGS
};

enum e_file_timer_type
{
	_file_timer_type_create = 0,
	_file_timer_type_set_writeable,
	_file_timer_type_set_hidden,
	_file_timer_type_delete,
	_file_timer_type_exists,
	_file_timer_type_rename,
	_file_timer_type_copy_to,
	_file_timer_type_open,
	_file_timer_type_close,
	_file_timer_type_set_position,
	_file_timer_type_get_eof,
	_file_timer_type_set_eof,
	_file_timer_type_read,
	_file_timer_type_between_reads,
	_file_timer_type_write,
	_file_timer_type_get_last_modification_date,
	_file_timer_type_get_size,
	_file_timer_type_read_only,
	k_number_of_file_timer_types
};

/* ---------- types */

struct s_file_reference
{
	char data[FILE_REFERENCE_SIZE];
};

/* The start of an s_file_reference. */
struct file_reference_info
{
	unsigned long signature;
	word flags;
	short location;
	char path[k_maximum_filename_length];
};

struct s_file_handle
{
	void *handle;
};

struct s_find_file_data
{
	char data[FIND_FILE_DATA_SIZE];
};

struct s_file_last_modification_date
{
	char data[8];
};

/* An assert spells it like this. */
typedef s_file_last_modification_date file_last_modification_date;

/* ---------- prototypes */

bool file_location_is_valid(short location);
bool file_set_writeable(s_file_reference *file, bool writeable);
bool file_set_hidden(s_file_reference *file, bool hidden);
bool file_delete(s_file_reference *file);
bool file_exists(s_file_reference const *file);
bool file_rename(s_file_reference *file, char const *name);
bool file_copy_to(s_file_reference const *source_file, s_file_reference const *destination_file, bool overwrite);
bool file_is_directory(s_file_reference const *file);
unsigned long file_get_position(s_file_reference const *file);
bool file_set_position(s_file_reference *file, unsigned long position, bool silent);
unsigned long file_get_eof(s_file_reference const *file);
bool file_set_eof(s_file_reference *file, unsigned long position);
bool file_read(s_file_reference *file, unsigned long count, bool silent, void *buffer);
bool file_write(s_file_reference *file, unsigned long count, void const *buffer);
bool file_read_from_position(s_file_reference *file, unsigned long position, unsigned long count, bool silent, void *buffer);
bool file_write_to_position(s_file_reference *file, unsigned long position, unsigned long count, void const *buffer);
bool file_get_last_modification_date(s_file_reference const *file, s_file_last_modification_date *date);
int file_compare_last_modification_dates(s_file_last_modification_date const *date1, s_file_last_modification_date const *date2);
void get_current_file_time(s_file_last_modification_date *date);
bool file_get_size(s_file_reference const *file, unsigned long *size);
void find_files_start(s_find_file_data *out_find_file_data, unsigned long flags, s_file_reference const *directory);
void find_files_start_with_search_spec(s_find_file_data *out_find_file_data, unsigned long flags, s_file_reference const *directory, char const *search_spec);
void find_files_end(s_find_file_data *in_find_file_data);
bool find_files_next(s_find_file_data *in_find_file_data, s_file_reference *file, s_file_last_modification_date *date);
void file_path_add_name(char *path, char const *name);
void file_path_add_extension(char *path, char const *extension);
void file_path_remove_name(char *out_path);
void file_path_split(char *path, char **directory, char **parent_directory, char **filename, char **extension, bool has_filename);
void file_location_get_full_path(short location, char const *path, char *full_path);
bool file_read_only(s_file_reference const *file);
bool file_reference_create_temporary(s_file_reference *out_file);
bool file_reference_create_temporary_from_path(s_file_reference *out_file, char const *path);
void file_activity_debug_render(void);
__int64 file_timer_cycles_per_second(void);
__int64 file_timer_query(e_file_timer_type timer);
bool string_is_absolute_path(char const *string);
void file_location_set_volume(short location, char const *volume_name);
s_file_reference *file_reference_create(s_file_reference *reference, short location);
s_file_reference *file_reference_create_from_path(s_file_reference *reference, char const *path, bool directory);
s_file_reference *file_reference_create_from_absolute_path(s_file_reference *reference, char const *path, bool directory);
s_file_reference *file_reference_copy(s_file_reference *destination, s_file_reference const *source);
s_file_reference *file_reference_add_directory(s_file_reference *reference, char const *directory);
s_file_reference *file_reference_remove_directory(s_file_reference *reference);
s_file_reference *file_reference_set_name(s_file_reference *reference, char const *name);
s_file_reference *file_reference_remove_name(s_file_reference *reference);
short file_reference_get_location(s_file_reference const *reference);
char *file_reference_get_fullpath(s_file_reference const *reference, char *full_path);
char *file_reference_get_name(s_file_reference const *reference, unsigned long flags, char *name);
bool file_references_equal(s_file_reference const *reference0, s_file_reference const *reference1);
long find_files(unsigned long flags, s_file_reference const *directory, long maximum_count, s_file_reference *references);
bool file_is_readable(s_file_reference *reference, unsigned long *pErrorCode);
void file_trim(s_file_reference *reference, long max_size);
void *file_read_into_memory_with_null_padding(s_file_reference *reference, unsigned long *size, unsigned long padding_size);
void *file_read_into_memory(s_file_reference *reference, unsigned long *size);
bool file_read_into_buffer(s_file_reference *reference, void *buffer, unsigned long size);
void file_vprintf(s_file_reference *file, char const *format, char *args);
void directory_create_or_delete_contents(char const *directory_name);
bool datastore_read(char const *file_name, char const *field_name, long length, void *data);
bool datastore_write(char const *file_name, char const *field_name, long length, void const *data);
file_reference_info *file_reference_get_info(s_file_reference *reference);

void file_create_parent_directories_if_not_present(s_file_reference *reference);
bool file_create(s_file_reference *file);
bool file_open(s_file_reference *file, unsigned long flags, unsigned long *pErrorCode);
bool file_close(s_file_reference *file);
void file_printf(s_file_reference *reference, char const *format, ...);

bool path_add_trailing_directory_character(char *path, char directory_character);
bool path_replace_directory_character(char *path, char find_character, char replace_character);
bool path_strip_trailing_directory_character(char *path, char directory_character);

/* ---------- globals */

extern char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][k_maximum_filename_length];

/* ---------- inline code */

inline void invalidate_file_handle(s_file_handle *file)
{
	file->handle = (void *)NONE;
}

inline bool file_handle_is_valid(s_file_handle file)
{
	return file.handle != (void *)NONE;
}

inline char *file_reference_get_path(s_file_reference const *reference, char *path)
{
	return file_reference_get_name(reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path);
}

inline char *file_reference_get_filename(s_file_reference const *reference, char *name)
{
	return file_reference_get_name(reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
}

inline char *file_reference_get_directory(s_file_reference const *reference, char *directory)
{
	return file_reference_get_name(reference, FLAG(_name_directory_bit), directory);
}

inline char *file_reference_get_parent_directory(s_file_reference const *reference, char *directory)
{
	return file_reference_get_name(reference, FLAG(_name_parent_directory_bit), directory);
}

#endif // __FILES_H__
