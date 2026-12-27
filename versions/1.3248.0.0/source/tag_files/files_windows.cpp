#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "tag_files/files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\files_windows.cpp"
#define strlen strlen_debug
#define strcmp strcmp_debug
#define TEST_FLAG(flags, bit) TEST_BIT(flags, bit)
#define IN_RANGE(value, min, max) (((value) < (min) ? (min) : MIN(value, max)) == (value))

char *csstrnzcat(char *destination, char const *source, size_t size);
char *csstrnlwr(char *destination, size_t size);

/* ---------- Windows declarations */

typedef void *HANDLE;
typedef unsigned long DWORD;
typedef int BOOL;
typedef unsigned int UINT;
typedef wchar_t const *LPCWSTR;
typedef char const *LPCSTR;

union LARGE_INTEGER
{
	struct
	{
		unsigned long LowPart;
		long HighPart;
	};
	__int64 QuadPart;
};

struct FILETIME
{
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
};

#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define INVALID_SET_FILE_POINTER 0xffffffff
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000

enum
{
	FALSE = 0,
	FILE_BEGIN = 0,
	FILE_END = 2,
	FILE_SHARE_READ = 1,
	FILE_ATTRIBUTE_READONLY = 1,
	FILE_ATTRIBUTE_DIRECTORY = 16,
	FILE_ATTRIBUTE_NORMAL = 128,
	FILE_ATTRIBUTE_TEMPORARY = 256,
	FILE_FLAG_DELETE_ON_CLOSE = 0x04000000,
	FILE_FLAG_SEQUENTIAL_SCAN = 0x08000000,
	FILE_FLAG_RANDOM_ACCESS = 0x10000000,
	CREATE_ALWAYS = 2,
	OPEN_EXISTING = 3,
	TRUNCATE_EXISTING = 5,
	GetFileExInfoStandard = 0,
	CP_UTF8 = 65001,
	DRIVE_CDROM = 5,
	FORMAT_MESSAGE_FROM_SYSTEM = 0x1000,
	FORMAT_MESSAGE_IGNORE_INSERTS = 0x200,
	FORMAT_MESSAGE_MAX_WIDTH_MASK = 0xff,
	ERROR_SUCCESS = 0,
	ERROR_FILE_NOT_FOUND = 2,
	ERROR_PATH_NOT_FOUND = 3,
	ERROR_ACCESS_DENIED = 5,
	ERROR_INVALID_DRIVE = 15,
	ERROR_SHARING_VIOLATION = 32,
	ERROR_HANDLE_EOF = 38,
	ERROR_INVALID_NAME = 123,
	MAX_PATH = 260
};

struct WIN32_FILE_ATTRIBUTE_DATA
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime;
	FILETIME ftLastAccessTime;
	FILETIME ftLastWriteTime;
	DWORD nFileSizeHigh;
	DWORD nFileSizeLow;
};

struct WIN32_FIND_DATAW : WIN32_FILE_ATTRIBUTE_DATA
{
	DWORD dwReserved0;
	DWORD dwReserved1;
	wchar_t cFileName[MAX_PATH];
	wchar_t cAlternateFileName[14];
};

struct BY_HANDLE_FILE_INFORMATION
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime;
	FILETIME ftLastAccessTime;
	FILETIME ftLastWriteTime;
	DWORD dwVolumeSerialNumber;
	DWORD nFileSizeHigh;
	DWORD nFileSizeLow;
	DWORD nNumberOfLinks;
	DWORD nFileIndexHigh;
	DWORD nFileIndexLow;
};

extern "C"
{
	__declspec(dllimport) int strncpy_s(char *, size_t, LPCSTR, size_t);
	__declspec(dllimport) int wcscmp(LPCWSTR, LPCWSTR);
	__declspec(dllimport) DWORD GetLastError();
	__declspec(dllimport) void SetLastError(DWORD);
	__declspec(dllimport) DWORD FormatMessageA(DWORD, void const *, DWORD, DWORD, char *, DWORD, va_list *);
	__declspec(dllimport) DWORD GetLogicalDrives();
	__declspec(dllimport) UINT GetDriveTypeA(LPCSTR);
	__declspec(dllimport) BOOL GetVolumeInformationA(LPCSTR, char *, DWORD, DWORD *, DWORD *, DWORD *, char *, DWORD);
	__declspec(dllimport) int MultiByteToWideChar(UINT, DWORD, LPCSTR, int, wchar_t *, int);
	__declspec(dllimport) int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, char *, int, LPCSTR, BOOL *);
	__declspec(dllimport) BOOL CreateDirectoryW(LPCWSTR, void *);
	__declspec(dllimport) BOOL RemoveDirectoryW(LPCWSTR);
	__declspec(dllimport) HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
	__declspec(dllimport) BOOL DeleteFileW(LPCWSTR);
	__declspec(dllimport) BOOL CopyFileW(LPCWSTR, LPCWSTR, BOOL);
	__declspec(dllimport) BOOL MoveFileW(LPCWSTR, LPCWSTR);
	__declspec(dllimport) BOOL CloseHandle(HANDLE);
	__declspec(dllimport) BOOL SetEndOfFile(HANDLE);
	__declspec(dllimport) DWORD SetFilePointer(HANDLE, long, long *, DWORD);
	__declspec(dllimport) BOOL GetFileSizeEx(HANDLE, LARGE_INTEGER *);
	__declspec(dllimport) BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
	__declspec(dllimport) BOOL WriteFile(HANDLE, void const *, DWORD, DWORD *, void *);
	__declspec(dllimport) DWORD GetFileAttributesW(LPCWSTR);
	__declspec(dllimport) BOOL SetFileAttributesW(LPCWSTR, DWORD);
	__declspec(dllimport) BOOL GetFileAttributesExW(LPCWSTR, int, void *);
	__declspec(dllimport) BOOL GetFileInformationByHandle(HANDLE, BY_HANDLE_FILE_INFORMATION *);
	__declspec(dllimport) long CompareFileTime(FILETIME const *, FILETIME const *);
	__declspec(dllimport) void GetSystemTimeAsFileTime(FILETIME *);
	__declspec(dllimport) HANDLE FindFirstFileW(LPCWSTR, WIN32_FIND_DATAW *);
	__declspec(dllimport) BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW *);
	__declspec(dllimport) BOOL FindClose(HANDLE);
}

/* ---------- constants */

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

static_assert(sizeof(s_windows_file_reference_info) == FILE_REFERENCE_SIZE);
static_assert(sizeof(find_files_state) == FIND_FILE_DATA_SIZE);
static_assert(sizeof(file_last_modification_date) >= sizeof(FILETIME));

/* ---------- prototypes */

static void file_error(char const *function_name, s_file_reference const *file);

/* ---------- globals */

static __int64 file_timers[k_number_of_file_timer_types];

static char file_last_cd_drive_name[DRIVE_NAME_LENGTH] = "?:\\";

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
	bool valid = false;

	match_assert(THIS_FILE, 165, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 166, location<=_file_reference_application_relative || strlen(file_location_volume_names[location])>0);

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
}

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
		match_assert(THIS_FILE, 229, false);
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
		match_assert(THIS_FILE, 367, false);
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
		file_error("file_set_writeable", file);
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
		match_assert(THIS_FILE, 405, false);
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

	if (!success)
	{
		file_error("file_set_hidden", file);
	}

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
		match_assert(THIS_FILE, 437, false);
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
		file_error("file_delete", file);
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
		match_assert(THIS_FILE, 473, false);
	}

	if (GetFileAttributesW(full_path_wide) != NONE)
	{
		success = true;
	}
	else
	{
		unsigned long last_error = GetLastError();
		if (last_error != ERROR_FILE_NOT_FOUND && last_error != ERROR_PATH_NOT_FOUND)
		{
			file_error("file_exists", file);
		}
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
		match_assert(THIS_FILE, 515, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, new_full_path, -1, new_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 519, false);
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
		match_assert(THIS_FILE, 557, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, dest_full_path, -1, dest_full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 561, false);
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
	unsigned long disposition = OPEN_EXISTING;
	HANDLE file_handle;
	bool success = false;

	*pErrorCode = _file_open_ok;

	match_assert(THIS_FILE, 597, VALID_BITS(flags, NUMBER_OF_FILE_OPEN_FLAGS));
	match_assert(THIS_FILE, 598, flags & (FLAG(_permission_read_bit)|FLAG(_permission_write_bit)));
	match_assert(THIS_FILE, 599, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_append_bit));
	match_assert(THIS_FILE, 600, TEST_BIT(flags, _permission_write_bit) || !TEST_BIT(flags, _permission_write_allow_read_bit));
	match_assert(THIS_FILE, 601, !(TEST_BIT(flags, _file_open_random_access_bit) && TEST_BIT(flags, _file_open_sequential_scan_bit)));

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

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 678, false);
	}

	if (TEST_BIT(flags, _file_open_truncate_existing_bit))
	{
		disposition = TRUNCATE_EXISTING;
	}

	file_handle = CreateFileW(full_path_wide, permission, share_mode, NULL, disposition, file_attributes, NULL);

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
			match_vwarn(THIS_FILE, 714, false, "unknown file error");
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
			file_error("file_set_position", file);
		}
	}

	return success;
}

unsigned long file_get_eof(s_file_reference const *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_get_eof);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	LARGE_INTEGER file_size = {0};
	BOOL success = GetFileSizeEx(info->file_handle, &file_size);
	unsigned long file_length = file_size.LowPart;

	if (!success)
	{
		file_error("file_get_eof", file);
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
		file_error("file_set_eof", file);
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

	match_assert(THIS_FILE, 839, buffer);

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

	match_assert(THIS_FILE, 879, buffer);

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
	c_file_windows_profile_timer __function_timer(_file_timer_type_get_last_modification_date);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	char full_path[k_maximum_filename_length] = "";
	wchar_t full_path_wide[k_maximum_filename_length] = L"";
	bool success = false;
	WIN32_FILE_ATTRIBUTE_DATA data;

	csmemset(date, 0, sizeof(*date));
	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 931, false);
	}

	if (GetFileAttributesExW(full_path_wide, GetFileExInfoStandard, &data))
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

	match_assert(THIS_FILE, 958, date1 != NULL);
	match_assert(THIS_FILE, 959, date2 != NULL);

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

	match_assert(THIS_FILE, 986, size);

	file_location_get_full_path(info->location, info->path, full_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, full_path, -1, full_path_wide, k_maximum_filename_length))
	{
		match_assert(THIS_FILE, 991, false);
	}

	if (GetFileAttributesExW(full_path_wide, GetFileExInfoStandard, &data))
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

	match_assert(THIS_FILE, 1024, VALID_BITS(flags, NUMBER_OF_FIND_FILES_FLAGS));
	match_assert(THIS_FILE, 1025, !TEST_BIT(info->flags, has_filename_bit));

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
				match_assert(THIS_FILE, 1088, false);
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
			match_assert(THIS_FILE, 1116, false);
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

void file_path_add_name(char *path, char const *name)
{
	if (name[0] != '\0')
	{
		unsigned long dwPathLen = (unsigned long)strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 1392, dwPathLen+1+strlen(name)<k_maximum_filename_length);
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
		unsigned long dwPathLen = (unsigned long)strlen(path);
		char *path_end;

		match_assert(THIS_FILE, 1419, dwPathLen+1+strlen(extension)<k_maximum_filename_length);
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

	for (index = (short)strlen(out_path); index > 0 && out_path[index] != DIRECTORY_SEPARATOR; index--)
	{
	}

	out_path[index] = '\0';
}

void file_path_split(char *path, char **directory, char **parent_directory, char **filename, char **extension, bool has_filename)
{
	short index = (short)strlen(path);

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
				*extension = &path[index] + 1;
			}
		}
		else if (character == DIRECTORY_SEPARATOR)
		{
			if (has_filename && **filename == '\0')
			{
				path[index] = '\0';
				*filename = &path[index] + 1;
			}
			else if (**parent_directory == '\0')
			{
				*parent_directory = &path[index] + 1;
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
	match_assert(THIS_FILE, 1513, path && full_path);

	full_path[0] = '\0';

	if (location != _file_reference_absolute && location > _file_reference_application_relative)
	{
		match_assert(THIS_FILE, 1524, DRIVE_NAME_LENGTH+strlen(path)<k_maximum_filename_length);
		csstrnzcpy(full_path, file_last_cd_drive_name, k_maximum_filename_length);
		csstrnzcat(full_path, path, k_maximum_filename_length);
	}
	else
	{
		csstrnzcpy(full_path, path, k_maximum_filename_length);
	}
}

bool file_read_only(s_file_reference const *file)
{
	c_file_windows_profile_timer __function_timer(_file_timer_type_read_only);
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	bool read_only = false;
	unsigned long file_attributes;

	if (info->file_handle != NULL)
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
			match_assert(THIS_FILE, 1596, false);
		}

		file_attributes = GetFileAttributesW(full_path_wide);
	}

	if (file_attributes != NONE && (file_attributes & FILE_ATTRIBUTE_READONLY))
	{
		read_only = true;
	}

	return read_only;
}

__int64 file_timer_cycles_per_second(void)
{
	return c_stop_watch::cycles_per_second();
}

__int64 file_timer_query(e_file_timer_type timer)
{
	match_assert(THIS_FILE, 1667, IN_RANGE(timer, 0, k_number_of_file_timer_types-1));

	return file_timers[timer];
}

static void file_error(char const *function_name, s_file_reference const *file)
{
	s_windows_file_reference_info const *info = (s_windows_file_reference_info const *)file_reference_get_info((s_file_reference *)file);
	unsigned long windows_error = GetLastError();
	char tempstring[2048];

	FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK, NULL, windows_error, 0, tempstring, sizeof(tempstring), NULL);
	error(_error_silent, "%s('%s') error 0x%08x '%s'", function_name, info->path, windows_error, tempstring);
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

extern "C" __declspec(dllimport) UINT GetTempFileNameA(LPCSTR path, LPCSTR prefix, UINT unique, char *file_name);

bool file_reference_create_temporary(s_file_reference *out_file)
{
	bool success = false;

	char temporary_file_name[MAX_PATH + 1];

	success = GetTempFileNameA(".", "blam", 0, temporary_file_name) != 0;
	if (success)
	{
		file_reference_create_from_path(out_file, temporary_file_name, false);
	}

	return success;
}

bool file_reference_create_temporary_from_path(s_file_reference *out_file, char const *path)
{
	bool success = false;

	char temporary_file_name[MAX_PATH + 1];

	success = GetTempFileNameA(path, "blam", 0, temporary_file_name) != 0;
	if (success)
	{
		file_reference_create_from_path(out_file, temporary_file_name, false);
	}

	return success;
}
