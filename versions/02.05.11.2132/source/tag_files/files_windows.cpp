/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/files.h"

#include <ctype.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\files_windows.cpp"

enum
{
	DIRECTORY_SEPARATOR = '\\',
	EXTENSION_SEPARATOR = '.',
	DRIVE_NAME_LENGTH = 4,
	MAXIMUM_SEARCH_DEPTH = 16
};

/* an assert spells it like this */
enum
{
	has_filename_bit = _has_filename_bit
};

enum
{
	_file_attribute_readonly_bit = 0
};

/* ---------- types */

struct s_windows_file_reference_info :
	file_reference_info
{
	HANDLE file_handle;
	unsigned long file_location;
};

struct find_files_state
{
	unsigned long flags;
	short depth;
	short location;
	char path[MAXIMUM_FILENAME_LENGTH + 1];
	HANDLE handles[MAXIMUM_SEARCH_DEPTH];
	WIN32_FIND_DATA data;
};

/* ---------- prototypes */

static void file_error(char const *function_name, file_reference const *file);

/* ---------- globals */

#ifndef _XBOX
static char file_last_cd_drive_name[DRIVE_NAME_LENGTH] = "?:\\";
#endif

/* ---------- code */

bool file_location_is_valid(short location)
{
#ifdef _XBOX
	return true;
#else
	bool valid = false;

	match_assert(THIS_FILE, 119, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 120, location<=_file_reference_application_relative || strlen(file_location_volume_names[location])>0);

	if (location > _file_reference_application_relative)
	{
		char location_volume_name_copy[MAXIMUM_FILENAME_LENGTH + 1] = "";
		char drive_name[DRIVE_NAME_LENGTH] = "?:\\";
		unsigned long logical_drives;
		short drive_index;

		strcpy(location_volume_name_copy, file_location_volume_names[location]);
		csstrlwr(location_volume_name_copy);
		logical_drives = GetLogicalDrives();

		for (drive_index = 0; drive_index <= 'Z' - 'A'; drive_index++)
		{
			drive_name[0] = 'A' + drive_index;

			if (TEST_FLAG(logical_drives, drive_index) && GetDriveType(drive_name) == DRIVE_CDROM)
			{
				char drive_volume_name[MAXIMUM_FILENAME_LENGTH + 1] = "";

				if (GetVolumeInformation(drive_name, drive_volume_name, MAXIMUM_FILENAME_LENGTH, NULL, NULL, NULL, NULL, 0))
				{
					csstrlwr(drive_volume_name);

					if (strcmp(location_volume_name_copy, drive_volume_name) == 0)
					{
						file_last_cd_drive_name[0] = drive_name[0];
						valid = true;
						break;
					}
				}
			}
		}
	}
	else
	{
		valid = true;
	}

	return valid;
#endif
}

bool file_create(file_reference *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		HANDLE file_handle = CreateFile(full_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file_handle);
			success = true;
		}
	}
	else if (CreateDirectory(full_path, NULL))
	{
		success = true;
	}

	if (!success)
	{
		file_error("file_create", file);
	}

	return success;
}

bool file_set_writeable(file_reference *file, bool writeable)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		unsigned long file_attributes = GetFileAttributes(full_path);

		if (file_attributes != NONE)
		{
			SET_FLAG(file_attributes, _file_attribute_readonly_bit, !writeable);

			if (SetFileAttributes(full_path, file_attributes))
			{
				success = true;
			}
		}
	}
	else
	{
		success = true;
	}

	if (!success)
	{
		file_error("file_set_writeable", file);
	}

	return success;
}

bool file_delete(file_reference *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		if (SetFileAttributes(full_path, FILE_ATTRIBUTE_NORMAL) && DeleteFile(full_path))
		{
			success = true;
		}
	}
	else if (RemoveDirectory(full_path))
	{
		success = true;
	}

	if (!success)
	{
		file_error("file_delete", file);
	}

	return success;
}

bool file_exists(file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributes(full_path) != NONE)
	{
		success = true;
	}
	else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
	{
		file_error("file_exists", file);
	}

	return success;
}

bool file_rename(file_reference *file, char const *name)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char old_full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	char new_full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, old_full_path);
	strcpy(new_full_path, old_full_path);
	file_path_remove_name(new_full_path);
	file_path_add_name(new_full_path, name);

	if (MoveFile(old_full_path, new_full_path))
	{
		file_path_remove_name(info->path);
		file_path_add_name(info->path, name);
		success = true;
	}

	return success;
}

bool file_is_directory(file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);

	return !TEST_FLAG(info->flags, _has_filename_bit);
}

bool file_open(file_reference *file, unsigned long flags, unsigned long *pErrorCode)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	unsigned long permission = 0;
	unsigned long share_mode = 0;
	HANDLE file_handle;
	bool success = false;

	*pErrorCode = _file_open_ok;

	match_assert(THIS_FILE, 340, VALID_FLAGS(flags, NUMBER_OF_FILE_OPEN_FLAGS));
	match_assert(THIS_FILE, 341, flags & (FLAG(_permission_read_bit)|FLAG(_permission_write_bit)));
	match_assert(THIS_FILE, 342, TEST_FLAG(flags, _permission_write_bit) || !TEST_FLAG(flags, _permission_append_bit));

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(flags, _permission_read_bit))
	{
		permission |= GENERIC_READ;
	}

	if (TEST_FLAG(flags, _permission_write_bit))
	{
		permission |= GENERIC_WRITE;
	}
	else
	{
		share_mode = FILE_SHARE_READ;
	}

	file_handle = CreateFile(full_path, permission, share_mode, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file_handle == INVALID_HANDLE_VALUE)
	{
		unsigned long last_error = GetLastError();

		switch (last_error)
		{
		case ERROR_FILE_NOT_FOUND:
			*pErrorCode = _file_open_no_exist;
			break;
		case ERROR_PATH_NOT_FOUND:
			*pErrorCode = _file_open_bad_path;
			break;
		case ERROR_INVALID_DRIVE:
			*pErrorCode = _file_open_bad_drive;
			break;
		case ERROR_ACCESS_DENIED:
			*pErrorCode = _file_open_access_denied;
			break;
		case ERROR_SHARING_VIOLATION:
			*pErrorCode = _file_open_sharing_violation;
			break;
		default:
			match_vwarn(THIS_FILE, 384, false, "unknown file error");
			*pErrorCode = _file_open_unknown_error;
			break;
		}
	}
	else
	{
		info->file_handle = file_handle;
		info->file_location = 0;
		success = true;
	}

	if (success && TEST_FLAG(flags, _permission_append_bit))
	{
		info->file_location = SetFilePointer(info->file_handle, 0, NULL, FILE_END);

		if (info->file_location == INVALID_SET_FILE_POINTER)
		{
			CloseHandle(info->file_handle);
			info->file_handle = NULL;
			info->file_location = 0;
			success = false;
		}
	}

	if (!success && !TEST_FLAG(flags, _file_open_silent_bit))
	{
		file_error("file_open", file);
	}

	return success;
}

bool file_close(file_reference *file)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	bool success = false;

	if (CloseHandle(info->file_handle))
	{
		info->file_handle = NULL;
		info->file_location = 0;
		success = true;
	}

	if (!success)
	{
		file_error("file_close", file);
	}

	return success;
}

unsigned long file_get_position(file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);

	return info->file_location;
}

bool file_set_position(file_reference *file, unsigned long position, bool silent)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	bool success;

	if (info->file_location == position)
	{
		success = true;
	}
	else
	{
		info->file_location = SetFilePointer(info->file_handle, position, NULL, FILE_BEGIN);
		success = info->file_location != INVALID_SET_FILE_POINTER;

		if (!success && !silent)
		{
			file_error("file_set_position", file);
		}
	}

	return success;
}

unsigned long file_get_eof(file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	unsigned long file_length = GetFileSize(info->file_handle, NULL);

	if (file_length == INVALID_FILE_SIZE)
	{
		file_error("file_get_eof", file);
	}

	return file_length;
}

bool file_set_eof(file_reference *file, unsigned long position)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	bool success = file_set_position(file, position, false) && SetEndOfFile(info->file_handle);

	if (!success)
	{
		file_error("file_set_eof", file);
	}

	return success;
}

bool file_read(file_reference *file, unsigned long count, bool silent, void *buffer)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_read;
	bool success = false;

	match_assert(THIS_FILE, 497, buffer);

	if (ReadFile(info->file_handle, buffer, count, &bytes_read, NULL))
	{
		if (bytes_read == count)
		{
			success = true;
		}
		else
		{
			SetLastError(ERROR_HANDLE_EOF);
		}
	}

	info->file_location += bytes_read;

	if (!success && !silent)
	{
		file_error("file_read", file);
	}

	return success;
}

bool file_write(file_reference *file, unsigned long count, void const *buffer)
{
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_written;
	bool success = false;

	match_assert(THIS_FILE, 527, buffer);

	if (WriteFile(info->file_handle, buffer, count, &bytes_written, NULL) && bytes_written == count)
	{
		success = true;
	}

	info->file_location += bytes_written;

	if (!success)
	{
		file_error("file_write", file);
	}

	return success;
}

bool file_read_from_position(file_reference *file, unsigned long position, unsigned long count, bool silent, void *buffer)
{
	return file_set_position(file, position, silent) && file_read(file, count, silent, buffer);
}

bool file_write_to_position(file_reference *file, unsigned long position, unsigned long count, void const *buffer)
{
	return file_set_position(file, position, false) && file_write(file, count, buffer);
}

bool file_get_last_modification_date(file_reference const *file, file_last_modification_date *date)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	csmemset(date, 0, sizeof(*date));
	match_assert(THIS_FILE, 571, sizeof(file_last_modification_date)<=sizeof(FILETIME));
	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributesEx(full_path, GetFileExInfoStandard, &data))
	{
		csmemcpy(date, &data.ftLastWriteTime, sizeof(*date));
		success = true;
	}

	if (!success)
	{
		file_error("file_get_last_modification_date", file);
	}

	return true;
}

int file_compare_last_modification_dates(file_last_modification_date *date1, file_last_modification_date *date2)
{
	FILETIME *file_time_1 = (FILETIME *)date1;
	FILETIME *file_time_2 = (FILETIME *)date2;
	int result;

	match_assert(THIS_FILE, 594, date1 != NULL);
	match_assert(THIS_FILE, 595, date2 != NULL);

	if (file_time_1->dwHighDateTime < file_time_2->dwHighDateTime)
	{
		result = -1;
	}
	else if (file_time_1->dwHighDateTime > file_time_2->dwHighDateTime)
	{
		result = 1;
	}
	else if (file_time_1->dwLowDateTime < file_time_2->dwLowDateTime)
	{
		result = -1;
	}
	else if (file_time_1->dwLowDateTime > file_time_2->dwLowDateTime)
	{
		result = 1;
	}
	else
	{
		result = 0;
	}

	return result;
}

void get_current_file_time(file_last_modification_date *date)
{
	FILETIME file_time;

	GetSystemTimeAsFileTime(&file_time);
	csmemcpy(date, &file_time, sizeof(*date));
}

bool file_get_size(file_reference const *file, unsigned long *size)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	match_assert(THIS_FILE, 646, size);

	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributesEx(full_path, GetFileExInfoStandard, &data))
	{
		*size = data.nFileSizeLow;
		success = true;
	}

	if (!success)
	{
		file_error("file_get_size", file);
	}

	return success;
}

void find_files_start(find_file_data *out_find_file_data, unsigned long flags, file_reference const *directory)
{
	find_files_state *active_find_file_state = (find_files_state *)out_find_file_data;
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)directory);

	match_assert(THIS_FILE, 670, VALID_FLAGS(flags, NUMBER_OF_FIND_FILES_FLAGS));
	match_assert(THIS_FILE, 671, !TEST_FLAG(info->flags, has_filename_bit));

	if (TEST_FLAG(flags, _find_files_enumerate_directories_bit) && TEST_FLAG(flags, _find_files_recursive_bit))
	{
		match_vassert(THIS_FILE, 675, false, "find_files does not support enumerating directories recursively");
	}

	for (long depth_index = 0; depth_index < NUMBEROF(active_find_file_state->handles); depth_index++)
	{
		active_find_file_state->handles[depth_index] = INVALID_HANDLE_VALUE;
	}

	active_find_file_state->flags = flags;
	active_find_file_state->depth = 0;
	active_find_file_state->location = info->location;
	strcpy(active_find_file_state->path, info->path);
}

void find_files_end(find_file_data *in_find_file_data)
{
	find_files_state *active_find_file_state = (find_files_state *)in_find_file_data;
	short depth = active_find_file_state->depth;
	HANDLE *handles = active_find_file_state->handles;

	while (depth >= 0)
	{
		if (handles[depth] != INVALID_HANDLE_VALUE)
		{
			FindClose(handles[depth]);
			handles[depth] = INVALID_HANDLE_VALUE;
		}

		depth -= 1;
	}
}

bool find_files_next(find_file_data *in_find_file_data, file_reference *file, file_last_modification_date *date)
{
	find_files_state *active_find_file_state = (find_files_state *)in_find_file_data;
	short depth = active_find_file_state->depth;
	char *path = active_find_file_state->path;
	HANDLE *handles = active_find_file_state->handles;
	WIN32_FIND_DATA *data = &active_find_file_state->data;
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	bool success = false;

	while (depth >= 0)
	{
		if (handles[depth] == INVALID_HANDLE_VALUE)
		{
			file_location_get_full_path(active_find_file_state->location, path, full_path);
			file_path_add_name(full_path, "*.*");
			handles[depth] = FindFirstFile(full_path, data);

			if (handles[depth] == INVALID_HANDLE_VALUE)
			{
				file_path_remove_name(path);
				depth -= 1;
				continue;
			}
		}
		else if (!FindNextFile(handles[depth], data))
		{
			FindClose(handles[depth]);
			handles[depth] = INVALID_HANDLE_VALUE;
			file_path_remove_name(path);
			depth -= 1;
			continue;
		}

		if (data->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (strcmp(data->cFileName, ".") != 0 && strcmp(data->cFileName, "..") != 0)
			{
				if (TEST_FLAG(active_find_file_state->flags, _find_files_enumerate_directories_bit))
				{
					file_reference_create(file, active_find_file_state->location);
					file_reference_add_directory(file, path);
					file_reference_add_directory(file, data->cFileName);

					if (date)
					{
						csmemcpy(date, &data->ftLastWriteTime, sizeof(*date));
					}

					success = true;
					break;
				}
				else if (TEST_FLAG(active_find_file_state->flags, _find_files_recursive_bit))
				{
					if (!TEST_FLAG(active_find_file_state->flags, _find_files_enumerate_directories_bit))
					{
						file_path_add_name(path, data->cFileName);
					}

					depth += 1;
				}
			}
		}
		else if (TEST_FLAG(active_find_file_state->flags, _find_files_enumerate_files_with_directories_bit) || !TEST_FLAG(active_find_file_state->flags, _find_files_enumerate_directories_bit))
		{
			file_reference_create(file, active_find_file_state->location);
			file_reference_add_directory(file, path);
			file_reference_set_name(file, data->cFileName);

			if (date)
			{
				csmemcpy(date, &data->ftLastWriteTime, sizeof(*date));
			}

			success = true;
			break;
		}
	}

	active_find_file_state->depth = depth;

	return success;
}

void file_path_add_name(char *path, char const *name)
{
	if (name[0] != '\0')
	{
		unsigned long dwPathLen = strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 816, dwPathLen+1+strlen(name)<=MAXIMUM_FILENAME_LENGTH);
		path_end = path + dwPathLen;

		if (path_end != path && *(path_end - 1) != DIRECTORY_SEPARATOR)
		{
			*path_end++ = DIRECTORY_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy(path_end, name, MAXIMUM_FILENAME_LENGTH - dwPathLen);
		path[MAXIMUM_FILENAME_LENGTH] = '\0';
	}
}

void file_path_add_extension(char *path, char const *extension)
{
	if (extension[0] != '\0')
	{
		unsigned long dwPathLen = strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 841, dwPathLen+1+strlen(extension)<=MAXIMUM_FILENAME_LENGTH);
		path_end = path + dwPathLen;

		if (path_end != path)
		{
			*path_end++ = EXTENSION_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy(path_end, extension, MAXIMUM_FILENAME_LENGTH - dwPathLen);
		path[MAXIMUM_FILENAME_LENGTH] = '\0';
	}
}

void file_path_remove_name(char *path)
{
	short index;

	for (index = strlen(path); index > 0 && path[index] != DIRECTORY_SEPARATOR; index--)
	{
	}

	path[index] = '\0';
}

void file_path_split(char *path, char **directory, char **parent_directory, char **filename, char **extension, bool has_filename)
{
	short index = strlen(path);

	*directory = &path[index];
	*parent_directory = &path[index];
	*filename = &path[index];
	*extension = &path[index];

	for (; index > 0; index--)
	{
		char character = path[index];

		if (character == EXTENSION_SEPARATOR)
		{
			if (has_filename && **filename == '\0' && **extension == '\0')
			{
				path[index] = '\0';
				*extension = &path[index + 1];
			}
		}
		else if (character == DIRECTORY_SEPARATOR)
		{
			if (has_filename && **filename == '\0')
			{
				path[index] = '\0';
				*filename = &path[index + 1];
			}
			else if (**parent_directory == '\0')
			{
				*parent_directory = &path[index + 1];
			}
		}
	}

	if (has_filename && **filename == '\0')
	{
		*filename = path;
	}

	if (*filename != path)
	{
		*directory = path;
	}
}

void file_location_get_full_path(short location, char const *path, char *full_path)
{
	match_assert(THIS_FILE, 933, path && full_path);

	full_path[0] = '\0';

#ifdef _XBOX
	if (!(path[0] && path[1] && path[2] && isalpha(path[0]) && path[1] == ':' && path[2] == DIRECTORY_SEPARATOR))
	{
		strcpy(full_path, "d:\\");
	}

	strcat(full_path, path);
#else
	if (location > _file_reference_application_relative)
	{
		match_assert(THIS_FILE, 940, DRIVE_NAME_LENGTH+strlen(path)<=MAXIMUM_FILENAME_LENGTH);
		strcpy(full_path, file_last_cd_drive_name);
		strncat(full_path, path, MAXIMUM_FILENAME_LENGTH - DRIVE_NAME_LENGTH);
	}
	else
	{
		strcpy(full_path, path);
	}
#endif
}

bool file_read_only(file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	bool read_only = false;
	unsigned long file_attributes;

	if (info->file_handle > NULL)
	{
		BY_HANDLE_FILE_INFORMATION fi;
		BOOL rc = GetFileInformationByHandle(info->file_handle, &fi);

		if (rc == FALSE)
		{
			file_attributes = NONE;
		}
		else
		{
			file_attributes = fi.dwFileAttributes;
		}
	}
	else
	{
		char full_path[MAXIMUM_FILENAME_LENGTH + 1];

		file_location_get_full_path(info->location, info->path, full_path);
		file_attributes = GetFileAttributes(full_path);
	}

	if (file_attributes != NONE && (file_attributes & FILE_ATTRIBUTE_READONLY))
	{
		read_only = true;
	}

	return read_only;
}

void file_activity_debug_render(void)
{
}

static void file_error(char const *function_name, file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((file_reference *)file);
	unsigned long windows_error = GetLastError();
#ifdef _XBOX
	error(_error_silent, "%s('%s') error 0x%08x", function_name, info->path, windows_error);
#else
	char tempstring[2048];

	FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK, NULL, windows_error, 0, tempstring, sizeof(tempstring), NULL);
	error(_error_silent, "%s('%s') error 0x%08x '%s'", function_name, info->path, windows_error, tempstring);
#endif
	SetLastError(ERROR_SUCCESS);
}

