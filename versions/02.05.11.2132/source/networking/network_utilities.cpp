/*
NETWORK_UTILITIES.CPP
*/

/* ---------- headers */

#include "cseries/cseries_platform.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "interface/user_interface_utilities.h"
#include "math/random_math.h"
#include "networking/network_utilities.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_utilities.cpp"

/* ---------- public code */

bool network_get_random_player_name(wchar_t *name, long name_length)
{
	short string_index = _random_range(get_global_local_random_seed_address(), THIS_FILE, 24, 226, 289);
	wchar_t const *random_name = user_interface_global_string_get(string_index);

	ustrnzcpy(name, random_name, name_length);

	return true;
}

void network_set_machine_name_ascii(char const *name)
{
	wchar_t machine_name[16];

	match_assert(THIS_FILE, 39, name);

	if (ascii_to_wide(name, machine_name, sizeof(machine_name)))
	{
		machine_name[NUMBEROF(machine_name) - 1] = 0;
		network_set_machine_name(machine_name);
	}
	else
	{
		error(_error_silent, "### ERROR '%s' is not a valid machine name (max. name length= %d characters)", machine_name, NUMBEROF(machine_name) - 1);
	}
}

void network_set_machine_name(wchar_t const *name)
{
#ifdef _XBOX
	if (!XSetNicknameW(name, true))
	{
		error(_error_silent, "### ERROR transport_set_machine_name: XSetNickname() failed");
	}
#else
	error(_error_silent, "### ERROR transport_set_machine_name: not supported on pc");
#endif
}

void network_get_machine_name(wchar_t *name, long name_length)
{
	bool success = false;

#ifdef _XBOX
	HANDLE nickname;

	DEBUG_XBOX_MEMORY_CONSUMER("XFindFirstNickname", 78);
	nickname = XFindFirstNicknameW(false, name, name_length);
	if (nickname == INVALID_HANDLE_VALUE)
	{
		if (network_get_random_player_name(name, name_length))
		{
			network_set_machine_name(name);
			success = true;
		}
	}
	else
	{
		XFindClose(nickname);
		success = true;
	}
	xbox_memory_consumer_end();
#else
	DWORD buffer_length = name_length;

	if (GetComputerNameW(name, &buffer_length))
	{
		success = true;
	}
#endif

	if (!success)
	{
		ustrnzcpy(name, L"<unknown>", name_length);
	}
}
