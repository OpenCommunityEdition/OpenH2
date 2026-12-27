/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/system_headers.h"
#include "memory/static_arrays.h"
#include "networking/tools/xbox_connection_manager.h"
#include "shell/shell_xbox.h"
#include "source_control/source_control.h"
#include "tag_files/files.h"
#include "tag_files/tool_files_windows.h"
#include "toolbox/file_parser.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <xboxdbg.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tool_files_windows.cpp"

#define XBOX_DRIVE_NAME "xe:\\"
#define XBOX_COPY_FILE_DATASTORE_NAME "bin\\xbox_copy_file.dat"
#define MACHINE_LIST_FILE_NAME "bin\\machinelist.txt"

/* every character is scrambled with an exclusive or */
#define XBOX_SCRAMBLED_ADMINISTRATOR_PASSWORD "_EUrttbk20"

enum
{
	DIRECTORY_SEPARATOR = '\\',
	MAXIMUM_XBOX_NAME_LENGTH = 128,
	MAXIMUM_XBOX_PATH_LENGTH = 512,
	MAXIMUM_XBOX_FILE_NAME_LENGTH = 256,
	MAXIMUM_XBOX_COMMAND_LENGTH = 1024,
	XBOX_STATUS_RESPONSE_PREFIX_LENGTH = 5,
	XBOX_REBOOT_DELAY = 5000,
	XBOX_ACCESS_ALL = DMPL_PRIV_READ | DMPL_PRIV_WRITE | DMPL_PRIV_CONTROL | DMPL_PRIV_CONFIGURE | DMPL_PRIV_MANAGE,
	XBOX_PASSWORD_SCRAMBLE_MASK = 7
};

/* ---------- classes */

/* The names of these classes are inferred. They decide what to do when a command to the Xbox fails: whether to try again, usually by asking. */
class c_xbox_result_handler
{
public:
	c_xbox_result_handler() : m_retry(false), m_success(false)
	{
	}

	void process_result(HRESULT result);

	bool retry() const
	{
		return m_retry;
	}

	bool success() const
	{
		return m_success;
	}

	void set_retry(bool retry)
	{
		m_retry = retry;
	}

	void set_success(bool success)
	{
		m_success = success;
	}

protected:
	virtual void handle_error(HRESULT result) = 0;

private:
	bool m_retry;
	bool m_success;
};

class c_xbox_create_file_result_handler : public c_xbox_result_handler
{
public:
	c_xbox_create_file_result_handler(char const *file_name) : m_file_name(file_name)
	{
	}

protected:
	virtual void handle_error(HRESULT result);

	char const *m_file_name;
};

class c_xbox_message_result_handler : public c_xbox_result_handler
{
public:
	c_xbox_message_result_handler(char const *message)
	{
		csstrnzcpy(m_message, message, sizeof(m_message));
	}

protected:
	virtual void handle_error(HRESULT result);

	char m_message[256];
};

/* ---------- prototypes */

static void xbox_get_full_remote_path(char const *file_name, char *full_path, long maximum_length);
static void xbox_get_full_local_path(char const *file_name, char *full_path, long maximum_length);
static bool xbox_make_remote_directories_containing_file(char const *remote_path);
bool xbox_copy_file_should_copy_file(char const *local_file_name);
void xbox_copy_file_to_update(char const *local_file_name);
bool file_is_source_safe_file(char const *file_name);
bool xbox_set_security(bool enable);
static e_shell_user_choice xbox_ask_user(char const *format, char const *caption);
HRESULT xbox_send_partial_file(PDM_CONNECTION connection, char const *remote_path, unsigned long offset, void const *buffer, unsigned long size);
static char *get_local_machine_name(void);
static char *xbdm_result_to_string(unsigned long result);

/* ---------- globals */

static PDM_CONNECTION xbox_connection;
static bool xbox_connection_initialized;
static char xbox_root_directory[MAXIMUM_XBOX_FILE_NAME_LENGTH] = "xe:\\halo2\\";

/* ---------- public code */

bool xbox_initialize_connection(char const *xbox_name)
{
	if (!xbox_connection_initialized)
	{
		if (!xbox_name || DmSetXboxNameNoRegister(xbox_name) == XBDM_NOERR)
		{
			if (DmOpenConnection(&xbox_connection) != XBDM_NOERR)
			{
				xbox_connection = NULL;
				error(_error_silent, "DmOpenConnection failed");
			}
			else
			{
				xbox_connection_set_xbox_name(xbox_name);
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
		xbox_connection_dispose();
		xbox_connection_initialized = false;
		xbox_connection = NULL;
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

	if (length + 1 < sizeof(xbox_root_directory))
	{
		csstrnzcpy(xbox_root_directory, XBOX_DRIVE_NAME, sizeof(xbox_root_directory));
		csstrnzcat(xbox_root_directory, root_directory, sizeof(xbox_root_directory));

		if (xbox_root_directory[length - 1] != DIRECTORY_SEPARATOR)
		{
			xbox_root_directory[length] = DIRECTORY_SEPARATOR;
			xbox_root_directory[length + 1] = '\0';
		}
	}
}

static void xbox_get_full_remote_path(char const *file_name, char *full_path, long maximum_length)
{
	csnzprintf(full_path, maximum_length, "%s%s", xbox_root_directory, file_name);
}

static void xbox_get_full_local_path(char const *file_name, char *full_path, long maximum_length)
{
	char current_directory[MAXIMUM_XBOX_PATH_LENGTH];

	GetCurrentDirectoryA(sizeof(current_directory), current_directory);
	csnzprintf(full_path, maximum_length, "%s\\%s", current_directory, file_name);
}

bool xbox_make_directory(char const *remote_directory)
{
	char remote_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];
	bool success;

	xbox_get_full_remote_path(remote_directory, remote_path, sizeof(remote_path));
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

bool xbox_copy_file_should_copy_file(char const *local_file_name)
{
	bool should_copy = true;
	HANDLE file = CreateFileA(local_file_name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		char field_name[MAXIMUM_XBOX_FILE_NAME_LENGTH];
		char xbox_name[MAXIMUM_XBOX_NAME_LENGTH];
		FILETIME write_time;

		xbox_get_target_system_name(xbox_name, sizeof(xbox_name));
		csnzprintf(field_name, sizeof(field_name) - 1, "%s.%s", local_file_name, xbox_name);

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
	HANDLE file = CreateFileA(local_file_name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		char field_name[MAXIMUM_XBOX_FILE_NAME_LENGTH];
		char xbox_name[MAXIMUM_XBOX_NAME_LENGTH];
		FILETIME write_time;

		xbox_get_target_system_name(xbox_name, sizeof(xbox_name));
		csnzprintf(field_name, sizeof(field_name) - 1, "%s.%s", local_file_name, xbox_name);

		if (GetFileTime(file, NULL, NULL, &write_time))
		{
			datastore_write(XBOX_COPY_FILE_DATASTORE_NAME, field_name, sizeof(write_time), &write_time);
		}
		CloseHandle(file);
	}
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

bool xbox_delete_file(char const *remote_file_name)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

		if (DmDeleteFile(remote_path, FALSE) == XBDM_NOERR)
		{
			success = true;
		}
	}

	return success;
}

HRESULT xbox_send_partial_file(PDM_CONNECTION connection, char const *remote_path, unsigned long offset, void const *buffer, unsigned long size)
{
	char command[MAXIMUM_XBOX_COMMAND_LENGTH];
	c_stop_watch stop_watch;
	HRESULT result;
	DWORD response_length;

	if (!remote_path || !buffer)
	{
		return E_INVALIDARG;
	}

	csnzprintf(command, sizeof(command), "WRITEFILE NAME=\"%s\" OFFSET=%lu LENGTH=%lu", remote_path, offset, size);
	result = DmSendCommand(connection, command, NULL, NULL);
	if (result != XBDM_READYFORBIN)
	{
		return result;
	}

	result = DmSendBinary(connection, buffer, size);
	if (SUCCEEDED(result))
	{
		response_length = sizeof(command);
		result = DmReceiveStatusResponse(connection, command, &response_length);
		if (SUCCEEDED(result))
		{
			unsigned long size_written;

			for (response_length = 0; response_length < XBOX_STATUS_RESPONSE_PREFIX_LENGTH && command[response_length]; response_length++)
			{
			}

			if (response_length < XBOX_STATUS_RESPONSE_PREFIX_LENGTH || !sscanf(&command[XBOX_STATUS_RESPONSE_PREFIX_LENGTH], "%lu", &size_written))
			{
				result = XBDM_UNDEFINED;
			}
		}
	}

	return result;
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

void get_machine_list_from_source_control(char const **local_path_to_machine_list)
{
	char user_name[256];
	DWORD user_name_length = sizeof(user_name);
	bool was_initialized = source_control_initialized();

	match_assert(THIS_FILE, 1004, local_path_to_machine_list);

	GetUserNameA(user_name, &user_name_length);

	if (!was_initialized)
	{
		source_control_initialize();
	}

	if (!source_control_logged_on())
	{
		error(_error_delayed, "couldn't log into source control");
	}
	else if (source_control_get_latest_file(MACHINE_LIST_FILE_NAME))
	{
		*local_path_to_machine_list = MACHINE_LIST_FILE_NAME;
	}
	else
	{
		error(_error_delayed, "couldn't retrieve machine list from source control");
	}

	if (!was_initialized)
	{
		source_control_dispose();
	}
}

bool update_xbox_security_with_machine_list(char const *xbox_name, char const *machine_list_file_name)
{
	bool success = false;
	s_file_reference machine_list_file;

	match_assert(THIS_FILE, 1045, machine_list_file_name);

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
						if (!secure)
						{
							error(_error_silent, "!!! Failed to update security (I can't lock the box, have you installed the latest recovery?)!!!\n");
						}
						else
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
					unsigned long machine_count = 0;
					unsigned long size = 0;

					if (file_get_size(&machine_list_file, &size))
					{
						char *machine_list = (char *)match_malloc(THIS_FILE, 1107, size + 1);

						if (machine_list)
						{
							if (file_read_into_buffer(&machine_list_file, machine_list, size))
							{
								machine_list[size] = '\0';
								file_parser parser(machine_list, size, "\r\n");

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

									if (xbox_add_user_access(machine_name, XBOX_ACCESS_ALL))
									{
										machine_count++;
									}
								}
							}

							match_free(THIS_FILE, 1144, machine_list);

							if (machine_count > 0)
							{
								printf("Added access permission for %i new machine(s)\n", machine_count);
							}
						}

						xbox_copy_file_to_update(machine_list_file_name);
						success = true;
					}
					else
					{
						error(_error_delayed, "Failed to read from machine list file?");
					}
				}
				else
				{
					error(_error_delayed, "Xbox security setting unable to be verified");
				}
			}
		}
		else
		{
			error(_error_delayed, "Failed to connect to xbox");
		}

		xbox_terminate_connection();
	}
	else
	{
		error(_error_delayed, "Machine list file %s does not exist", machine_list_file_name);
	}

	return success;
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

static char *xbox_translate_error(HRESULT result, char *string, long maximum_length)
{
	char description[256];

	DmTranslateErrorA(result, description, sizeof(description));

	csnzprintf(string, maximum_length, "%s: %s", xbdm_result_to_string(result), description);

	return string;
}

static e_shell_user_choice xbox_ask_user(char const *format, char const *caption)
{
	char message[256];
	char xbox_name[64];

	xbox_get_target_system_name(xbox_name, sizeof(xbox_name));

	return shell_ask_user(csnzprintf(message, sizeof(message), format, xbox_name), caption, _shell_query_yes_no);
}

void c_xbox_result_handler::process_result(HRESULT result)
{
	set_success(false);
	set_retry(false);

	if (result == XBDM_NOERR)
	{
		set_success(true);
	}
	else if (result == XBDM_CONNECTIONLOST || result == XBDM_CANNOTCONNECT)
	{
		do
		{
			error(_error_silent, "connection to xbox lost... trying to reconnect");
			xbox_terminate_connection();

			if (xbox_initialize_connection(NULL))
			{
				set_retry(true);
				break;
			}
		} while (xbox_ask_user("Can't connect to %s. Would you like to try to reconnect again?", "Connection error") == _shell_user_yes);
	}
	else if (result == XBDM_DEVICEFULL)
	{
		if (xbox_ask_user("Xbox %s's hard-drive is full.\nYou can try to free space and hit yes to continue, \nor press no to stop the xsync process.", "Full disk") == _shell_user_yes)
		{
			set_retry(true);
		}
	}
	else
	{
		handle_error(result);
	}
}

void c_xbox_create_file_result_handler::handle_error(HRESULT result)
{
	if (result == XBDM_CANNOTACCESS)
	{
		char message[512];
		e_shell_user_choice choice;

		csnzprintf(message, sizeof(message), "Unable to create %s, reboot your xbox? (Y: Reboot, N: Wait, C: Stop)", m_file_name);
		choice = shell_ask_user(message, "xsync blocked", _shell_query_yes_no_cancel);

		if (choice == _shell_user_yes)
		{
			DmReboot(0);
			Sleep(XBOX_REBOOT_DELAY);
			set_retry(true);
		}
		else if (choice == _shell_user_no)
		{
			set_retry(true);
		}
	}
	else
	{
		char question[256];
		char error_string[256];

		xbox_translate_error(result, error_string, sizeof(error_string));
		csnzprintf(question, sizeof(question), "failed to create xbox file %s\r\n%s\r\nWould you like to try again?", m_file_name, error_string);

		if (shell_ask_user(question, xbdm_result_to_string(result), _shell_query_yes_no) == _shell_user_yes)
		{
			set_retry(true);
		}
	}
}

void c_xbox_message_result_handler::handle_error(HRESULT result)
{
	char question[256];
	char error_string[256];

	xbox_translate_error(result, error_string, sizeof(error_string));
	csnzprintf(question, sizeof(question), "%s\r\n%s\r\nWould you like to try again?", m_message, error_string);

	if (shell_ask_user(question, xbdm_result_to_string(result), _shell_query_yes_no) == _shell_user_yes)
	{
		set_retry(true);
	}
}

bool xbox_copy_file_from(char const *remote_file_name, char const *local_file_name)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
		char local_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));
		xbox_get_full_local_path(local_file_name, local_path, sizeof(local_path));

		c_static_string<256> message;
		c_xbox_message_result_handler handler(message.print("xbox retrieval failed on %s => %s", remote_path, local_path));

		do
		{
			HRESULT result = DmReceiveFileA(local_path, remote_path);

			if (result == XBDM_NOSUCHFILE)
			{
				break;
			}
			handler.process_result(result);
		} while (handler.retry());

		success = handler.success();
	}

	return success;
}

static bool xbox_make_remote_directories_containing_file(char const *remote_path)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char directory[MAXIMUM_XBOX_PATH_LENGTH];
		char *separator;
		long directory_index = 0;

		success = true;
		csstrnzcpy(directory, remote_path, sizeof(directory));

		for (separator = strchr(directory, DIRECTORY_SEPARATOR); separator && success; separator = strchr(separator + 1, DIRECTORY_SEPARATOR), directory_index++)
		{
			/* the first one is the drive */
			if (directory_index > 0)
			{
				*separator = '\0';

				c_static_string<256> message;
				c_xbox_message_result_handler handler(message.print("xbox failed to create directory %s", directory));

				HRESULT result;

				do
				{
					result = DmMkdir(directory);
					if (result != XBDM_ALREADYEXISTS)
					{
						handler.process_result(result);
					}
				} while (result != XBDM_ALREADYEXISTS && handler.retry());

				success = result == XBDM_ALREADYEXISTS || handler.success();

				*separator = DIRECTORY_SEPARATOR;
			}
		}
	}

	return success;
}

bool xbox_copy_file_to(char const *local_file_name, char const *remote_file_name, bool only_if_modified)
{
	bool success = false;

	if (GetFileAttributesA(local_file_name) != NONE)
	{
		if (xbox_connection_initialized)
		{
			char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
			DM_FILE_ATTRIBUTES attributes;
			bool remote_file_exists;

			xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));
			remote_file_exists = DmGetFileAttributes(remote_path, &attributes) == XBDM_NOERR;

			bool should_copy = true;

			if (only_if_modified && remote_file_exists)
			{
				should_copy = xbox_copy_file_should_copy_file(local_file_name);
			}

			if (should_copy)
			{
				char local_path[MAXIMUM_XBOX_PATH_LENGTH];
				if (remote_file_exists && (attributes.Attributes & FILE_ATTRIBUTE_READONLY))
				{
					attributes.Attributes = FILE_ATTRIBUTE_NORMAL;
					DmSetFileAttributes(remote_path, &attributes);
				}

				xbox_get_full_local_path(local_file_name, local_path, sizeof(local_path));
				printf("%s => %s\n", local_path, remote_path);

				{
					c_static_string<256> message;
					c_xbox_message_result_handler handler(message.print("Unable to copy %s", local_path, remote_path));

					do
					{
						HRESULT result = DmDeleteFile(remote_path, FALSE);
						if (result != XBDM_NOSUCHFILE)
						{
							handler.process_result(result);
						}
					} while (handler.retry());
				}

				{
					c_static_string<256> message;
					HRESULT result;
					c_xbox_message_result_handler handler(message.print("xbox copy failed on %s => %s", local_path, remote_path));

					do
					{
						result = DmSendFileA(local_path, remote_path);
						if (result == XBDM_NOSUCHFILE)
						{
							xbox_make_remote_directories_containing_file(remote_path);
							result = DmSendFileA(local_path, remote_path);
						}
						handler.process_result(result);
					} while (handler.retry());

					if (handler.success())
					{
						if (only_if_modified)
						{
							xbox_copy_file_to_update(local_file_name);
						}
						success = true;
					}
					else
					{
						error(_error_silent, "xbox copy failed: hr 0x%08X (%s)", result, xbdm_result_to_string(result));
						error(_error_silent, "xbox copy failed on %s => %s", local_path, remote_path);
					}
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

bool xbox_copy_directory_to(char const *local_directory, char const *remote_directory, bool recursive, bool only_if_modified)
{
	bool success = true;
	char search_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];
	WIN32_FIND_DATAA find_data;
	HANDLE find_handle;

	csnzprintf(search_path, sizeof(search_path), "%s\\*", local_directory);
	find_handle = FindFirstFileA(search_path, &find_data);

	if (find_handle != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (recursive && strcmp(find_data.cFileName, ".") != 0 && strcmp(find_data.cFileName, "..") != 0)
				{
					char local_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];
					char remote_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];

					csnzprintf(local_path, sizeof(local_path), "%s\\%s", local_directory, find_data.cFileName);
					csnzprintf(remote_path, sizeof(remote_path), "%s\\%s", remote_directory, find_data.cFileName);
					success &= xbox_copy_directory_to(local_path, remote_path, recursive, only_if_modified);
				}
			}
			else if (!file_is_source_safe_file(find_data.cFileName))
			{
				char local_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];
				char remote_path[MAXIMUM_XBOX_FILE_NAME_LENGTH];

				csnzprintf(local_path, sizeof(local_path), "%s\\%s", local_directory, find_data.cFileName);
				csnzprintf(remote_path, sizeof(remote_path), "%s\\%s", remote_directory, find_data.cFileName);
				success &= xbox_copy_file_to(local_path, remote_path, only_if_modified);
			}
		} while (FindNextFileA(find_handle, &find_data));
		FindClose(find_handle);
	}

	xbox_make_directory(remote_directory);

	return success;
}

bool xbox_file_exists(char const *remote_file_name)
{
	bool exists = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
		DM_FILE_ATTRIBUTES attributes;

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

		c_static_string<256> message;
		c_xbox_message_result_handler handler(message.print("xbox query failed on %s", remote_path));

		do
		{
			HRESULT result = DmGetFileAttributes(remote_path, &attributes);

			if (result == XBDM_NOSUCHFILE)
			{
				break;
			}
			handler.process_result(result);
		} while (handler.retry());

		exists = handler.success();
	}

	return exists;
}

bool xbox_create_file(char const *remote_file_name, unsigned long size, unsigned long flags)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];
		bool overwrite = TEST_BIT(flags, _xbox_create_file_overwrite_bit);
		bool always_set_size = TEST_BIT(flags, _xbox_create_file_always_set_size_bit);

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

		if (xbox_make_remote_directories_containing_file(remote_path))
		{
			xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

			c_xbox_create_file_result_handler handler(remote_path);
			bool exists = false;

			do
			{
				bool set_size = always_set_size;
				HRESULT result;

				if (!set_size)
				{
					DM_FILE_ATTRIBUTES attributes;

					result = DmGetFileAttributes(remote_path, &attributes);
					if (result == XBDM_NOERR)
					{
						if ((!(attributes.Attributes & FILE_ATTRIBUTE_DIRECTORY) && attributes.SizeHigh > 0) || attributes.SizeLow >= size)
						{
							exists = true;
							break;
						}
						set_size = true;
					}
					else if (result == XBDM_NOSUCHFILE)
					{
						set_size = true;
					}
				}

				if (set_size)
				{
					handler.process_result(DmSetFileSize(remote_path, size, overwrite ? CREATE_ALWAYS : OPEN_EXISTING));
				}
				else
				{
					handler.process_result(result);
				}
			} while (handler.retry());

			success = exists ? true : handler.success();
		}
	}

	return success;
}

bool xbox_write_file(char const *remote_file_name, unsigned long offset, void const *buffer, unsigned long size)
{
	bool success = false;

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

		c_static_string<256> message;
		c_xbox_message_result_handler handler(message.print("failed to write to %s", remote_path));

		do
		{
			handler.process_result(xbox_send_partial_file(xbox_connection, remote_path, offset, buffer, size));
		} while (handler.retry());

		success = handler.success();
	}

	return success;
}

bool xbox_read_file(char const *remote_file_name, unsigned long offset, void *buffer, unsigned long size, unsigned long *out_size_read)
{
	bool success = false;

	match_assert(THIS_FILE, 900, buffer || size==0);
	match_assert(THIS_FILE, 901, out_size_read);

	if (xbox_connection_initialized)
	{
		char remote_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(remote_file_name, remote_path, sizeof(remote_path));

		c_static_string<256> message;
		c_xbox_message_result_handler handler(message.print("failed to read from %s", remote_path));

		do
		{
			HRESULT result = DmReadFilePartial(remote_path, offset, (LPBYTE)buffer, size, out_size_read);

			if (result == XBDM_NOSUCHFILE)
			{
				break;
			}
			handler.process_result(result);
		} while (handler.retry());

		success = handler.success();
	}

	return success;
}

bool xbox_rename_file(char const *old_remote_file_name, char const *new_remote_file_name)
{
	bool success = false;

	if (xbox_connection_initialized && xbox_file_exists(old_remote_file_name))
	{
		char old_remote_path[MAXIMUM_XBOX_PATH_LENGTH];
		char new_remote_path[MAXIMUM_XBOX_PATH_LENGTH];

		xbox_get_full_remote_path(old_remote_file_name, old_remote_path, sizeof(old_remote_path));
		xbox_get_full_remote_path(new_remote_file_name, new_remote_path, sizeof(new_remote_path));

		c_static_string<256> message;
		c_xbox_message_result_handler handler(message.print("xbox rename failed on %s=>%s", old_remote_path, new_remote_path));

		do
		{
			HRESULT result = DmRenameFile(old_remote_path, new_remote_path);

			if (result == XBDM_NOSUCHFILE)
			{
				break;
			}
			handler.process_result(result);
		} while (handler.retry());

		success = handler.success();
	}

	return success;
}
