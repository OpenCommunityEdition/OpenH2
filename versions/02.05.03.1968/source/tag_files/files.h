#ifndef __FILES_H__
#define __FILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_FILENAME_LENGTH = 255,
	k_maximum_filename_length = MAXIMUM_FILENAME_LENGTH + 1
};

enum
{
	_permission_read_bit = 0,
	_permission_write_bit,
	_permission_append_bit,
	NUMBER_OF_PERMISSION_FLAGS
};

enum
{
	FILE_REFERENCE_SIZE = 272,
	FIND_FILE_DATA_SIZE = 648
};

enum
{
	_file_reference_application_relative = 0,
	_file_reference_cd_relative,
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

/* ---------- types */

struct file_reference
{
	char data[FILE_REFERENCE_SIZE];
};

/* The start of an file_reference. */
struct file_reference_info
{
	unsigned long signature;
	word flags;
	short location;
	char path[MAXIMUM_FILENAME_LENGTH + 1];
};

struct file_handle
{
	void *handle;
};

struct find_file_data
{
	char data[FIND_FILE_DATA_SIZE];
};

struct file_last_modification_date
{
	char data[8];
};

/* ---------- prototypes */

bool file_location_is_valid(short location);
bool file_set_writeable(file_reference *file, bool writeable);
bool file_delete(file_reference *file);
bool file_exists(file_reference const *file);
bool file_rename(file_reference *file, char const *name);
bool file_is_directory(file_reference const *file);
unsigned long file_get_position(file_reference const *file);
bool file_set_position(file_reference *file, unsigned long position, bool silent);
unsigned long file_get_eof(file_reference const *file);
bool file_set_eof(file_reference *file, unsigned long position);
bool file_read(file_reference *file, unsigned long count, bool silent, void *buffer);
bool file_write(file_reference *file, unsigned long count, void const *buffer);
bool file_read_from_position(file_reference *file, unsigned long position, unsigned long count, bool silent, void *buffer);
bool file_write_to_position(file_reference *file, unsigned long position, unsigned long count, void const *buffer);
bool file_get_last_modification_date(file_reference const *file, file_last_modification_date *date);
int file_compare_last_modification_dates(file_last_modification_date *date1, file_last_modification_date *date2);
void get_current_file_time(file_last_modification_date *date);
bool file_get_size(file_reference const *file, unsigned long *size);
void find_files_start(find_file_data *out_find_file_data, unsigned long flags, file_reference const *directory);
void find_files_end(find_file_data *in_find_file_data);
bool find_files_next(find_file_data *in_find_file_data, file_reference *file, file_last_modification_date *date);
void file_path_add_name(char *path, char const *name);
void file_path_add_extension(char *path, char const *extension);
void file_path_remove_name(char *path);
void file_path_split(char *path, char **directory, char **parent_directory, char **filename, char **extension, bool has_filename);
void file_location_get_full_path(short location, char const *path, char *full_path);
bool file_read_only(file_reference const *file);
void file_activity_debug_render(void);
void file_location_set_volume(short location, char const *volume_name);
file_reference *file_reference_create(file_reference *reference, short location);
file_reference *file_reference_create_from_path(file_reference *reference, char const *path, bool directory);
file_reference *file_reference_copy(file_reference *destination, file_reference const *source);
file_reference *file_reference_add_directory(file_reference *reference, char const *directory);
file_reference *file_reference_remove_directory(file_reference *reference);
file_reference *file_reference_set_name(file_reference *reference, char const *name);
file_reference *file_reference_remove_name(file_reference *reference);
short file_reference_get_location(file_reference const *reference);
char *file_reference_get_fullpath(file_reference const *reference, char *full_path);
char *file_reference_get_name(file_reference const *reference, unsigned long flags, char *name);
bool file_references_equal(file_reference const *reference0, file_reference const *reference1);
long find_files(unsigned long flags, file_reference const *directory, long maximum_count, file_reference *references);
bool file_is_readable(file_reference *reference, unsigned long *pErrorCode);
void *file_read_into_memory(file_reference *reference, unsigned long *size);
bool file_read_into_buffer(file_reference *reference, void *buffer, unsigned long size);
void directory_create_or_delete_contents(char const *directory_name);
bool datastore_read(char const *file_name, char const *field_name, long length, void *data);
bool datastore_write(char const *file_name, char const *field_name, long length, void const *data);
#ifdef DEBUG
file_reference_info *file_reference_get_info(file_reference *reference);
#else
#define file_reference_get_info(reference) ((file_reference_info *)(reference))
#endif
void file_create_parent_directories_if_not_present(file_reference *reference);
bool file_create(file_reference *file);
bool file_open(file_reference *file, unsigned long flags, unsigned long *pErrorCode);
bool file_close(file_reference *file);
void file_printf(file_reference *reference, char *format, ...);

/* ---------- globals */

extern char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][MAXIMUM_FILENAME_LENGTH + 1];

/* ---------- inline code */

inline void invalidate_file_handle(file_handle *file)
{
	file->handle = (void *)NONE;
}

inline bool file_handle_is_valid(file_handle file)
{
	return file.handle != (void *)NONE;
}

#endif // __FILES_H__
