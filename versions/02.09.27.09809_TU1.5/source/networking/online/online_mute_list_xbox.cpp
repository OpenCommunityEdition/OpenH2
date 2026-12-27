/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_mute_list_xbox.cpp"

/* ---------- types */

struct s_online_mutelist_globals
{
	long startup_task_index;
	long get_task_indices[k_number_of_controllers];
	_XONLINE_MUTELISTUSER mutelists[k_number_of_controllers][MAX_MUTELISTUSERS];
	long mutelist_counts[k_number_of_controllers];
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineMutelistStartup(void *hWorkEvent, void **phTask);
	long __stdcall XOnlineMutelistGet(dword dwUserIndex, dword dwMaxUsers, void *hWorkEvent, void **phTask, _XONLINE_MUTELISTUSER *pMuteList, long *pdwUsersReturned);
	long __stdcall XOnlineMutelistAdd(dword dwUserIndex, s_xuid xuid);
	long __stdcall XOnlineMutelistRemove(dword dwUserIndex, s_xuid xuid);
}

/* ---------- globals */

s_online_mutelist_globals g_online_mutelist_globals;

/* ---------- public code */

void online_mutelist_initialize(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 41, IN_RANGE(controller_index, _controller0, _controller3));

	g_online_mutelist_globals.startup_task_index = NONE;
	g_online_mutelist_globals.get_task_indices[controller_index] = NONE;
	csmemset(g_online_mutelist_globals.mutelists[controller_index], 0, sizeof(g_online_mutelist_globals.mutelists[controller_index]));
	g_online_mutelist_globals.mutelist_counts[controller_index] = NONE;
}

void online_mutelist_startup(e_controller_index controller_index)
{
	long task_index = NONE;

	match_assert(THIS_FILE, 56, IN_RANGE(controller_index, _controller0, _controller3));

	task_index = g_online_mutelist_globals.startup_task_index;
	if (task_index == NONE)
	{
		task_index = online_get_new_task();
		if (task_index != NONE)
		{
			s_online_task *task = online_task_try_and_get(task_index);
			if (task != NULL)
			{
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMutelistStartup", 71);
				long result = XOnlineMutelistStartup(NULL, &task->handle);
				xbox_memory_consumer_end();

				if (result >= 0)
				{
					online_task_setup(task, _online_task_mutelist_startup, FLAG(_online_task_active_bit), controller_index);

					NETWORK_EVENT(_network_event_level_verbose, ("online:mutelist: XOnlineMutelistStartup() task initiated successfully"));

					g_online_mutelist_globals.startup_task_index = task_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:mutelist: XOnlineMutelistStartup() task failed w/ error 0x%08lX for controller [#%d]", result, controller_index));

					/* an original bug: this should be task_index: the global is still NONE, so the new task is never freed */
					online_task_dispose(g_online_mutelist_globals.startup_task_index);
					g_online_mutelist_globals.startup_task_index = NONE;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:mutelist: failed to get online task we just created!"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:mutelist: failed to allocate task resources for XOnlineMutelistStartup() task"));
		}
	}
}

void online_mutelist_dispose(e_controller_index controller_index)
{
	long startup_task_index = g_online_mutelist_globals.startup_task_index;
	long get_task_index = g_online_mutelist_globals.get_task_indices[controller_index];

	match_assert(THIS_FILE, 112, IN_RANGE(controller_index, _controller0, _controller3));

	if (get_task_index != NONE)
	{
		online_task_dispose(get_task_index);
		g_online_mutelist_globals.get_task_indices[controller_index] = NONE;
		g_online_mutelist_globals.mutelist_counts[controller_index] = NONE;
		csmemset(g_online_mutelist_globals.mutelists[controller_index], 0, sizeof(g_online_mutelist_globals.mutelists[controller_index]));
	}

	if (startup_task_index != NONE && online_task_count_by_type_and_controller(_online_task_mutelist_enumeration, k_any_controller) == 0)
	{
		online_task_dispose(startup_task_index);
		g_online_mutelist_globals.startup_task_index = NONE;
	}
}

void online_mutelist_get(e_controller_index controller_index)
{
	long task_index = NONE;
	s_online_task *existing_task = NULL;

	match_assert(THIS_FILE, 141, IN_RANGE(controller_index, _controller0, _controller3));

	task_index = g_online_mutelist_globals.get_task_indices[controller_index];
	if (task_index != NONE)
	{
		existing_task = online_task_try_and_get(task_index);
	}

	if (existing_task == NULL)
	{
		task_index = online_get_new_task();
		if (task_index != NONE)
		{
			s_online_task *task = online_task_try_and_get(task_index);
			if (task != NULL)
			{
				g_online_mutelist_globals.mutelist_counts[controller_index] = NONE;

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMutelistGet", 167);
				long result = XOnlineMutelistGet(
					controller_index,
					MAX_MUTELISTUSERS,
					NULL,
					&task->handle,
					g_online_mutelist_globals.mutelists[controller_index],
					&g_online_mutelist_globals.mutelist_counts[controller_index]);
				xbox_memory_consumer_end();

				if (result >= 0)
				{
					online_task_setup(task, _online_task_mutelist_enumeration, FLAG(_online_task_active_bit) | FLAG(_online_task_automatic_disposal_bit), controller_index);

					NETWORK_EVENT(_network_event_level_verbose, ("online:mutelist: XOnlineMutelistGet task initiated successfully for controller #%d", controller_index));

					g_online_mutelist_globals.get_task_indices[controller_index] = task_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:mutelist: XOnlineMutelistGet() failed w/ error 0x%08lX", result));

					/* an original bug: as in online_mutelist_startup, the new task is never freed */
					online_task_dispose(g_online_mutelist_globals.get_task_indices[controller_index]);
					g_online_mutelist_globals.get_task_indices[controller_index] = NONE;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:mutelist: failed to allocate task resources for XOnlineMutelistGet"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:mutelist: failed to allocate task resources for XOnlineMutelistGet (no task index)"));
		}
	}
}

void online_mutelist_add(e_controller_index controller_index, _XONLINE_MUTELISTUSER const *player)
{
	long mutelist_count = g_online_mutelist_globals.mutelist_counts[controller_index];

	match_assert(THIS_FILE, 212, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 213, player!=NULL);

	if (online_connection_established())
	{
		if (mutelist_count == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:mutelist: can't add player to mutelist as out mutelist enumeration is not complete #%d", controller_index));
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMutelistAdd", 223);
			long result = XOnlineMutelistAdd(controller_index, player->xuid);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_mutelist_get(controller_index);

				NETWORK_EVENT(_network_event_level_verbose, ("online:mutelist: XOnlineMutelistAdd successful for controller #%d", controller_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:mutelist: XOnlineMutelistAdd() failed w/ error 0x%08lX", result));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:mutelist: XOnlineMutelistAdd() not called because there is no connection to Live"));
	}
}

void online_mutelist_remove(e_controller_index controller_index, _XONLINE_MUTELISTUSER const *player)
{
	long mutelist_count = g_online_mutelist_globals.mutelist_counts[controller_index];

	match_assert(THIS_FILE, 254, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 255, player!=NULL);

	if (online_connection_established())
	{
		if (mutelist_count == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:mutelist: can't remove player from mutelist as out mutelist enumeration is not complete #%d", controller_index));
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMutelistRemove", 265);
			long result = XOnlineMutelistRemove(controller_index, player->xuid);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_mutelist_get(controller_index);

				NETWORK_EVENT(_network_event_level_verbose, ("online:mutelist: XOnlineMutelistRemove successful for controller #%d", controller_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:mutelist: XOnlineMutelistRemove() failed w/ error 0x%08lX", result));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:mutelist: XOnlineMutelistRemove() not called because there is no connection to Live"));
	}
}

_XONLINE_MUTELISTUSER const *online_mutelist_get_list(e_controller_index controller_index, long *mutelist_count)
{
	_XONLINE_MUTELISTUSER const *result = NULL;

	match_assert(THIS_FILE, 296, IN_RANGE(controller_index, _controller0, _controller3));
	match_assert(THIS_FILE, 297, mutelist_count);

	if (g_online_mutelist_globals.mutelist_counts[controller_index] != NONE)
	{
		*mutelist_count = g_online_mutelist_globals.mutelist_counts[controller_index];
		result = g_online_mutelist_globals.mutelists[controller_index];
	}

	return result;
}

bool online_mutelist_controller_muting_player(e_controller_index controller_index, s_xuid const *xuid)
{
	bool muting = false;

	match_assert(THIS_FILE, 314, IN_RANGE(controller_index, _controller0, _controller3));
	match_assert(THIS_FILE, 315, xuid!=NULL);

	if (g_online_mutelist_globals.mutelist_counts[controller_index] != NONE &&
		user_interface_controller_xbox_live_account_signed_in(controller_index))
	{
		for (long index = 0; index < g_online_mutelist_globals.mutelist_counts[controller_index]; index++)
		{
			if (csmemcmp(xuid, &g_online_mutelist_globals.mutelists[controller_index][index].xuid, sizeof(s_xuid)) == 0)
			{
				muting = true;
				break;
			}
		}
	}

	return muting;
}
