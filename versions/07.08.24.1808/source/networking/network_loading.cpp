/*
NETWORK_LOADING.CPP

Keeps the network alive from a thread of its own while the main thread loads a map.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_globals.h"
#include "networking/network_loading.h"

#include <windows.h>

/* ---------- constants */

enum
{
	k_network_loading_update_milliseconds = 33,
	k_network_loading_exit_milliseconds = 1000
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\network_loading.cpp"

/* ---------- prototypes */

static DWORD WINAPI network_loading_thread(void *parameter);

/* ---------- globals */

static CRITICAL_SECTION g_network_loading_critical_section;
static bool g_network_loading_initialized = false;
static HANDLE g_network_loading_exit_event = NULL;
static HANDLE g_network_loading_thread = NULL;

/* ---------- public code */

/* the name is ours */
void network_loading_process(void)
{
	network_receive();
	network_update();
	network_send();
}

void network_loading_initialize(void)
{
	match_assert(THIS_FILE, 31, !g_network_loading_initialized);

	if (!g_network_loading_initialized)
	{
		g_network_loading_initialized = true;
		g_network_loading_exit_event = CreateEventA(NULL, FALSE, FALSE, NULL);
		if (g_network_loading_exit_event == NULL)
		{
			network_loading_dispose();
			return;
		}

		InitializeCriticalSection(&g_network_loading_critical_section);

		network_loading_process();

		g_network_loading_thread = CreateThread(NULL, 0, network_loading_thread, NULL, 0, NULL);
		if (g_network_loading_thread != NULL)
		{
			SetThreadPriority(g_network_loading_thread, THREAD_PRIORITY_ABOVE_NORMAL);
		}
		else
		{
			network_loading_dispose();
		}
	}
}

void network_loading_dispose(void)
{
	if (g_network_loading_initialized)
	{
		if (g_network_loading_thread)
		{
			SetEvent(g_network_loading_exit_event);

			DWORD wait_result = WaitForSingleObject(g_network_loading_thread, k_network_loading_exit_milliseconds);
			match_assert(THIS_FILE, 85, wait_result!=WAIT_TIMEOUT);

			CloseHandle(g_network_loading_thread);
			g_network_loading_thread = NULL;
		}

		DeleteCriticalSection(&g_network_loading_critical_section);

		if (g_network_loading_exit_event)
		{
			CloseHandle(g_network_loading_exit_event);
			g_network_loading_exit_event = NULL;
		}

		network_loading_process();

		g_network_loading_initialized = false;
	}
}

bool network_loading_initialized(void)
{
	return g_network_loading_initialized;
}

void network_loading_lock(void)
{
	if (g_network_loading_initialized)
	{
		EnterCriticalSection(&g_network_loading_critical_section);
	}
}

void network_loading_unlock(void)
{
	if (g_network_loading_initialized)
	{
		LeaveCriticalSection(&g_network_loading_critical_section);
	}
}

/* ---------- private code */

static DWORD WINAPI network_loading_thread(void *parameter)
{
	DWORD wait_result = WaitForSingleObject(g_network_loading_exit_event, k_network_loading_update_milliseconds);

	while (wait_result == WAIT_TIMEOUT)
	{
		EnterCriticalSection(&g_network_loading_critical_section);

		network_loading_process();

		LeaveCriticalSection(&g_network_loading_critical_section);

		wait_result = WaitForSingleObject(g_network_loading_exit_event, k_network_loading_update_milliseconds);
	}

	match_assert(THIS_FILE, 148, wait_result==WAIT_OBJECT_0);

	return 0;
}
