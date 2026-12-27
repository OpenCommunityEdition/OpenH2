#include "mcc/vista.h"

/* The connection to the service of Games for Windows - LIVE that lists dedicated servers. No assertion of the program names this file: the name of it and of its functions are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_service.h"
#include "networking/network_event.h"
#include "shell/shell.h"

/* ---------- constants */

enum
{
	k_title_id = 0x4D53080F,
	k_service_id = 0x4D530818,
	k_service_port = 1000,
	k_test_service_port = 1500,
	k_maximum_provider_name_length = 32
};

/* what this option of the command line is called is unknown */
static e_shell_command_line_flag const k_use_test_service_port_flag = (e_shell_command_line_flag)15;

/* ---------- types */

struct s_locator_service_initialize_info
{
	dword title_id;
	dword service_id;
	word port;
	char provider_name[k_maximum_provider_name_length];
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XLocatorServiceInitialize(s_locator_service_initialize_info const *info, HANDLE *service_handle); /* 5236 */
	long __stdcall XLocatorServiceUnInitialize(HANDLE service_handle); /* 5237 */
}

/* ---------- globals */

static struct
{
	HANDLE handle;
	char provider_name[k_maximum_provider_name_length];
	word port;
} locator_service_globals =
{
	INVALID_HANDLE_VALUE,
	"LocatorV1.4D53080F.RTP.*",
	k_service_port
};

/* ---------- code */

void network_locator_service_set_provider_name(
	char const *provider_name)
{
	strncpy_s(locator_service_globals.provider_name, provider_name, _TRUNCATE);
}

void network_locator_service_use_test_port(
	void)
{
	locator_service_globals.port = k_test_service_port;
}

bool locater_service_successful(
	void)
{
	return locator_service_globals.handle != INVALID_HANDLE_VALUE;
}

bool network_locator_service_initialize(
	void)
{
	if (locator_service_globals.handle == INVALID_HANDLE_VALUE)
	{
		s_locator_service_initialize_info info = { 0 };

		if (strcmp((char const *)shell_get_unknown_data(), "") != 0)
		{
			strncpy_s(locator_service_globals.provider_name, (char const *)shell_get_unknown_data(), _TRUNCATE);
		}
		if (shell_command_line_flag_is_set(k_use_test_service_port_flag))
		{
			locator_service_globals.port = k_test_service_port;
		}

		info.title_id = k_title_id;
		info.service_id = k_service_id;
		info.port = locator_service_globals.port;
		strncpy_s(info.provider_name, locator_service_globals.provider_name, _TRUNCATE);

		long result = XLocatorServiceInitialize(&info, &locator_service_globals.handle);
		if (result < 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("locator: XLocatorServiceInitialize() failed with error 0x%08x", result));
			locator_service_globals.handle = INVALID_HANDLE_VALUE;
			return false;
		}
	}

	return true;
}

void network_locator_service_dispose(
	void)
{
	if (locator_service_globals.handle != INVALID_HANDLE_VALUE)
	{
		XLocatorServiceUnInitialize(locator_service_globals.handle);
		locator_service_globals.handle = INVALID_HANDLE_VALUE;
	}
}
