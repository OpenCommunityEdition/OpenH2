/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\files_windows.cpp"

enum
{
	DIRECTORY_SEPARATOR = '\\',
	EXTENSION_SEPARATOR = '.',
	MAXIMUM_SEARCH_DEPTH = 16,
	DRIVE_NAME_LENGTH = 4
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
	char path[k_maximum_filename_length];
	char search_spec[k_maximum_filename_length];
	HANDLE handles[MAXIMUM_SEARCH_DEPTH];
	WIN32_FIND_DATA data;
};

/* ---------- prototypes */

static void file_error(char const *function_name, s_file_reference const *file);

/* ---------- globals */

static __int64 file_timers[k_number_of_file_timer_types];

#ifndef _XBOX
static char file_last_cd_drive_name[DRIVE_NAME_LENGTH] = "?:\\";
#endif // _XBOX

/* ---------- classes */

/* Adds the time until the end of the scope to a timer. */
class c_file_windows_profile_timer
{
public:
	c_file_windows_profile_timer(e_file_timer_type type) :
		m_type(type)
	{
	}

	~c_file_windows_profile_timer()
	{
		file_timers[m_type] += m_stop_watch.stop();
	}

	__int64 total_elapsed_time_in_cycles() const
	{
		return m_stop_watch.total_elapsed_time_in_cycles();
	}

private:
	e_file_timer_type m_type;
	c_stop_watch m_stop_watch;
};

/* ---------- code */

bool file_location_is_valid(short location)
{
#ifdef _XBOX
	return true;
#else
	bool valid = false;

	match_assert(THIS_FILE, 158, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 159, location<=_file_reference_application_relative || strlen(file_location_volume_names[location])>0);

	if (location > _file_reference_application_relative)
	{
		char location_volume_name_copy[k_maximum_filename_length] = "";
		char drive_name[DRIVE_NAME_LENGTH] = "?:\\";
		unsigned long logical_drives;
		short drive_index;

		csstrnzcpy(location_volume_name_copy, file_location_volume_names[location], sizeof(location_volume_name_copy));
		csstrnlwr(location_volume_name_copy, sizeof(location_volume_name_copy));
		logical_drives = GetLogicalDrives();

		for (drive_index = 0; drive_index <= 'Z' - 'A'; drive_index++)
		{
			drive_name[0] = 'A' + drive_index;

			if (TEST_FLAG(logical_drives, drive_index) && GetDriveType(drive_name) == DRIVE_CDROM)
			{
				char drive_volume_name[k_maximum_filename_length] = "";

				if (GetVolumeInformation(drive_name, drive_volume_name, k_maximum_filename_length, NULL, NULL, NULL, NULL, 0))
				{
					csstrnlwr(drive_volume_name, sizeof(drive_volume_name));

					if (strcmp(location_volume_name_copy, drive_volume_name) == 0)
					{
						valid = true;
						file_last_cd_drive_name[0] = drive_name[0];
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

bool file_create(s_file_reference *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_create);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_BIT(info->flags, _has_filename_bit))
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

bool file_set_writeable(s_file_reference *file, bool writeable)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_set_writeable);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		unsigned long file_attributes = GetFileAttributes(full_path);

		if (file_attributes != NONE)
		{
			SET_BIT(file_attributes, _file_attribute_readonly_bit, !writeable);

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

bool file_delete(s_file_reference *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_delete);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_BIT(info->flags, _has_filename_bit))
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

bool file_exists(s_file_reference const *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_exists);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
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

bool file_rename(s_file_reference *file, char const *name)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_rename);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char old_full_path[k_maximum_filename_length] = "";
	char new_full_path[k_maximum_filename_length] = "";
	bool success = false;

	file_location_get_full_path(info->location, info->path, old_full_path);
	csstrnzcpy(new_full_path, old_full_path, sizeof(new_full_path));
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

bool file_copy_to(s_file_reference const *source_file, s_file_reference const *destination_file, bool overwrite)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_copy_to);
	s_windows_file_reference_info const *source_info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)source_file);
	s_windows_file_reference_info const *dest_info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)destination_file);
	char source_full_path[k_maximum_filename_length] = "";
	char dest_full_path[k_maximum_filename_length] = "";
	bool success = false;

	file_location_get_full_path(source_info->location, source_info->path, source_full_path);
	file_location_get_full_path(dest_info->location, dest_info->path, dest_full_path);

	if (CopyFile(source_full_path, dest_full_path, !overwrite))
	{
		success = true;
	}

	return success;
}

bool file_is_directory(s_file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);

	return !TEST_BIT(info->flags, _has_filename_bit);
}

bool file_open(s_file_reference *file, unsigned long flags, unsigned long *pErrorCode)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_open);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	unsigned long permission = 0;
	unsigned long share_mode = 0;
	unsigned long file_attributes = FILE_ATTRIBUTE_NORMAL;
	HANDLE file_handle;
	bool success = false;

	*pErrorCode = _file_open_ok;

	match_assert(THIS_FILE, 409, VALID_BITS(flags, NUMBER_OF_FILE_OPEN_FLAGS));
	match_assert(THIS_FILE, 410, flags & (FLAG(_permission_read_bit)|FLAG(_permission_write_bit)));
	match_assert(THIS_FILE, 411, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_append_bit));
	match_assert(THIS_FILE, 412, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_allow_read_bit));
	match_assert(THIS_FILE, 413, !(TEST_BIT(flags, _file_open_random_access_bit) && TEST_BIT(flags, _file_open_sequential_scan_bit)));

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_BIT(flags, _permission_read_bit))
	{
		permission |= GENERIC_READ;
	}

	if (TEST_BIT(flags, _permission_write_bit))
	{
		permission |= GENERIC_WRITE;
	}

	if (!TEST_BIT(flags, _permission_write_bit) || TEST_BIT(flags, _permission_write_allow_read_bit))
	{
		share_mode = FILE_SHARE_READ;
	}

	if (TEST_BIT(flags, _file_open_temporary_bit))
	{
		file_attributes &= ~FILE_ATTRIBUTE_NORMAL;
		file_attributes = FILE_ATTRIBUTE_TEMPORARY;
	}

	if (TEST_BIT(flags, _file_open_delete_on_close_bit))
	{
		file_attributes &= ~FILE_ATTRIBUTE_NORMAL;
		file_attributes = FILE_FLAG_DELETE_ON_CLOSE;
	}

	if (TEST_BIT(flags, _file_open_random_access_bit))
	{
		file_attributes &= ~FILE_ATTRIBUTE_NORMAL;
		file_attributes = FILE_FLAG_RANDOM_ACCESS;
	}

	if (TEST_BIT(flags, _file_open_sequential_scan_bit))
	{
		file_attributes &= ~FILE_ATTRIBUTE_NORMAL;
		file_attributes = FILE_FLAG_SEQUENTIAL_SCAN;
	}

	file_handle = CreateFile(full_path, permission, share_mode, NULL, OPEN_EXISTING, file_attributes, NULL);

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
		case ERROR_INVALID_NAME:
			*pErrorCode = _file_open_unknown_error;
			break;
		default:
			match_vwarn(THIS_FILE, 483, false, "unknown file error");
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

	if (success && TEST_BIT(flags, _permission_write_append_bit))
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

	if (!success && !TEST_BIT(flags, _file_open_silent_bit))
	{
		file_error("file_open", file);
	}

	return success;
}

bool file_close(s_file_reference *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_close);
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

unsigned long file_get_position(s_file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);

	return info->file_location;
}

bool file_set_position(s_file_reference *file, unsigned long position, bool silent)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_set_position);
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

unsigned long file_get_eof(s_file_reference const *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_get_eof);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	unsigned long file_length = GetFileSize(info->file_handle, NULL);

	if (file_length == INVALID_FILE_SIZE)
	{
		file_error("file_get_eof", file);
	}

	return file_length;
}

bool file_set_eof(s_file_reference *file, unsigned long position)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_set_eof);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	bool success = file_set_position(file, position, false) && SetEndOfFile(info->file_handle);

	if (!success)
	{
		file_error("file_set_eof", file);
	}

	return success;
}

bool file_read(s_file_reference *file, unsigned long count, bool silent, void *buffer)
{
	static c_stop_watch between_reads_stop_watch;

	__int64 cycles_between_reads = between_reads_stop_watch.stop();
	c_file_windows_profile_timer profile_timer(_file_timer_type_read);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_read;
	bool success = false;

	match_assert(THIS_FILE, 606, buffer);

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

	__int64 read_duration = profile_timer.total_elapsed_time_in_cycles();

	file_timers[_file_timer_type_between_reads] += MIN(cycles_between_reads, read_duration);
	between_reads_stop_watch.start();

	return success;
}

bool file_write(s_file_reference *file, unsigned long count, void const *buffer)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_write);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_written;
	bool success = false;

	match_assert(THIS_FILE, 646, buffer);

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

bool file_read_from_position(s_file_reference *file, unsigned long position, unsigned long count, bool silent, void *buffer)
{
	return file_set_position(file, position, silent) && file_read(file, count, silent, buffer);
}

bool file_write_to_position(s_file_reference *file, unsigned long position, unsigned long count, void const *buffer)
{
	return file_set_position(file, position, false) && file_write(file, count, buffer);
}

bool file_get_last_modification_date(s_file_reference const *file, s_file_last_modification_date *date)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_get_last_modification_date);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	csmemset(date, 0, sizeof(*date));
	match_assert(THIS_FILE, 691, sizeof(file_last_modification_date)>=sizeof(FILETIME));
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

	return success;
}

int file_compare_last_modification_dates(s_file_last_modification_date const *date1, s_file_last_modification_date const *date2)
{
	FILETIME const *file_time_1 = (FILETIME const *)date1;
	FILETIME const *file_time_2 = (FILETIME const *)date2;

	match_assert(THIS_FILE, 713, date1 != NULL);
	match_assert(THIS_FILE, 714, date2 != NULL);

	return CompareFileTime(file_time_1, file_time_2);
}

void get_current_file_time(s_file_last_modification_date *date)
{
	FILETIME file_time;

	GetSystemTimeAsFileTime(&file_time);
	csmemcpy(date, &file_time, sizeof(*date));
}

bool file_get_size(s_file_reference const *file, unsigned long *size)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_get_size);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	match_assert(THIS_FILE, 740, size);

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

void find_files_start(s_find_file_data *out_find_file_data, unsigned long flags, s_file_reference const *directory)
{
	find_files_start_with_search_spec(out_find_file_data, flags, directory, "*.*");
}

void find_files_start_with_search_spec(s_find_file_data *out_find_file_data, unsigned long flags, s_file_reference const *directory, char const *search_spec)
{
	find_files_state *active_find_file_state = (find_files_state *)out_find_file_data;
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)directory);

	match_assert(THIS_FILE, 774, VALID_BITS(flags, NUMBER_OF_FIND_FILES_FLAGS));
	match_assert(THIS_FILE, 775, !TEST_BIT(info->flags, has_filename_bit));

	for (long depth_index = 0; depth_index < NUMBEROF(active_find_file_state->handles); depth_index++)
	{
		active_find_file_state->handles[depth_index] = INVALID_HANDLE_VALUE;
	}

	active_find_file_state->flags = flags;
	active_find_file_state->depth = 0;
	active_find_file_state->location = info->location;
	csstrnzcpy(active_find_file_state->path, info->path, sizeof(active_find_file_state->path));
	csstrnzcpy(active_find_file_state->search_spec, search_spec, sizeof(active_find_file_state->search_spec));
}

void find_files_end(s_find_file_data *in_find_file_data)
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

bool find_files_next(s_find_file_data *in_find_file_data, s_file_reference *file, s_file_last_modification_date *date)
{
	find_files_state *active_find_file_state = (find_files_state *)in_find_file_data;
	short depth = active_find_file_state->depth;
	char *path = active_find_file_state->path;
	HANDLE *handles = active_find_file_state->handles;
	WIN32_FIND_DATA *data = &active_find_file_state->data;
	char full_path[k_maximum_filename_length] = "";
	bool success = false;

	while (depth >= 0)
	{
		if (handles[depth] == INVALID_HANDLE_VALUE)
		{
			file_location_get_full_path(active_find_file_state->location, path, full_path);
			file_path_add_name(full_path, active_find_file_state->search_spec);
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
				bool added_path = false;

				if (TEST_BIT(active_find_file_state->flags, _find_files_recursive_bit))
				{
					file_path_add_name(path, data->cFileName);
					added_path = true;
					depth += 1;
				}

				if (TEST_BIT(active_find_file_state->flags, _find_files_enumerate_directories_bit) || TEST_BIT(active_find_file_state->flags, _find_files_enumerate_files_with_directories_bit))
				{
					file_reference_create(file, active_find_file_state->location);
					file_reference_add_directory(file, path);

					if (!added_path)
					{
						file_reference_add_directory(file, data->cFileName);
					}

					if (date)
					{
						csmemcpy(date, &data->ftLastWriteTime, sizeof(*date));
					}

					success = true;
					break;
				}
			}
		}
		else if (TEST_BIT(active_find_file_state->flags, _find_files_enumerate_files_with_directories_bit) || !TEST_BIT(active_find_file_state->flags, _find_files_enumerate_directories_bit))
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

		match_assert(THIS_FILE, 929, dwPathLen+1+strlen(name)<k_maximum_filename_length);
		path_end = path + dwPathLen;

		if (path_end != path && *(path_end - 1) != DIRECTORY_SEPARATOR)
		{
			*path_end++ = DIRECTORY_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy(path_end, name, k_maximum_filename_length - dwPathLen);
		path[k_maximum_filename_length - 1] = '\0';
	}
}

void file_path_add_extension(char *path, char const *extension)
{
	if (extension[0] != '\0')
	{
		unsigned long dwPathLen = strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 956, dwPathLen+1+strlen(extension)<k_maximum_filename_length);
		path_end = path + dwPathLen;

		if (path_end != path)
		{
			*path_end++ = EXTENSION_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy(path_end, extension, k_maximum_filename_length - dwPathLen);
		path[k_maximum_filename_length - 1] = '\0';
	}
}

void file_path_remove_name(char *out_path)
{
	short index;

	for (index = strlen(out_path); index > 0 && out_path[index] != DIRECTORY_SEPARATOR; index--)
	{
	}

	out_path[index] = '\0';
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
	match_assert(THIS_FILE, 1050, path && full_path);

	full_path[0] = '\0';

#ifdef _XBOX
	if (!string_is_absolute_path(path))
	{
		csstrnzcpy(full_path, "d:\\", k_maximum_filename_length);
	}

	csstrnzcat(full_path, path, k_maximum_filename_length);
#else // _XBOX
	if (location > _file_reference_application_relative)
	{
		match_assert(THIS_FILE, 1057, DRIVE_NAME_LENGTH+strlen(path)<k_maximum_filename_length);
		csstrnzcpy(full_path, file_last_cd_drive_name, k_maximum_filename_length);
		csstrnzcat(full_path, path, k_maximum_filename_length);
	}
	else
	{
		csstrnzcpy(full_path, path, k_maximum_filename_length);
	}
#endif // _XBOX
}

bool file_read_only(s_file_reference const *file)
{
	c_file_windows_profile_timer profile_timer(_file_timer_type_read_only);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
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
		char full_path[k_maximum_filename_length];

		file_location_get_full_path(info->location, info->path, full_path);
		file_attributes = GetFileAttributes(full_path);
	}

	if (file_attributes != NONE && (file_attributes & FILE_ATTRIBUTE_READONLY))
	{
		read_only = true;
	}

	return read_only;
}

bool file_reference_create_temporary(s_file_reference *out_file)
{
	bool success = false;

#ifndef _XBOX
	char temporary_file_name[MAX_PATH + 1];

	success = GetTempFileName(".", "blam", 0, temporary_file_name) != 0;
	if (success)
	{
		file_reference_create_from_path(out_file, temporary_file_name, false);
	}

#endif // _XBOX
	return success;
}

bool file_reference_create_temporary_from_path(s_file_reference *out_file, char const *path)
{
	bool success = false;

#ifndef _XBOX
	char temporary_file_name[MAX_PATH + 1];

	success = GetTempFileName(path, "blam", 0, temporary_file_name) != 0;
	if (success)
	{
		file_reference_create_from_path(out_file, temporary_file_name, false);
	}

#endif // _XBOX
	return success;
}

void file_activity_debug_render(void)
{
}

__int64 file_timer_cycles_per_second(void)
{
	return c_stop_watch::cycles_per_second();
}

__int64 file_timer_query(e_file_timer_type timer)
{
	match_assert(THIS_FILE, 1169, IN_RANGE(timer, 0, k_number_of_file_timer_types-1));

	return file_timers[timer];
}

static void file_error(char const *function_name, s_file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	unsigned long windows_error = GetLastError();

#ifdef _XBOX
	error(_error_silent, "%s('%s') error 0x%08x", function_name, info->path, windows_error);
#else // _XBOX
	char tempstring[2048];

	FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK, NULL, windows_error, 0, tempstring, sizeof(tempstring), NULL);
	error(_error_silent, "%s('%s') error 0x%08x '%s'", function_name, info->path, windows_error, tempstring);
#endif // _XBOX
	SetLastError(ERROR_SUCCESS);
}

bool string_is_absolute_path(char const *string)
{
	bool absolute_path = false;

	if (((string[0] >= 'a' && string[0] <= 'z') || (string[0] >= 'A' && string[0] <= 'Z')) &&
		string[1] == ':' &&
		string[2] == DIRECTORY_SEPARATOR)
	{
		absolute_path = true;
	}

	return absolute_path;
}
