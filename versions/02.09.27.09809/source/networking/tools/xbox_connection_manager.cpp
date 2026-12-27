/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/tools/xbox_connection_manager.h"

#ifdef _XBOX

/* ---------- prototypes */

extern "C" __declspec(dllimport) long __stdcall DmSendNotificationString(char const *sz);

/* ---------- globals */

char const *k_startup_notification_string = "BLAM!AYBABTU";
bool g_sent_notification_once = false;

/* ---------- public code */

void xbox_connection_initialize(void)
{
}

void xbox_connection_dispose(void)
{
}

void xbox_connection_reset(void)
{
}

void xbox_connection_update(void)
{
	if (!g_sent_notification_once)
	{
		DmSendNotificationString(k_startup_notification_string);
		g_sent_notification_once = true;
	}
}

void xbox_connection_set_xbox_name(char const *name)
{
}

#else

#include "networking/tools/remote_command.h"
#include "shell/shell.h"

#include "cseries/system_headers.h"
#include <string.h>
#include <xboxdbg.h>

/* ---------- constants */

/* what the xbox has done so far, in the order in which it happens; the names are inferred */
enum e_xbox_notification
{
	_xbox_notification_none = 0,
	_xbox_notification_reboot,
	_xbox_notification_execution_started,
	_xbox_notification_title_started,
	_xbox_notification_title_running
};

inline ENUM_PREFIX_INCREMENT(e_xbox_notification)

/* ---------- prototypes */

/* of tag_files_sync_pc.cpp: whether a certain file exists; the name is inferred */
bool tag_files_sync_disabled(void);

static dword __stdcall xbox_connection_notification_processor(char const *string);
static dword __stdcall xbox_connection_notify(dword notification, dword parameter);

/* ---------- globals */

char const *k_startup_notification_string = "BLAM!AYBABTU";

static long g_xbox_notification_handled;
static PDMN_SESSION g_xbox_notification_session;
static bool g_xbox_notifications_enabled;
static volatile long g_xbox_notification;

/* ---------- public code */

void xbox_connection_dispose(void)
{
	if (g_xbox_notification_session)
	{
		DmCloseNotificationSession(g_xbox_notification_session);
		g_xbox_notification_session = NULL;
	}
	g_xbox_notification = _xbox_notification_none;
}

void xbox_connection_update(void)
{
	if (g_xbox_notification != _xbox_notification_none)
	{
		e_xbox_notification handled = (e_xbox_notification)g_xbox_notification_handled;
		long current = g_xbox_notification;

		if (handled > current)
		{
			xbox_connection_state_changed(_xbox_connection_state_none);
			handled = _xbox_notification_none;
		}

		while (handled < current)
		{
			++handled;
			switch (handled)
			{
			case _xbox_notification_reboot:
				xbox_connection_state_changed(_xbox_connection_state_rebooting);
				break;
			case _xbox_notification_execution_started:
				xbox_connection_state_changed(_xbox_connection_state_execution_started);
				break;
			case _xbox_notification_title_started:
				xbox_connection_state_changed(_xbox_connection_state_title_started);
				break;
			}
		}

		if (current == g_xbox_notification && g_xbox_notification == _xbox_notification_title_started)
		{
			g_xbox_notification = _xbox_notification_title_running;
		}
		g_xbox_notification_handled = current;
	}
}

static dword __stdcall xbox_connection_notification_processor(
	char const *string)
{
	if (strstr(string, k_startup_notification_string) != NULL)
	{
		g_xbox_notification = _xbox_notification_title_started;
	}
	return 0;
}

static dword __stdcall xbox_connection_notify(
	dword notification,
	dword parameter)
{
	if (notification == DM_EXEC)
	{
		switch (parameter)
		{
		case DMN_EXEC_START:
			if (g_xbox_notification < _xbox_notification_execution_started)
			{
				g_xbox_notification = _xbox_notification_execution_started;
			}
			break;
		case DMN_EXEC_REBOOT:
			g_xbox_notification = _xbox_notification_reboot;
			break;
		}
	}
	return 0;
}

void xbox_connection_initialize(void)
{
	if (!tag_files_sync_disabled() && shell_tool_type() == _shell_tool_interactive)
	{
		g_xbox_notifications_enabled = true;
		DmOpenNotificationSession(DM_PERSISTENT | DM_ASYNCSESSION, &g_xbox_notification_session);
		g_xbox_notification = _xbox_notification_title_running;
		g_xbox_notification_handled = _xbox_notification_title_running;
		if (g_xbox_notification_session)
		{
			DmNotify(g_xbox_notification_session, DM_EXEC, xbox_connection_notify);
			DmRegisterNotificationProcessor(g_xbox_notification_session, "BLAM", (PDM_EXT_NOTIFY_FUNCTION)xbox_connection_notification_processor);
		}
	}
	else
	{
		g_xbox_notifications_enabled = false;
		g_xbox_notification_session = NULL;
		g_xbox_notification = _xbox_notification_none;
		g_xbox_notification_handled = _xbox_notification_none;
	}
}

void xbox_connection_set_xbox_name(
	char const *name)
{
	if (g_xbox_notifications_enabled)
	{
		xbox_connection_dispose();
		DmSetXboxNameNoRegister(name);
		xbox_connection_initialize();
	}
	else
	{
		DmSetXboxNameNoRegister(name);
	}
}

#endif // _XBOX
