/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_presence_xbox.cpp"

enum
{
	XONLINE_PRESENCE_FLAG_ONLINE = 0x00000001,
	XONLINE_PRESENCE_FLAG_PLAYING = 0x00000002,
	XONLINE_PRESENCE_FLAG_VOICE = 0x00000008,
	XONLINE_PRESENCE_FLAG_JOINABLE = 0x00000010,
	XONLINE_PRESENCE_FLAG_RECEIVEDTEAMRECRUIT = 0x00000100,
	XONLINE_PRESENCE_FLAG_RECEIVEDCOMPREMINDER = 0x00000200,
	XONLINE_PRESENCE_FLAG_RECEIVEDCOMPREQUEST = 0x00000400,
	XONLINE_PRESENCE_FLAG_RECEIVEDTITLECUSTOM = 0x00000800,
	XONLINE_PRESENCE_FLAG_RECEIVEDINVITE = 0x08000000,
	XONLINE_PRESENCE_FLAG_RECEIVEDREQUEST = 0x80000000
};

/* ---------- prototypes */

dword online_build_presence_flags_from_xbl3_presence_state(dword xbl3_presence_state, dword title_id);

extern "C"
{
	long __stdcall XOnlinePresenceInit(dword user_index, void *work_event, void **task_handle);
	long __stdcall XOnlinePresenceAdd(void *task_handle, dword group_index, dword user_count, s_xuid const *xuids);
	long __stdcall XOnlinePresenceSubmit(void *task_handle);
	long __stdcall XOnlinePresenceGetLatest(void *task_handle, dword group_index, dword user_count, s_online_user_presence *presence_data);
	int __stdcall XOnlineTitleIdIsSameTitle(dword title_id);
	long __stdcall XOnlinePresenceClear(void *task_handle);
}

/* ---------- public code */

long online_presence_task_initialize(e_controller_index controller)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 97, 0<=controller && controller<k_number_of_controllers);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlinePresenceInit", 101);
		long result = XOnlinePresenceInit(controller, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_presence, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:presence: XOnlinePresenceInit task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:presence: XOnlinePresenceInit() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

void online_presence_add_group(long task_index, dword group_index, dword user_count, s_xuid const *xuids)
{
	s_online_task *presence_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 133, user_count>0);
	match_assert(THIS_FILE, 134, xuids!=NULL);

	if (presence_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 139, presence_task->type==_online_task_presence);

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlinePresenceAdd", 141);
		long result = XOnlinePresenceAdd(presence_task->handle, group_index, user_count, xuids);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:presence: XOnlinePresenceAdd() failed w/ error 0x%08lX", result));
		}
	}
}

void online_presence_submit_task(long task_index)
{
	s_online_task *presence_task = online_task_try_and_get(task_index);

	if (presence_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 167, presence_task->type==_online_task_presence);

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlinePresenceSubmit", 169);
		long result = XOnlinePresenceSubmit(presence_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:presence: XOnlinePresenceSubmit() succeeded"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:presence: XOnlinePresenceSubmit() failed w/ error 0x%08lX", result));
		}
	}
}

void online_presence_get_latest(long task_index, dword group_index, dword user_count, s_online_user_presence *const presence_data)
{
	s_online_task *presence_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 198, user_count>0);
	match_assert(THIS_FILE, 199, presence_data!=NULL);

	csmemset(presence_data, 0, user_count * sizeof(s_online_user_presence));

	if (presence_task != NULL && online_connection_established())
	{
		e_online_task_status status = online_task_get_status(task_index);

		match_assert(THIS_FILE, 208, presence_task->type==_online_task_presence);

		if (status == _online_task_partial_results_available || status == _online_task_complete_success)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlinePresenceGetLatest", 212);
			long result = XOnlinePresenceGetLatest(presence_task->handle, group_index, user_count, presence_data);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				for (dword user_index = 0; user_index < user_count; user_index++)
				{
					presence_data[user_index].flags = online_build_presence_flags_from_xbl3_presence_state(
						presence_data[user_index].flags,
						presence_data[user_index].title_id);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:presence: XOnlinePresenceGetLatest() failed w/ error 0x%08lX", result));
			}
		}
	}
}

inline dword online_build_presence_flags_from_xbl3_presence_state(dword xbl3_presence_state, dword title_id)
{
	dword result = 0;
	bool same_title = false;

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_ONLINE)
	{
		same_title = XOnlineTitleIdIsSameTitle(title_id) && online_connection_established();
		SET_FLAG(result, _online_presence_online_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_JOINABLE)
	{
		SET_FLAG(result, _online_presence_joinable_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDREQUEST)
	{
		SET_FLAG(result, _online_presence_received_friend_request_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_PLAYING)
	{
		SET_FLAG(result, _online_presence_playing_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDINVITE)
	{
		SET_FLAG(result, _online_presence_received_game_invite_bit, true);
		SET_FLAG(result, _online_presence_received_game_invite_same_title_bit, same_title);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_VOICE)
	{
		SET_FLAG(result, _online_presence_voice_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDTEAMRECRUIT)
	{
		SET_FLAG(result, _online_presence_received_clan_request_bit, true);
	}

	if (false)
	{
		SET_FLAG(result, _online_presence_sent_clan_request_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDCOMPREMINDER)
	{
		SET_FLAG(result, _online_presence_received_tournament_reminder_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDCOMPREQUEST)
	{
		SET_FLAG(result, _online_presence_received_tournament_invite_bit, true);
	}

	if (xbl3_presence_state & XONLINE_PRESENCE_FLAG_RECEIVEDTITLECUSTOM)
	{
		SET_FLAG(result, _online_presence_received_message_bit, true);
	}

	return result;
}

bool online_presence_title_id_is_same(dword title_id)
{
	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTitleIdIsSameTitle", 242);
	bool result = XOnlineTitleIdIsSameTitle(title_id) ? true : false;
	xbox_memory_consumer_end();

	return result;
}

void online_presence_clear(long task_index)
{
	s_online_task *presence_task = online_task_try_and_get(task_index);

	if (presence_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 258, presence_task->type==_online_task_presence);

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlinePresenceClear", 260);
		long result = XOnlinePresenceClear(presence_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:presence: XOnlinePresenceClear() failed w/ error 0x%08lX", result));
		}
	}
}
