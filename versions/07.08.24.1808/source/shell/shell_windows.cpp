/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "shell/shell_xbox.h"

#include <ctype.h>
#include <stdio.h>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#endif
#include <windows.h>
#include <wtsapi32.h>

/* ---------- constants */

#define THIS_FILE "..\\shell\\shell_windows.cpp"

/* ---------- public code */

bool shell_has_console_window(void)
{
	return GetConsoleWindow() != NULL;
}

bool shell_check_version(void)
{
	bool valid = true;

	return valid;
}

e_shell_user_choice shell_ask_user(char const *message, char const *caption, e_shell_user_query query_type)
{
	e_shell_user_choice choice = _shell_user_cancel;

	match_assert(THIS_FILE, 1007, IN_RANGE(query_type, 0, k_number_of_shell_user_queries-1));

	if (!shell_has_console_window())
	{
		UINT const message_box_flags[k_number_of_shell_user_queries] = {MB_YESNO, MB_YESNOCANCEL, MB_OK};
		int result;

		match_assert(THIS_FILE, 1020, query_type>=0 && query_type < _countof(message_box_flags));
		result = MessageBoxA(NULL, message, caption, message_box_flags[query_type] | MB_TASKMODAL);

		switch (result)
		{
		case IDYES:
			choice = _shell_user_yes;
			break;
		case IDNO:
			choice = _shell_user_no;
			break;
		case IDCANCEL:
			choice = _shell_user_cancel;
			break;
		case IDOK:
			choice = _shell_user_ok;
			break;
		default:
			match_vwarn(THIS_FILE, 1043, false, NULL);
			break;
		}
	}
	else
	{
		char const *const query_strings[k_number_of_shell_user_queries] = {"(Y/N)", "(Y/N/C)", ""};

		if (FLAG(query_type) & (FLAG(_shell_query_yes_no) | FLAG(_shell_query_yes_no_cancel)))
		{
			bool done = false;

			while (!done)
			{
				char inputbuf[256];

				printf("%s %s: ", message, query_strings[query_type]);
				if (fgets(inputbuf, sizeof(inputbuf), stdin))
				{
					switch (tolower(inputbuf[0]))
					{
					case 'y':
						choice = _shell_user_yes;
						done = true;
						break;
					case 'n':
						choice = _shell_user_no;
						done = true;
						break;
					case 'c':
						if (query_type == _shell_query_yes_no_cancel)
						{
							choice = _shell_user_cancel;
							done = true;
						}
						break;
					default:
						done = false;
						break;
					}
				}
			}
		}
		else
		{
			printf("%s\n", message);
		}
	}

	return choice;
}

bool shell_get_system_identifier(char *string, long string_length)
{
	char user_name[16];
	char system_name[16];
	DWORD user_name_length = sizeof(user_name);
	DWORD system_name_length = sizeof(system_name);
	bool success = true;

	success = success && GetUserNameA(user_name, &user_name_length);
	success = success && GetComputerNameA(system_name, &system_name_length);

	if (success)
	{
		csnzprintf(string, string_length, string_length, "%s@%s", user_name, system_name);
	}

	return success;
}

/* Nobody calls this one: the name is a guess. */
bool shell_is_remote_session(void)
{
	bool remote = false;
#ifdef TAG_BUILD
	LPWSTR buffer;
#else
	LPSTR buffer;
#endif
	DWORD buffer_size;

	if (GetSystemMetrics(SM_REMOTESESSION) &&
#ifdef TAG_BUILD
		WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSClientName, &buffer, &buffer_size) &&
#else
		WTSQuerySessionInformationA(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSClientName, &buffer, &buffer_size) &&
#endif
		buffer)
	{
		if (*buffer)
		{
			remote = true;
		}

		WTSFreeMemory(buffer);
	}

	return remote;
}
