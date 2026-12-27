/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "shell/shell_xbox.h"

#include <ctype.h>
#include <stdio.h>
#define _WIN32_WINNT 0x0500
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shell\\shell_windows.cpp"

/* ---------- public code */

bool shell_has_console_window(void)
{
	return GetConsoleWindow() != NULL;
}

bool shell_check_version(void)
{
	return true;
}

e_shell_user_choice shell_ask_user(char const *message, char const *caption, e_shell_user_query query_type)
{
	e_shell_user_choice choice = _shell_user_cancel;

	match_assert(THIS_FILE, 378, IN_RANGE(query_type, 0, k_number_of_shell_user_queries-1));

	if (!GetConsoleWindow())
	{
		UINT const message_box_flags[k_number_of_shell_user_queries] = {MB_YESNO, MB_YESNOCANCEL, MB_OK};

		switch (MessageBox(NULL, message, caption, message_box_flags[query_type] | MB_TASKMODAL))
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
			match_vwarn(THIS_FILE, 412, false, NULL);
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
	bool success;
	char user_name[16];
	char system_name[16];
	DWORD user_name_length = sizeof(user_name);
	DWORD system_name_length = sizeof(system_name);

	if (GetUserName(user_name, &user_name_length) && GetComputerName(system_name, &system_name_length))
	{
		success = true;
		csnzprintf(string, string_length, "%s@%s", user_name, system_name);
	}
	else
	{
		success = false;
	}

	return success;
}
