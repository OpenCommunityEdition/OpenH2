/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"

#include <shlobj.h>
#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\files_windows.cpp"

enum
{
	DIRECTORY_SEPARATOR = '\\',
	EXTENSION_SEPARATOR = '.',
	MAXIMUM_SEARCH_DEPTH = 16,
	DRIVE_NAME_LENGTH = 4
};

/* the game keeps its texts in the code, the tools have them as resources */
#ifdef TAG_BUILD
#define FILE_ERROR_CHARACTER wchar_t
#define FILE_ERROR_TEXT(resource_id, text) c_string_resource(resource_id).c_str()
#else
#define FILE_ERROR_CHARACTER char
#define FILE_ERROR_TEXT(resource_id, text) text
#endif

/* an assert spells it like this */
enum
{
	has_filename_bit = _has_filename_bit
};

enum
{
	_file_attribute_readonly_bit = 0,
	_file_attribute_hidden_bit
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
	WIN32_FIND_DATAW data;
};

/* ---------- prototypes */

static void file_error(FILE_ERROR_CHARACTER const *function_name, s_file_reference const *file);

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

	match_assert(THIS_FILE, 167, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 168, location<=_file_reference_application_relative || strlen(file_location_volume_names[location])>0);

	if (location > _file_reference_application_relative)
	{
		unsigned long logical_drives;
		short drive_index;
		char drive_name[DRIVE_NAME_LENGTH] = "?:\\";
		char location_volume_name_copy[k_maximum_filename_length] = "";

		csstrnzcpy(location_volume_name_copy, file_location_volume_names[location], sizeof(location_volume_name_copy));
		csstrnlwr(location_volume_name_copy, sizeof(location_volume_name_copy));
		logical_drives = GetLogicalDrives();

		for (drive_index = 0; drive_index <= 'Z' - 'A'; drive_index++)
		{
			drive_name[0] = 'A' + drive_index;

			if (TEST_FLAG(logical_drives, drive_index) && GetDriveTypeA(drive_name) == DRIVE_CDROM)
			{
				char drive_volume_name[k_maximum_filename_length] = "";

				if (GetVolumeInformationA(drive_name, drive_volume_name, k_maximum_filename_length, NULL, NULL, NULL, NULL, 0))
				{
					csstrnlwr(drive_volume_name, sizeof(drive_volume_name));

					if (strcmp(location_volume_name_copy, drive_volume_name) == 0)
					{
						valid = true;
						break;
					}
				}
			}
		}

		if (valid)
		{
			file_last_cd_drive_name[0] = drive_name[0];
		}
	}
	else
	{
		valid = true;
	}

	return valid;
#endif
}

#ifndef TAG_BUILD
bool file_create(s_file_reference *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_create);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 231, false);
	}

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		HANDLE file_handle = CreateFileW(full_path_wide, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file_handle);
			success = true;
		}
	}
	else if (CreateDirectoryW(full_path_wide, NULL))
	{
		success = true;
	}

	if (!success)
	{
		file_error("file_create", file);
	}

	return success;
}
#else
bool file_create(s_file_reference *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_create);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	wchar_t path_wide[k_maximum_filename_length] = L"";

	if (!MultiByteToWideChar(CP_UTF8, 0, info->path, -1, path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 261, false);
	}

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		wchar_t file_directory[k_maximum_filename_length];
		HANDLE file_handle;

		if (PathIsRelativeW(path_wide))
		{
			if (architect_get_root_directory(full_path, k_maximum_filename_length))
			{
				strcat_s(full_path, k_maximum_filename_length, "\\");
				strcat_s(full_path, k_maximum_filename_length, info->path);
			}
			else
			{
				file_location_get_full_path(info->location, info->path, full_path);
			}
		}
		else
		{
			strcpy_s(full_path, k_maximum_filename_length, info->path);
		}

		if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
		{
			match_assert(THIS_FILE, 288, false);
		}

		wcscpy_s(file_directory, k_maximum_filename_length, full_path_wide);
		PathRemoveFileSpecW(file_directory);
		if (!PathFileExistsW(file_directory))
		{
			SHCreateDirectoryExW(NULL, file_directory, NULL);
		}

		file_handle = CreateFileW(full_path_wide, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file_handle);
			success = true;
		}
	}
	else
	{
		if (PathIsRelativeW(path_wide))
		{
			if (architect_get_root_directory(full_path, k_maximum_filename_length))
			{
				strcat_s(full_path, k_maximum_filename_length, "\\");
				strcat_s(full_path, k_maximum_filename_length, info->path);
			}
			else
			{
				file_location_get_full_path(info->location, info->path, full_path);
			}
		}
		else
		{
			file_location_get_full_path(info->location, info->path, full_path);
		}

		if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
		{
			match_assert(THIS_FILE, 338, false);
		}

		if (!PathFileExistsW(full_path_wide) && SHCreateDirectoryExW(NULL, full_path_wide, NULL) == ERROR_SUCCESS)
		{
			success = true;
		}
	}

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x1019, "file_create"), file);
	}

	return success;
}
#endif

bool file_set_writeable(s_file_reference *file, bool writeable)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_set_writeable);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 369, false);
	}

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		unsigned long file_attributes = GetFileAttributesW(full_path_wide);

		if (file_attributes != NONE)
		{
			SET_BIT(file_attributes, _file_attribute_readonly_bit, !writeable);

			if (SetFileAttributesW(full_path_wide, file_attributes))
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
		file_error(FILE_ERROR_TEXT(0x101a, "file_set_writeable"), file);
	}

	return success;
}

bool file_set_hidden(s_file_reference *file, bool hidden)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_set_hidden);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	unsigned long file_attributes;

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 411, false);
	}

	file_attributes = GetFileAttributesW(full_path_wide);
	if (file_attributes != NONE)
	{
		SET_BIT(file_attributes, _file_attribute_hidden_bit, hidden);

		if (SetFileAttributesW(full_path_wide, file_attributes))
		{
			success = true;
		}
	}

#ifndef TAG_BUILD
	if (!success)
	{
		file_error("file_set_hidden", file);
	}

#endif
	return success;
}

bool file_delete(s_file_reference *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_delete);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 445, false);
	}

	if (TEST_BIT(info->flags, _has_filename_bit))
	{
		if (SetFileAttributesW(full_path_wide, FILE_ATTRIBUTE_NORMAL) && DeleteFileW(full_path_wide))
		{
			success = true;
		}
	}
	else if (RemoveDirectoryW(full_path_wide))
	{
		success = true;
	}

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x101b, "file_delete"), file);
	}

	return success;
}

bool file_exists(s_file_reference const *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_exists);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 485, false);
	}

	if (GetFileAttributesW(full_path_wide) != NONE)
	{
		success = true;
	}
	else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
	{
		file_error(FILE_ERROR_TEXT(0x101c, "file_exists"), file);
	}

	return success;
}

bool file_rename(s_file_reference *file, char const *name)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_rename);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char old_full_path[k_maximum_filename_length] = "";
	wchar_t old_full_path_wide[k_maximum_filename_length] = L"";
	char new_full_path[k_maximum_filename_length] = "";
	wchar_t new_full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(info->location, info->path, old_full_path);
	csstrnzcpy(new_full_path, old_full_path, sizeof(new_full_path));
	file_path_remove_name(new_full_path);
	file_path_add_name(new_full_path, name);

	if (!MultiByteToWideChar(CP_UTF8, 0, old_full_path, -1, old_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 526, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, new_full_path, -1, new_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 530, false);
	}

	if (MoveFileW(old_full_path_wide, new_full_path_wide))
	{
		file_path_remove_name(info->path);
		file_path_add_name(info->path, name);
		success = true;
	}

	return success;
}

bool file_copy_to(s_file_reference const *source_file, s_file_reference const *destination_file, bool overwrite)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_copy_to);
	s_windows_file_reference_info const *source_info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)source_file);
	s_windows_file_reference_info const *dest_info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)destination_file);
	char source_full_path[k_maximum_filename_length] = "";
	wchar_t source_full_path_wide[k_maximum_filename_length] = L"";
	char dest_full_path[k_maximum_filename_length] = "";
	wchar_t dest_full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	file_location_get_full_path(source_info->location, source_info->path, source_full_path);
	file_location_get_full_path(dest_info->location, dest_info->path, dest_full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, source_full_path, -1, source_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 562, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, dest_full_path, -1, dest_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 566, false);
	}

	if (CopyFileW(source_full_path_wide, dest_full_path_wide, !overwrite))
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
	c_file_windows_profile_timer __function_timer(_file_timer_type_open);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	unsigned long permission = 0;
	unsigned long share_mode = 0;
	unsigned long file_attributes = FILE_ATTRIBUTE_NORMAL;
	HANDLE file_handle;
	bool success = false;

	*pErrorCode = _file_open_ok;

	match_assert(THIS_FILE, 601, VALID_BITS(flags, NUMBER_OF_FILE_OPEN_FLAGS));
	match_assert(THIS_FILE, 602, flags & (FLAG(_permission_read_bit)|FLAG(_permission_write_bit)));
	match_assert(THIS_FILE, 603, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_append_bit));
	match_assert(THIS_FILE, 604, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_allow_read_bit));
	match_assert(THIS_FILE, 605, !(TEST_BIT(flags, _file_open_random_access_bit) && TEST_BIT(flags, _file_open_sequential_scan_bit)));

#ifdef TAG_BUILD
	if (TEST_BIT(flags, _permission_write_bit))
	{
		wchar_t path_wide[k_maximum_filename_length] = L"";

		if (!MultiByteToWideChar(CP_UTF8, 0, info->path, -1, path_wide, k_maximum_filename_length))
		{
			match_assert(THIS_FILE, 616, false);
		}

		if (PathIsRelativeW(path_wide))
		{
			if (architect_get_root_directory(full_path, k_maximum_filename_length))
			{
				csnzprintf(full_path, sizeof(full_path), "%s\\%s", full_path, info->path);
			}
			else
			{
				file_location_get_full_path(info->location, info->path, full_path);
			}
		}
		else
		{
			strcpy_s(full_path, k_maximum_filename_length, info->path);
		}
	}
	else
	{
		file_location_get_full_path(info->location, info->path, full_path);
	}
#else
	file_location_get_full_path(info->location, info->path, full_path);
#endif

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

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 682, false);
	}

	file_handle = CreateFileW(full_path_wide, permission, share_mode, NULL, OPEN_EXISTING, file_attributes, NULL);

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
			match_vwarn(THIS_FILE, 711, false, "unknown file error");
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
		file_error(FILE_ERROR_TEXT(0x101d, "file_open"), file);
	}

	return success;
}

bool file_close(s_file_reference *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_close);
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
		file_error(FILE_ERROR_TEXT(0x101e, "file_close"), file);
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
	c_file_windows_profile_timer __function_timer(_file_timer_type_set_position);
	bool success;
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);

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
			file_error(FILE_ERROR_TEXT(0x101f, "file_set_position"), file);
		}
	}

	return success;
}

unsigned long file_get_eof(s_file_reference const *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_get_eof);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	unsigned long file_length = GetFileSize(info->file_handle, NULL);

	if (file_length == INVALID_FILE_SIZE)
	{
		file_error(FILE_ERROR_TEXT(0x1020, "file_get_eof"), file);
	}

	return file_length;
}

bool file_set_eof(s_file_reference *file, unsigned long position)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_set_eof);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info(file);
	bool success = file_set_position(file, position, false) && SetEndOfFile(info->file_handle);

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x1021, "file_set_eof"), file);
	}

	return success;
}

bool file_read(s_file_reference *file, unsigned long count, bool silent, void *buffer)
{
	static c_stop_watch between_reads_stop_watch;

	__int64 cycles_between_reads = between_reads_stop_watch.stop();
	c_file_windows_profile_timer __function_timer(_file_timer_type_read);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_read;
	bool success = false;

	match_assert(THIS_FILE, 854, buffer);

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
		file_error(FILE_ERROR_TEXT(0x1022, "file_read"), file);
	}

	__int64 read_duration = __function_timer.total_elapsed_time_in_cycles();

	file_timers[_file_timer_type_between_reads] += MIN(cycles_between_reads, read_duration);
	between_reads_stop_watch.start();

	return success;
}

bool file_write(s_file_reference *file, unsigned long count, void const *buffer)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_write);
	s_windows_file_reference_info *info = (s_windows_file_reference_info *)file_reference_get_info(file);
	unsigned long bytes_written;
	bool success = false;

	match_assert(THIS_FILE, 898, buffer);

	if (WriteFile(info->file_handle, buffer, count, &bytes_written, NULL) && bytes_written == count)
	{
		success = true;
	}

	info->file_location += bytes_written;

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x1023, "file_write"), file);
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
	c_file_windows_profile_timer __function_timer(_file_timer_type_get_last_modification_date);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	csmemset(date, 0, sizeof(*date));
	match_assert(THIS_FILE, 948, sizeof(file_last_modification_date)>=sizeof(FILETIME));
	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 953, false);
	}

	if (GetFileAttributesExW(full_path_wide, GetFileExInfoStandard, &data))
	{
		csmemcpy(date, &data.ftLastWriteTime, sizeof(*date));
		success = true;
	}

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x1024, "file_get_last_modification_date"), file);
	}

	return success;
}

int file_compare_last_modification_dates(s_file_last_modification_date const *date1, s_file_last_modification_date const *date2)
{
	FILETIME const *file_time_1 = (FILETIME const *)date1;
	FILETIME const *file_time_2 = (FILETIME const *)date2;

	match_assert(THIS_FILE, 984, date1 != NULL);
	match_assert(THIS_FILE, 985, date2 != NULL);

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
	c_file_windows_profile_timer __function_timer(_file_timer_type_get_size);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	match_assert(THIS_FILE, 1012, size);

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 1017, false);
	}

	if (GetFileAttributesExW(full_path_wide, GetFileExInfoStandard, &data))
	{
		*size = data.nFileSizeLow;
		success = true;
	}

	if (!success)
	{
		file_error(FILE_ERROR_TEXT(0x1025, "file_get_size"), file);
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

	match_assert(THIS_FILE, 1054, VALID_BITS(flags, NUMBER_OF_FIND_FILES_FLAGS));
	match_assert(THIS_FILE, 1055, !TEST_BIT(info->flags, has_filename_bit));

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

#ifndef TAG_BUILD
bool find_files_next(s_find_file_data *in_find_file_data, s_file_reference *file, s_file_last_modification_date *date)
{
	find_files_state *active_find_file_state = (find_files_state *)in_find_file_data;
	short depth = active_find_file_state->depth;
	char *path = active_find_file_state->path;
	HANDLE *handles = active_find_file_state->handles;
	WIN32_FIND_DATAW *data = &active_find_file_state->data;
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;

	while (depth >= 0)
	{
		char cFileName[MAX_PATH];

		if (handles[depth] == INVALID_HANDLE_VALUE)
		{
			file_location_get_full_path(active_find_file_state->location, path, full_path);
			file_path_add_name(full_path, active_find_file_state->search_spec);

			if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
			{
				match_assert(THIS_FILE, 1118, false);
			}

			handles[depth] = FindFirstFileW(full_path_wide, data);

			if (handles[depth] == INVALID_HANDLE_VALUE)
			{
				file_path_remove_name(path);
				depth -= 1;
				continue;
			}
		}
		else if (!FindNextFileW(handles[depth], data))
		{
			FindClose(handles[depth]);
			handles[depth] = INVALID_HANDLE_VALUE;
			file_path_remove_name(path);
			depth -= 1;
			continue;
		}

		if (!WideCharToMultiByte(CP_UTF8, 0, data->cFileName, -1, cFileName, MAX_PATH, NULL, NULL))
		{
			match_assert(THIS_FILE, 1146, false);
		}

		if (data->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (wcscmp(data->cFileName, L".") != 0 && wcscmp(data->cFileName, L"..") != 0)
			{
				bool added_path = false;

				if (TEST_BIT(active_find_file_state->flags, _find_files_recursive_bit))
				{
					file_path_add_name(path, cFileName);
					added_path = true;
					depth += 1;
				}

				if (TEST_BIT(active_find_file_state->flags, _find_files_enumerate_directories_bit) || TEST_BIT(active_find_file_state->flags, _find_files_enumerate_files_with_directories_bit))
				{
					file_reference_create(file, active_find_file_state->location);
					file_reference_add_directory(file, path);

					if (!added_path)
					{
						file_reference_add_directory(file, cFileName);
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
			file_reference_set_name(file, cFileName);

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
#else
/* A relative path is looked for in several directories one after the other. */
bool find_files_next(s_find_file_data *in_find_file_data, s_file_reference *file, s_file_last_modification_date *date)
{
	static wchar_t search_directory[MAX_PATH];
	static bool search_active;
	static unsigned long search_directory_index;

	find_files_state *active_find_file_state = (find_files_state *)in_find_file_data;
	short depth = active_find_file_state->depth;
	char *path = active_find_file_state->path;
	HANDLE *handles = active_find_file_state->handles;
	WIN32_FIND_DATAW *data = &active_find_file_state->data;
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	char tag_path[MAX_PATH];
	wchar_t tag_path_wide[MAX_PATH];

	strcpy_s(tag_path, MAX_PATH, path);
	if (!MultiByteToWideChar(CP_UTF8, 0, tag_path, -1, tag_path_wide, MAX_PATH))
	{
		match_assert(THIS_FILE, 1213, false);
	}

	while (!success && search_directory_index < 4)
	{
		if (!search_active)
		{
			bool directory_found = false;

			if (PathIsRelativeW(tag_path_wide))
			{
				switch (++search_directory_index)
				{
					case 1:
						directory_found = architect_get_override_directory(search_directory, MAX_PATH);
						break;
					case 2:
					{
						wchar_t previous_path[MAX_PATH];

						wcscpy_s(previous_path, MAX_PATH, search_directory);
						directory_found = architect_get_personal_directory(search_directory, MAX_PATH);
						if (directory_found)
						{
							directory_found = wcscmp(search_directory, previous_path) != 0;
						}
						break;
					}
					case 3:
					{
						wchar_t tag_dir[MAX_PATH];

						architect_get_override_directory(tag_dir, MAX_PATH);
						directory_found = architect_get_tools_directory(search_directory, MAX_PATH);
						if (directory_found)
						{
							directory_found = wcscmp(search_directory, tag_dir) != 0;
						}
						break;
					}
				}

				if (directory_found)
				{
					strcpy_s(path, k_maximum_filename_length, tag_path);
					csnzprintf(full_path, sizeof(full_path), "%s\\%s", c_string_converter(search_directory).get_utf8(), path);
					search_active = true;
				}
				else
				{
					continue;
				}
			}
			else
			{
				csnzprintf(full_path, sizeof(full_path), "%s\\", tag_path);
				if (search_directory_index == 3)
				{
					return false;
				}

				search_directory_index = 3;
				search_active = true;
			}

			file_path_add_name(full_path, active_find_file_state->search_spec);
			depth = active_find_file_state->depth;

			if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
			{
				match_assert(THIS_FILE, 1300, false);
			}

			handles[depth] = FindFirstFileW(full_path_wide, data);
			if (handles[depth] == INVALID_HANDLE_VALUE)
			{
				file_path_remove_name(path);
				depth -= 1;
				search_active = false;
				continue;
			}
			else
			{
				goto found_file;
			}
		}

		while (depth >= 0)
		{
			char cFileName[MAX_PATH];

			if (!FindNextFileW(handles[depth], data))
			{
				FindClose(handles[depth]);
				handles[depth] = INVALID_HANDLE_VALUE;
				file_path_remove_name(path);
				depth -= 1;
				if (depth < 0)
				{
					search_active = false;
				}
				continue;
			}

found_file:
			if (!WideCharToMultiByte(CP_UTF8, 0, data->cFileName, -1, cFileName, MAX_PATH, NULL, NULL))
			{
				match_assert(THIS_FILE, 1341, false);
			}

			if (data->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (wcscmp(data->cFileName, L".") != 0 && wcscmp(data->cFileName, L"..") != 0)
				{
					bool added_path = false;

					if (TEST_BIT(active_find_file_state->flags, _find_files_recursive_bit))
					{
						file_path_add_name(path, cFileName);
						added_path = true;
						depth += 1;
					}

					if (TEST_BIT(active_find_file_state->flags, _find_files_enumerate_directories_bit) || TEST_BIT(active_find_file_state->flags, _find_files_enumerate_files_with_directories_bit))
					{
						file_reference_create(file, active_find_file_state->location);
						file_reference_add_directory(file, path);

						if (!added_path)
						{
							file_reference_add_directory(file, cFileName);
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
				file_reference_set_name(file, cFileName);

				if (date)
				{
					csmemcpy(date, &data->ftLastWriteTime, sizeof(*date));
				}

				success = true;
				break;
			}
		}
	}

	if (!success)
	{
		search_directory_index = 0;
	}

	active_find_file_state->depth = depth;

	return success;
}
#endif

void file_path_add_name(char *path, char const *name)
{
	if (name[0] != '\0')
	{
		unsigned long dwPathLen = strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 1422, dwPathLen+1+strlen(name)<k_maximum_filename_length);
		path_end = path + dwPathLen;

		if (path_end != path && *(path_end - 1) != DIRECTORY_SEPARATOR)
		{
			*path_end++ = DIRECTORY_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy_s(path_end, k_maximum_filename_length - dwPathLen, name, k_maximum_filename_length - dwPathLen);
		path[k_maximum_filename_length - 1] = '\0';
	}
}

void file_path_add_extension(char *path, char const *extension)
{
	if (extension[0] != '\0')
	{
		unsigned long dwPathLen = strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 1449, dwPathLen+1+strlen(extension)<k_maximum_filename_length);
		path_end = path + dwPathLen;

		if (path_end != path)
		{
			*path_end++ = EXTENSION_SEPARATOR;
			*path_end = '\0';
			dwPathLen++;
		}

		strncpy_s(path_end, k_maximum_filename_length - dwPathLen, extension, k_maximum_filename_length - dwPathLen);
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
	match_assert(THIS_FILE, 1543, path && full_path);

	full_path[0] = '\0';

	if (location > _file_reference_application_relative)
	{
		match_assert(THIS_FILE, 1550, DRIVE_NAME_LENGTH+strlen(path)<k_maximum_filename_length);
		csstrnzcpy(full_path, file_last_cd_drive_name, k_maximum_filename_length);
		csstrnzcat(full_path, path, k_maximum_filename_length);
	}
	else
	{
#ifdef TAG_BUILD
		wchar_t path_wide[MAX_PATH];
		wchar_t full_path_wide[MAX_PATH];

		if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, path_wide, MAX_PATH))
		{
			match_assert(THIS_FILE, 1565, false);
		}

		if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, MAX_PATH))
		{
			match_assert(THIS_FILE, 1569, false);
		}

		if (!architect_find_file(path_wide, full_path_wide))
		{
			csstrnzcpy(full_path, path, k_maximum_filename_length);
		}
		else if (!WideCharToMultiByte(CP_UTF8, 0, full_path_wide, -1, full_path, k_maximum_filename_length, NULL, NULL))
		{
			match_assert(THIS_FILE, 1580, false);
		}
#else
		csstrnzcpy(full_path, path, k_maximum_filename_length);
#endif
	}
}

bool file_read_only(s_file_reference const *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_read_only);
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
		wchar_t full_path_wide[k_maximum_filename_length];

		file_location_get_full_path(info->location, info->path, full_path);

		if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
		{
			match_assert(THIS_FILE, 1622, false);
		}

		file_attributes = GetFileAttributesW(full_path_wide);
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

	success = GetTempFileNameA(".", "blam", 0, temporary_file_name) != 0;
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

	success = GetTempFileNameA(path, "blam", 0, temporary_file_name) != 0;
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
	match_assert(THIS_FILE, 1693, IN_RANGE(timer, 0, k_number_of_file_timer_types-1));

	return file_timers[timer];
}

static void file_error(FILE_ERROR_CHARACTER const *function_name, s_file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	unsigned long windows_error = GetLastError();
#ifdef TAG_BUILD
	wchar_t tempstring[2048];

	FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK, NULL, windows_error, 0, tempstring, sizeof(tempstring), NULL);
	error(_error_silent, c_string_resource(0x1027).c_str(), c_string_converter(function_name).get_wide(), c_string_converter(info->path).get_wide(), windows_error, tempstring); // "%s('%s') error 0x%08x '%s'"
#else
	char tempstring[2048];

	FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK, NULL, windows_error, 0, tempstring, sizeof(tempstring), NULL);
	error(_error_silent, "%s('%s') error 0x%08x '%s'", function_name, info->path, windows_error, tempstring);
#endif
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
