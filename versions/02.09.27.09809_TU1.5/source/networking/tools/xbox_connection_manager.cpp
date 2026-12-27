/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/tools/xbox_connection_manager.h"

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
