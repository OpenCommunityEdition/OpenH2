/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "source_safe/cVSS.h"
#include "source_safe/cVSSItem.h"
#include "tag_files/files.h"
#include "tag_files/tool_files_windows.h"
#include "toolbox/file_parser.h"

#include <ctype.h>
#include <stdio.h>
#include "cseries/cseries_platform.h"
#include <xboxdbg.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tool_files_windows.cpp"

#define XBOX_DRIVE_NAME "xe:\\"
#define XBOX_COPY_FILE_DATASTORE_NAME "bin\\xbox_copy_file.dat"
#define MACHINE_LIST_SEPARATOR "---<"
#define SOURCE_SAFE_INI_FILE_NAME "\\\\gameshare\\share\\bungie\\prophets\\content\\srcsafe.ini"
#define SOURCE_SAFE_MACHINE_LIST_NAME "$/Test/machinelist.txt"

/* every character is scrambled with an exclusive or */
#define XBOX_SCRAMBLED_ADMINISTRATOR_PASSWORD "_EUrttbk20"

enum
{
	DIRECTORY_SEPARATOR = '\\',
	MAXIMUM_XBOX_NAME_LENGTH = 128,
	MAXIMUM_XBOX_PATH_LENGTH = 512,
	XBOX_RETRY_DELAY = 1000,
	XBOX_ACCESS_ALL = DMPL_PRIV_READ | DMPL_PRIV_WRITE | DMPL_PRIV_CONTROL | DMPL_PRIV_CONFIGURE | DMPL_PRIV_MANAGE,
	XBOX_PASSWORD_SCRAMBLE_MASK = 7
};

/* ---------- prototypes */

static void xbox_get_full_remote_path(char const *file_name, char *full_path, long maximum_length);
static void xbox_get_full_local_path(char const *file_name, char *full_path, long maximum_length);
static bool xbox_recursively_make_remote_directory_containing_file(char const *remote_path);
bool xbox_copy_file_should_copy_file(char const *local_file_name);
void xbox_copy_file_to_update(char const *local_file_name);
bool file_is_source_safe_file(char const *file_name);
bool xbox_set_security(bool enable);
static char *get_local_machine_name(void);
static char *xbdm_result_to_string(unsigned long result);

/* ---------- globals */

static PDM_CONNECTION xbox_connection;
static bool xbox_connection_initialized;
static char xbox_root_directory[MAXIMUM_FILENAME_LENGTH + 1] = "xe:\\halo\\";

/* ---------- public code */

bool xbox_initialize_connection(char const *xbox_name)
{
	if (!xbox_connection_initialized)
	{
		if (!xbox_name || DmSetXboxNameNoRegister(xbox_name) == XBDM_NOERR)
		{
			if (DmOpenConnection(&xbox_connection) != XBDM_NOERR)
			{
				error(_error_silent, "DmOpenConnection failed");
			}
			else
			{
				xbox_connection_initialized = true;
			}
		}
		else
		{
			error(_error_silent, "DmSetXboxNameNoRegister failed");
		}
	}

	return xbox_connection_initialized;
}

bool xbox_terminate_connection(void)
{
	bool was_initialized = xbox_connection_initialized;

	if (xbox_connection_initialized)
	{
		if (DmCloseConnection(xbox_connection) != XBDM_NOERR)
		{
			error(_error_silent, "xbox_terminate_connection failed, what does that mean?");
		}

		xbox_connection_initialized = false;
	}

	return was_initialized;
}

bool xbox_get_target_system_name(char *name, long maximum_length)
{
	bool success = DmGetXboxName(name, (DWORD *)&maximum_length) == XBDM_NOERR;

	return success;
}

void xbox_set_root_directory(char const *root_directory)
{
	long length = strlen(XBOX_DRIVE_NAME) + strlen(root_directory);

	if (length + 1 <= sizeof(xbox_root_directory) - 1)
	{
		strcpy(xbox_root_directory, XBOX_DRIVE_NAME);
		strcat(xbox_root_directory, root_directory);

		if (xbox_root_directory[length - 1] != DIRECTORY_SEPARATOR)
		{
			xbox_root_directory[length] = DIRECTORY_SEPARATOR;
			xbox_root_directory[length + 1] = '\0';
		}
	}
}

static void xbox_get_full_local_path(char const *file_name, char *full_path, long maximum_length)
{
	char current_directory[MAXIMUM_XBOX_PATH_LENGTH];

	GetCurrentDirectory(sizeof(current_directory), current_directory);
	_snprintf(full_path, maximum_length, "%s\\%s", current_directory, file_name);
}

bool xbox_copy_file_from(char const *remote_file_name, char const *local_file_name)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
		char local_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path) - 1);
		xbox_get_full_local_path(local_file_name, local_path, sizeof(local_path) - 1);

		success = DmReceiveFile(local_path, remote_path) == XBDM_NOERR;
	}

	return success;
}

bool xbox_make_directory(char const *remote_directory)
{
	char remote_path[MAXIMUM_FILENAME_LENGTH];
	bool success;

	xbox_get_full_remote_path(remote_directory, remote_path, sizeof(remote_path) - 1);
	success = false;

	if (xbox_connection_initialized)
	{
		DM_FILE_ATTRIBUTES attributes;

		if (DmGetFileAttributes(remote_path, &attributes) == XBDM_NOERR && (attributes.Attributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			success = false;
		}
		else
		{
			success = DmMkdir(remote_path) == XBDM_NOERR;
		}
	}

	return success;
}

static bool xbox_recursively_make_remote_directory_containing_file(char const *remote_path)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		bool parent_missing;
		bool directory_exists;

		do
		{
			char directory[MAXIMUM_XBOX_PATH_LENGTH];
			char *separator;

			directory_exists = false;
			parent_missing = false;
			strcpy(directory, remote_path);
			separator = strrchr(directory, DIRECTORY_SEPARATOR);

			while (separator != NULL && strrchr(separator - 1, DIRECTORY_SEPARATOR) != NULL)
			{
				DM_FILE_ATTRIBUTES attributes;

				*separator = '\0';

				if ((DmGetFileAttributes(directory, &attributes) == XBDM_NOERR && (attributes.Attributes & FILE_ATTRIBUTE_DIRECTORY)) || DmMkdir(directory) == XBDM_NOERR)
				{
					directory_exists = true;
					break;
				}

				parent_missing = true;
				separator = strrchr(directory, DIRECTORY_SEPARATOR);
			}

		} while (directory_exists && parent_missing);

		if (directory_exists)
		{
			success = true;
		}
	}

	return success;
}

bool xbox_copy_file_should_copy_file(char const *local_file_name)
{
	bool should_copy = true;
	HANDLE file = CreateFile(local_file_name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		char field_name[MAXIMUM_FILENAME_LENGTH + 1];
		char xbox_name[MAXIMUM_XBOX_NAME_LENGTH];
		FILETIME write_time;

		xbox_get_target_system_name(xbox_name, sizeof(xbox_name));
		sprintf(field_name, "%s.%s", local_file_name, xbox_name);

		if (GetFileTime(file, NULL, NULL, &write_time))
		{
			FILETIME copied_write_time;

			if (datastore_read(XBOX_COPY_FILE_DATASTORE_NAME, field_name, sizeof(copied_write_time), &copied_write_time)
				&& write_time.dwHighDateTime == copied_write_time.dwHighDateTime
				&& write_time.dwLowDateTime == copied_write_time.dwLowDateTime)
			{
				should_copy = false;
			}
		}

		CloseHandle(file);
	}

	return should_copy;
}

void xbox_copy_file_to_update(char const *local_file_name)
{
	HANDLE file = CreateFile(local_file_name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		char field_name[MAXIMUM_FILENAME_LENGTH + 1];
		char xbox_name[MAXIMUM_XBOX_NAME_LENGTH];
		FILETIME write_time;

		xbox_get_target_system_name(xbox_name, sizeof(xbox_name));
		sprintf(field_name, "%s.%s", local_file_name, xbox_name);

		if (GetFileTime(file, NULL, NULL, &write_time))
		{
			datastore_write(XBOX_COPY_FILE_DATASTORE_NAME, field_name, sizeof(write_time), &write_time);
		}

		CloseHandle(file);
	}
}

bool xbox_copy_file_to(char const *local_file_name, char const *remote_file_name, bool only_if_modified)
{
	bool success = false;

	if (GetFileAttributes(local_file_name) != NONE)
	{
		if (xbox_connection_initialized)
		{
			char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
			DM_FILE_ATTRIBUTES attributes;
			bool remote_file_exists;

			xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path) - 1);
			remote_file_exists = DmGetFileAttributes(remote_path, &attributes) == XBDM_NOERR;

			if (!only_if_modified || !remote_file_exists || xbox_copy_file_should_copy_file(local_file_name))
			{
				char local_path[MAXIMUM_XBOX_PATH_LENGTH];
				HRESULT result;

				if (remote_file_exists && (attributes.Attributes & FILE_ATTRIBUTE_READONLY))
				{
					attributes.Attributes = FILE_ATTRIBUTE_NORMAL;
					DmSetFileAttributes(remote_path, &attributes);
				}

				xbox_get_full_local_path(local_file_name, local_path, sizeof(local_path) - 1);
				printf("%s => %s\n", local_path, remote_path);

				if (DmDeleteFile(remote_path, FALSE) != XBDM_CANNOTACCESS)
				{
					result = DmSendFile(local_path, remote_path);

					if (result == XBDM_NOERR)
					{
						if (only_if_modified)
						{
							xbox_copy_file_to_update(local_file_name);
						}

						success = true;
					}
					else if (xbox_recursively_make_remote_directory_containing_file(remote_path))
					{
						while (!success)
						{
							result = DmSendFile(local_path, remote_path);

							if (result == XBDM_NOERR)
							{
								success = true;
							}
							else if (result == XBDM_CONNECTIONLOST)
							{
								error(_error_silent, "DmSendFile() failed, connection to xbox lost... trying to reconnect");
								xbox_terminate_connection();

								if (!xbox_initialize_connection(NULL))
								{
									error(_error_silent, "unable to reconnect to xbox; trying again... (ctrl+c to abort)");
									Sleep(XBOX_RETRY_DELAY);
								}
							}
							else
							{
								error(_error_silent, "DmSendFile() failed: hr 0x%08X (%s); trying again... (ctrl+c to abort)", result, xbdm_result_to_string(result));
								Sleep(XBOX_RETRY_DELAY);
							}
						}

						if (only_if_modified)
						{
							xbox_copy_file_to_update(local_file_name);
						}

						success = true;
					}
					else
					{
						error(_error_silent, "xbox copy failed: hr 0x%08X (%s)", result, xbdm_result_to_string(result));
					}
				}
				else
				{
					error(_error_silent, "DmDeleteFile failed: xbox has this file open (try quitting halo)");
				}

				if (!success)
				{
					error(_error_silent, "xbox copy failed on %s => %s", local_path, remote_path);
				}
			}
			else
			{
				success = true;
			}
		}
	}
	else
	{
		SetLastError(ERROR_SUCCESS);
		success = true;
	}

	return success;
}

bool file_is_source_safe_file(char const *file_name)
{
	bool source_safe_file = false;
	char const *source_safe_file_names[] =
	{
		"mssccprj.scc",
		"vssver.scc",
		NULL
	};

	for (long index = 0; source_safe_file_names[index]; index++)
	{
		if (strcmp(file_name, source_safe_file_names[index]) == 0)
		{
			source_safe_file = true;
		}
	}

	return source_safe_file;
}

bool xbox_copy_directory_to(char const *local_directory, char const *remote_directory, bool recursive, bool only_if_modified)
{
	bool success = true;
	char search_path[MAXIMUM_FILENAME_LENGTH + 1];
	WIN32_FIND_DATA find_data;
	HANDLE find_handle;

	sprintf(search_path, "%s\\*", local_directory);
	find_handle = FindFirstFile(search_path, &find_data);

	if (find_handle != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (recursive && strcmp(find_data.cFileName, ".") != 0 && strcmp(find_data.cFileName, "..") != 0)
				{
					char local_path[MAXIMUM_FILENAME_LENGTH + 1];
					char remote_path[MAXIMUM_FILENAME_LENGTH + 1];

					sprintf(local_path, "%s\\%s", local_directory, find_data.cFileName);
					sprintf(remote_path, "%s\\%s", remote_directory, find_data.cFileName);
					success &= xbox_copy_directory_to(local_path, remote_path, recursive, only_if_modified);
				}
			}
			else if (!file_is_source_safe_file(find_data.cFileName))
			{
				char local_path[MAXIMUM_FILENAME_LENGTH + 1];
				char remote_path[MAXIMUM_FILENAME_LENGTH + 1];

				sprintf(local_path, "%s\\%s", local_directory, find_data.cFileName);
				sprintf(remote_path, "%s\\%s", remote_directory, find_data.cFileName);
				success &= xbox_copy_file_to(local_path, remote_path, only_if_modified);
			}
		} while (FindNextFile(find_handle, &find_data));

		FindClose(find_handle);
	}

	xbox_make_directory(remote_directory);

	return success;
}

bool xbox_delete_file(char const *remote_file_name)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path) - 1);

		if (DmDeleteFile(remote_path, FALSE) == XBDM_NOERR)
		{
			success = true;
		}
	}

	return success;
}

bool xbox_is_secure(void)
{
	bool secure = false;

	if (xbox_connection_initialized)
	{
		BOOL security_enabled;

		if (DmIsSecurityEnabled(&security_enabled) != XBDM_NOERR)
		{
			secure = false;
		}
		else
		{
			secure = security_enabled != FALSE;
		}
	}

	return secure;
}

bool xbox_set_security(bool enable)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		if (DmEnableSecurity(enable ? TRUE : FALSE) == XBDM_NOERR)
		{
			success = true;
		}
	}

	return success;
}

bool xbox_add_user_access(char const *user_name, unsigned long access)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		if (DmAddUser(user_name, access) == XBDM_NOERR)
		{
			success = true;
		}
	}

	return success;
}

static char *get_local_machine_name(void)
{
	return getenv("COMPUTERNAME");
}

void get_machine_list_from_source_safe(char **local_path_to_machine_list)
{
	char user_name[256];
	DWORD user_name_length = sizeof(user_name) - 1;
	bool was_logged_on = cVSS::LoggedOn();
	char *error_string = NULL;

	match_assert(THIS_FILE, 623, local_path_to_machine_list);

	GetUserName(user_name, &user_name_length);

	if (!was_logged_on)
	{
		error_string = cVSS::Login(SOURCE_SAFE_INI_FILE_NAME, user_name, "");
	}

	if (error_string)
	{
		error(_error_log, "Error in SS Login: %s", error_string);
		cVSS::Logoff();
	}
	else
	{
		cVSSItem *machine_list_item = cVSS::GetItem(SOURCE_SAFE_MACHINE_LIST_NAME);

		if (machine_list_item)
		{
			machine_list_item->LocalPath(local_path_to_machine_list);
			error_string = machine_list_item->GetLatest();

			if (error_string)
			{
				error(_error_log, "Error in SS GetLatest: %s", error_string);
			}
		}

		if (!was_logged_on)
		{
			cVSS::Logoff();
		}
	}
}

bool update_xbox_security_with_machine_list(char const *xbox_name, char const *machine_list_file_name)
{
	bool success = false;
	file_reference machine_list_file;

	match_assert(THIS_FILE, 670, machine_list_file_name);

	file_reference_create_from_path(&machine_list_file, machine_list_file_name, false);

	if (file_exists(&machine_list_file))
	{
		if (xbox_initialize_connection(xbox_name))
		{
			if (xbox_copy_file_should_copy_file(machine_list_file_name))
			{
				bool secure;

				if (xbox_is_secure())
				{
					secure = true;
				}
				else
				{
					secure = false;

					if (DmUseSharedConnection(TRUE) == XBDM_NOERR)
					{
						secure = xbox_set_security(true);

						if (secure)
						{
							char password[MAXIMUM_XBOX_NAME_LENGTH + 1];
							char *character = password;
							char const *scrambled_character = XBOX_SCRAMBLED_ADMINISTRATOR_PASSWORD;

							secure = xbox_add_user_access(get_local_machine_name(), XBOX_ACCESS_ALL) && secure;

							while (*scrambled_character)
							{
								*character++ = *scrambled_character++ ^ XBOX_PASSWORD_SCRAMBLE_MASK;
							}

							*character = '\0';
							secure = DmSetAdminPassword(password) == XBDM_NOERR && secure;
						}
					}

					secure = DmUseSharedConnection(FALSE) == XBDM_NOERR && secure;
				}

				if (secure)
				{
					long machine_count = 0;
					unsigned long size = 0;
					char *machine_list = (char *)file_read_into_memory(&machine_list_file, &size);
					file_parser parser(machine_list);

					if (machine_list)
					{
						printf("Updating xbox access...\n");

						while (parser.try_to_advance_line())
						{
							char machine_name[MAXIMUM_XBOX_NAME_LENGTH + 1];
							char *character = machine_name;

							parser.get_string(machine_name, MAXIMUM_XBOX_NAME_LENGTH, '\t');

							while (*character && !isspace(*character))
							{
								character++;
							}

							if (*character)
							{
								*character = '\0';
							}

							if (strncmp(machine_name, MACHINE_LIST_SEPARATOR, strlen(MACHINE_LIST_SEPARATOR)) != 0 && xbox_add_user_access(machine_name, XBOX_ACCESS_ALL))
							{
								machine_count++;
							}
						}

						match_free(THIS_FILE, 760, machine_list);
						printf("Added access permission for %i new machine(s)\n", machine_count);
						printf("Done\n");
						xbox_copy_file_to_update(machine_list_file_name);
						success = true;
					}
					else
					{
						error(_error_log, "Failed to read from machine list file?");
					}
				}
				else
				{
					error(_error_log, "Xbox security setting unable to be verified");
				}
			}
		}
		else
		{
			error(_error_log, "Failed to connect to xbox");
		}

		xbox_terminate_connection();
	}
	else
	{
		error(_error_log, "Machine list file %s does not exist", machine_list_file_name);
	}

	return success;
}

/* ---------- private code */

static void xbox_get_full_remote_path(char const *file_name, char *full_path, long maximum_length)
{
	_snprintf(full_path, maximum_length, "%s%s", xbox_root_directory, file_name);
}

static char *xbdm_result_to_string(unsigned long result)
{
	char *string = "<unknown>";

	if (result == XBDM_NOERR)
	{
		string = "XBDM_NOERR";
	}
	else if (result == XBDM_UNDEFINED)
	{
		string = "XBDM_UNDEFINED";
	}
	else if (result == XBDM_MAXCONNECT)
	{
		string = "XBDM_MAXCONNECT";
	}
	else if (result == XBDM_NOSUCHFILE)
	{
		string = "XBDM_NOSUCHFILE";
	}
	else if (result == XBDM_NOMODULE)
	{
		string = "XBDM_NOMODULE";
	}
	else if (result == XBDM_MEMUNMAPPED)
	{
		string = "XBDM_MEMUNMAPPED";
	}
	else if (result == XBDM_NOTHREAD)
	{
		string = "XBDM_NOTHREAD";
	}
	else if (result == XBDM_INVALIDCMD)
	{
		string = "XBDM_INVALIDCMD";
	}
	else if (result == XBDM_NOTSTOPPED)
	{
		string = "XBDM_NOTSTOPPED";
	}
	else if (result == XBDM_MUSTCOPY)
	{
		string = "XBDM_MUSTCOPY";
	}
	else if (result == XBDM_ALREADYEXISTS)
	{
		string = "XBDM_ALREADYEXISTS";
	}
	else if (result == XBDM_DIRNOTEMPTY)
	{
		string = "XBDM_DIRNOTEMPTY";
	}
	else if (result == XBDM_BADFILENAME)
	{
		string = "XBDM_BADFILENAME";
	}
	else if (result == XBDM_CANNOTCREATE)
	{
		string = "XBDM_CANNOTCREATE";
	}
	else if (result == XBDM_CANNOTACCESS)
	{
		string = "XBDM_CANNOTACCESS";
	}
	else if (result == XBDM_DEVICEFULL)
	{
		string = "XBDM_DEVICEFULL";
	}
	else if (result == XBDM_NOTDEBUGGABLE)
	{
		string = "XBDM_NOTDEBUGGABLE";
	}
	else if (result == XBDM_BADCOUNTTYPE)
	{
		string = "XBDM_BADCOUNTTYPE";
	}
	else if (result == XBDM_COUNTUNAVAILABLE)
	{
		string = "XBDM_COUNTUNAVAILABLE";
	}
	else if (result == XBDM_CANNOTCONNECT)
	{
		string = "XBDM_CANNOTCONNECT";
	}
	else if (result == XBDM_CONNECTIONLOST)
	{
		string = "XBDM_CONNECTIONLOST";
	}
	else if (result == XBDM_FILEERROR)
	{
		string = "XBDM_FILEERROR";
	}
	else if (result == XBDM_ENDOFLIST)
	{
		string = "XBDM_ENDOFLIST";
	}
	else if (result == XBDM_BUFFER_TOO_SMALL)
	{
		string = "XBDM_BUFFER_TOO_SMALL";
	}
	else if (result == XBDM_NOTXBEFILE)
	{
		string = "XBDM_NOTXBEFILE";
	}
	else if (result == XBDM_MEMSETINCOMPLETE)
	{
		string = "XBDM_MEMSETINCOMPLETE";
	}
	else if (result == XBDM_NOXBOXNAME)
	{
		string = "XBDM_NOXBOXNAME";
	}
	else if (result == XBDM_NOERRORSTRING)
	{
		string = "XBDM_NOERRORSTRING";
	}
	else if (result == XBDM_CONNECTED)
	{
		string = "XBDM_CONNECTED";
	}
	else if (result == XBDM_MULTIRESPONSE)
	{
		string = "XBDM_MULTIRESPONSE";
	}
	else if (result == XBDM_BINRESPONSE)
	{
		string = "XBDM_BINRESPONSE";
	}
	else if (result == XBDM_READYFORBIN)
	{
		string = "XBDM_READYFORBIN";
	}
	else if (result == XBDM_DEDICATED)
	{
		string = "XBDM_DEDICATED";
	}

	return string;
}
