/* ---------- headers */

#include "cseries/cseries.h"
#include "shell/shell_xbox.h"

#include <xtl.h>
#include <xbdm.h>

/* ---------- public code */

e_shell_user_choice shell_ask_user(char const *message, char const *caption, e_shell_user_query query_type)
{
	e_shell_user_choice choice = _shell_user_cancel;

	return choice;
}

bool shell_check_version(void)
{
	return true;
}

bool shell_get_system_identifier(char *string, long string_length)
{
	bool success = false;
	unsigned long size = string_length;

	if (DmGetXboxName(string, &size) == XBDM_NOERR)
	{
		success = true;
	}

	return success;
}
