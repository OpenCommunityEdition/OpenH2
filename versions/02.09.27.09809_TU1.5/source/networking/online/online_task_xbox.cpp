/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/scenarios_online_signatures.h"
#include "input/controllers.h"
#include "interface/user_interface_banned_players_file.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "memory/data.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_clan_data_cache.h"
#include "networking/online/online_content_download_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_message_of_the_day.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_storage.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_task_xbox.cpp"

enum
{
	k_maximum_online_tasks = 24,
	k_number_of_prerelease_mac_addresses = 2,
	k_lsp_service_id = 0x4D530064
};

enum
{
	XONLINE_NAT_OPEN = 1,
	XONLINE_NAT_MODERATE = 2,
	XONLINE_NAT_STRICT = 3
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineTitleUpdate(dword dwTitleUpdateType);
	dword __stdcall XOnlineGetNatType(void);
	long __stdcall XOnlineFriendsGetTitleName(dword dwTitleId, dword dwLanguage, long cchTitleName, wchar_t *wszTitleName);
	long __stdcall XOnlineFriendsEnumerateFinish(void *hTask);
	long __stdcall XOnlineTaskClose(void *hTask);
	long __stdcall XOnlineTaskContinue(void *hTask);
	_XONLINE_USER *__stdcall XOnlineGetLogonUsers(void);
	long __stdcall XOnlineGetServiceInfo(dword dwServiceId, void *pServiceInfo);
	long __stdcall XOnlineStringVerify(dword dwNumStrings, wchar_t **ppwszStrings, dword dwLanguage, dword dwFlags, void **phTask);
	long __stdcall XOnlineStringVerifyGetResults(void *hTask, dword dwNumResults, long *pResults);
	long __stdcall XOnlineChangeLogonUsersTaskGetResults(void *hLogonTask, long *phr);
}

static void online_determine_prerelease_status(void);
static bool online_process_one_task(s_online_task *task, long task_index);
static bool online_process_logon_task(s_online_task *task, long task_index);
static bool online_handle_successful_logon(s_online_task *task);
static void online_initialize_logged_on_controllers_mutelist(_XONLINE_USER *users);
static void online_update_logged_on_controllers_presence_status(_XONLINE_USER *users);
static bool online_process_change_logon_users_task(s_online_task *task, long task_index);
static long online_process_general_task(s_online_task *task, long task_index);
static void notify_network_storage_item_queue_of_results(long task_index, long hr);
e_online_logon_user_result online_get_change_logon_user_result(s_online_task *task);

/* ---------- globals */

static byte const k_prerelease_mac_addresses[k_number_of_prerelease_mac_addresses][6] =
{
	{ 0x00, 0x0D, 0x3A, 0x5D, 0xD1, 0xF1 },
	{ 0x00, 0x50, 0xF2, 0x10, 0x52, 0x20 },
};

s_online_service online_services_used_by_title[k_number_of_online_services] =
{
	{ XONLINE_STRING_SERVICE, true, false },
	{ XONLINE_CONTENT_AVAILABLE_SERVICE, true, false },
	{ XONLINE_MATCHMAKING_SERVICE, true, false },
	{ XONLINE_STATISTICS_SERVICE, true, false },
	{ XONLINE_FEEDBACK_SERVICE, true, false },
	{ XONLINE_BILLING_OFFERING_SERVICE, true, false },
	{ XONLINE_QUERY_SERVICE, true, false },
	{ XONLINE_STORAGE_SERVICE, true, false },
	{ XONLINE_ARBITRATION_SERVICE, true, false },
	{ XONLINE_MESSAGING_SERVICE, true, false },
	{ XONLINE_TEAM_SERVICE, true, false },
	{ XONLINE_NAT_TYPE_DETECTION_SERVICE, true, false },
	{ k_lsp_service_id, false, false },
};

static s_data_array *g_task_data = NULL;
static bool g_prerelease_test_settings = false;

/* ---------- code */

void online_initialize(void)
{
	g_task_data = data_new("online tasks", k_maximum_online_tasks, sizeof(s_online_task), 0, THIS_FILE, 157, g_normal_allocation);
	match_assert(THIS_FILE, 158, g_task_data!=NULL);
	data_make_valid(g_task_data);
	online_determine_prerelease_status();
	g_clan_data_cache.initialize();
}

void online_dispose(void)
{
	online_stop_all_tasks();
	data_dispose(g_task_data, THIS_FILE, 172);
	g_clan_data_cache.dispose();
}

void online_update(void)
{
	if (online_logon_task_active_without_error())
	{
		long task_number = 0;
		c_data_iterator<s_online_task> iterator;
		iterator.begin(g_task_data);
		while (iterator.next())
		{
			s_online_task *task = iterator.get_datum();
			long index = iterator.get_index();
			match_assert(THIS_FILE, 198, task_number!=0 || task->type==_online_task_logon);
			task_number++;
			if (!online_process_one_task(task, index))
			{
				break;
			}
		}

		g_clan_data_cache.update();
	}
}

void online_begin_title_update(void)
{
	dword param = 0;
	long hr;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTitleUpdate", 222);
	hr = XOnlineTitleUpdate(param);
	xbox_memory_consumer_end();

	if (hr >= 0)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("online:task: XOnlineTitleUpdate succeeded, meaning you will never read this."));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:task: XOnlineTitleUpdate failed w/ error 0x%08lX", hr));
	}
}

e_online_nat_type online_get_nat_type(void)
{
	e_online_nat_type result = _online_nat_type_none;

	if (online_connection_established())
	{
		dword nat_type;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNatType", 247);
		nat_type = XOnlineGetNatType();
		xbox_memory_consumer_end();

		switch (nat_type)
		{
		case XONLINE_NAT_OPEN:
			result = _online_nat_type_open;
			break;
		case XONLINE_NAT_MODERATE:
			result = _online_nat_type_moderate;
			break;
		case XONLINE_NAT_STRICT:
			result = _online_nat_type_strict;
			break;
		default:
			NETWORK_EVENT(_network_event_level_error, ("online: XOnlineGetNatType returned unknown NAT type 0x%08lX", nat_type));
			break;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online: XOnlineGetNatType() not called because we are not connected to Live"));
	}

	return result;
}

void online_get_title_name_string(dword title_id, wchar_t *string, long length)
{
	dword language = XGetLanguage();
	long hresult;

	match_assert(THIS_FILE, 286, string!=NULL);
	match_assert(THIS_FILE, 287, length>0);

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsGetTitleName", 289);
	hresult = XOnlineFriendsGetTitleName(title_id, language, length, string);
	xbox_memory_consumer_end();

	if (hresult < 0)
	{
		ustrnzcpy(string, L"?", length);
	}
}

e_online_task_status online_task_get_status(long task_index)
{
	e_online_task_status status;
	s_online_task *task = online_task_try_and_get(task_index);

	if (task == NULL)
	{
		status = _online_task_invalid;
	}
	else if (TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		status = TEST_FLAG(task->flags, _online_task_failed_bit) ? _online_task_complete_failure : _online_task_complete_success;
	}
	else if (TEST_FLAG(task->flags, _online_task_partial_results_bit))
	{
		status = _online_task_partial_results_available;
	}
	else if (TEST_FLAG(task->flags, _online_task_active_bit))
	{
		status = _online_task_in_progress;
	}
	else
	{
		status = _online_task_inactive;
	}

	if (task != NULL)
	{
		task->accessed_time = network_time_get();
	}

	return status;
}

void online_task_dispose(long task_index)
{
	s_online_task *task = (s_online_task *)datum_try_and_get(g_task_data, task_index);

	if (task == NULL)
	{
		return;
	}

	if (task->handle != NULL && task->handle != (void *)NONE)
	{
		long hr;

		switch (task->type)
		{
		case _online_task_logon:
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: closing the logon task"));
			break;
		case _online_task_change_logon_users:
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: closing the change-logon-users task"));
			break;
		case _online_task_friends_enumeration:
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsEnumerateFinish", 367);
			hr = XOnlineFriendsEnumerateFinish(task->handle);
			xbox_memory_consumer_end();
			if (hr >= 0)
			{
				hr = online_continue_task(task);
			}
			if (hr < 0)
			{
				NETWORK_EVENT(_network_event_level_error, ("online:friends: error closing down the XOnlineFriendsEnumerate task"));
			}
			break;
		case _online_task_presence:
			online_presence_clear(task_index);
			break;
		case _online_task_friends_startup:
			hr = 0;
			while (hr >= 0 && hr != XONLINETASK_S_RUNNING_IDLE)
			{
				hr = online_continue_task(task);
			}
			break;
		default:
			break;
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTaskClose", 404);
		hr = XOnlineTaskClose(task->handle);
		xbox_memory_consumer_end();

		task->handle = NULL;

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: XOnlineTaskClose succeeded for task index 0x%08lX", task_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:task: XOnlineTaskClose failed w/ error 0x%08lX for task index 0x%08lX", hr, task_index));
		}
	}

	datum_delete(g_task_data, task_index);
}

bool online_change_logon_users_task_in_progress(void)
{
	bool in_progress = false;

	if (g_task_data->actual_count > 0)
	{
		c_data_iterator<s_online_task> iterator;
		iterator.begin(g_task_data);
		while (iterator.next())
		{
			if (iterator.get_datum()->type == _online_task_change_logon_users)
			{
				in_progress = true;
				break;
			}
		}
	}

	return in_progress;
}

void online_task_display_active_tasks(void)
{
	c_data_iterator<s_online_task> iterator;
	iterator.begin(g_task_data);

	NETWORK_EVENT(_network_event_level_verbose, ("online:task: ### ACTIVE TASKS ###"));

	while (iterator.next())
	{
		s_online_task *task = iterator.get_datum();
		NETWORK_EVENT(_network_event_level_verbose, (
			"online:task: #%d type= %s\tindex= 0x%08lX\tcontroller= %d\thandle= 0x%08lX\tflags= 0x%04X",
			iterator.get_absolute_index(),
			online_task_type_to_string(task->type),
			iterator.get_index(),
			task->controller_index,
			task->handle,
			task->flags));
	}

	NETWORK_EVENT(_network_event_level_verbose, ("online:task: ### ------------ ###"));
}

void online_task_set_for_auomtatic_disposal(long task_index)
{
	s_online_task *task = online_task_try_and_get(task_index);

	if (task != NULL)
	{
		SET_FLAG(task->flags, _online_task_automatic_disposal_bit, true);
	}
}

long online_get_new_logon_task(void)
{
	long task_index = datum_new(g_task_data);

	if (task_index != NONE)
	{
		s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);
		task->handle = NULL;
		task->type = (e_online_task_type)NONE;
		task->controller_index = k_no_controller;
		task->flags = 0;
	}

	return task_index;
}

long online_get_new_task(void)
{
	static bool g_ran_out_of_tasks = false;
	long task_index;

	if (online_connection_established())
	{
		task_index = datum_new(g_task_data);

		if (task_index != NONE)
		{
			s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);
			task->handle = NULL;
			task->type = (e_online_task_type)NONE;
			task->controller_index = k_no_controller;
			task->flags = 0;
			task->allocated_time = network_time_get();
			task->accessed_time = network_time_get();
			g_ran_out_of_tasks = false;
		}
		else if (g_ran_out_of_tasks)
		{
			NETWORK_EVENT(_network_event_level_error, ("online:task:failure: online_get_new_task() failing because we still have no tasks available"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:task:failure: online_get_new_task() failing because we ran out of tasks! dump of task array follows"));

			c_data_iterator<s_online_task> iterator;
			iterator.begin(g_task_data);
			while (iterator.next())
			{
				s_online_task *task = iterator.get_datum();
				NETWORK_EVENT(_network_event_level_message, (
					"online:task:failure: task 0x%08X: type %d/%40s controller %d flags 0x%04X handle 0x%08X allocated: %.3fs accessed: %.3fs",
					iterator.get_index(),
					task->type,
					online_task_type_to_string(task->type),
					task->controller_index,
					task->flags,
					task->handle,
					(real)network_time_since(task->allocated_time) / 1000.0f,
					(real)network_time_since(task->accessed_time) / 1000.0f));
			}

			g_ran_out_of_tasks = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:task:failure: online_get_new_task() failing because there is no connection to Live"));
		task_index = NONE;
	}

	return task_index;
}

void online_task_recycle(long generic_task_index)
{
	s_online_task *task = DATUM_GET(g_task_data, generic_task_index, s_online_task);
	e_online_task_type type = task->type;
	e_controller_index controller_index = task->controller_index;
	long index;

	online_task_dispose(generic_task_index);

	index = datum_new_at_index(g_task_data, generic_task_index);
	match_assert(THIS_FILE, 591, index==generic_task_index);

	task = DATUM_GET(g_task_data, index, s_online_task);
	online_task_setup(task, type, 0, controller_index);

	NETWORK_EVENT(_network_event_level_verbose, ("online:task: recycled task index 0x%08lX, type= '%s'", generic_task_index, online_task_type_to_string(type)));
}

e_online_task_type online_task_get_type(long task_index)
{
	match_assert(THIS_FILE, 610, task_index!=NONE);
	s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);
	return task->type;
}

char *online_task_type_to_string(e_online_task_type task_type)
{
	char *result;

	switch (task_type)
	{
	case _online_task_logon:
		result = "_online_task_logon";
		break;
	case _online_task_change_logon_users:
		result = "_online_task_change_logon_users";
		break;
	case _online_task_friends_startup:
		result = "_online_task_friends_startup";
		break;
	case _online_task_friends_enumeration:
		result = "_online_task_friends_enumeration";
		break;
	case _online_task_friends_invite:
		result = "_online_task_friends_invite";
		break;
	case _online_task_friends_invite_by_gamertag:
		result = "_online_task_friends_invite_by_gamertag";
		break;
	case _online_task_match_search:
		result = "_online_task_match_search";
		break;
	case _online_task_session_create:
		result = "_online_task_session_create";
		break;
	case _online_task_session_delete:
		result = "_online_task_session_delete";
		break;
	case _online_task_session_find_from_id:
		result = "_online_task_session_find_from_id";
		break;
	case _online_task_session_update:
		result = "_online_task_session_update";
		break;
	case _online_task_mutelist_startup:
		result = "_online_task_mutelist_startup";
		break;
	case _online_task_mutelist_enumeration:
		result = "_online_task_mutelist_enumeration";
		break;
	case _online_task_offering_search_for_new:
		result = "_online_task_offering_search_for_new";
		break;
	case _online_task_offering_enumerate:
		result = "_online_task_offering_enumerate";
		break;
	case _online_task_offering_get_details:
		result = "_online_task_offering_get_details";
		break;
	case _online_task_offering_install:
		result = "_online_task_offering_install";
		break;
	case _online_task_offering_remove:
		result = "_online_task_offering_remove";
		break;
	case _online_task_stats_get:
		result = "_online_task_stats_get";
		break;
	case _online_task_stats_set:
		result = "_online_task_stats_set";
		break;
	case _online_task_stats_reset:
		result = "_online_task_stats_reset";
		break;
	case _online_task_leaderboard_query:
		result = "_online_task_leaderboard_query";
		break;
	case _online_task_feedback_submission:
		result = "_online_task_feedback_submission";
		break;
	case _online_task_clans_enumerate:
		result = "_online_task_clans_enumerate";
		break;
	case _online_task_clan_create:
		result = "_online_task_clan_create";
		break;
	case _online_task_clan_delete:
		result = "_online_task_clan_delete";
		break;
	case _online_task_clan_update:
		result = "_online_task_clan_update";
		break;
	case _online_task_clan_member_recuit:
		result = "_online_task_clan_member_recuit";
		break;
	case _online_task_clan_member_recruit_by_gamertag:
		result = "_online_task_clan_member_recruit_by_gamertag";
		break;
	case _online_task_clan_answer_recruit:
		result = "_online_task_clan_answer_recruit";
		break;
	case _online_task_clan_member_change_properties:
		result = "_online_task_clan_member_change_properties";
		break;
	case _online_task_clan_member_remove:
		result = "_online_task_clan_member_remove";
		break;
	case _online_task_clan_members_enumerate:
		result = "_online_task_clan_members_enumerate";
		break;
	case _online_task_presence:
		result = "_online_task_presence";
		break;
	case _online_task_message_delete:
		result = "_online_task_message_delete";
		break;
	case _online_task_message_send:
		result = "_online_task_message_send";
		break;
	case _online_task_message_game_invite_send:
		result = "_online_task_message_game_invite_send";
		break;
	case _online_task_message_game_invite_answer:
		result = "_online_task_message_game_invite_answer";
		break;
	case _online_task_message_details_retrieve:
		result = "_online_task_message_details_retrieve";
		break;
	case _online_task_message_attachment_download:
		result = "_online_task_message_attachment_download";
		break;
	case _online_task_query_search:
		result = "_online_task_query_search";
		break;
	case _online_task_network_storage_upload_buffer:
		result = "_online_task_network_storage_upload_buffer";
		break;
	case _online_task_network_storage_download_buffer:
		result = "_online_task_network_storage_download_buffer";
		break;
	case _online_task_network_storage_upload_package:
		result = "_online_task_network_storage_upload_package";
		break;
	case _online_task_network_storage_download_package:
		result = "_online_task_network_storage_download_package";
		break;
	default:
		result = "<unknown>";
		break;
	}

	return result;
}

long online_task_find_by_type_and_controller(e_online_task_type task_type, e_controller_index controller_index)
{
	long index = NONE;
	c_data_iterator<s_online_task> iterator;
	iterator.begin(g_task_data);

	while (iterator.next())
	{
		s_online_task *task = iterator.get_datum();
		if (task->type == task_type &&
			(task->controller_index == controller_index || controller_index == k_no_controller || controller_index == k_any_controller))
		{
			index = iterator.get_index();
			break;
		}
	}

	return index;
}

long online_task_count_by_type_and_controller(e_online_task_type task_type, e_controller_index controller_index)
{
	long count = 0;
	c_data_iterator<s_online_task> iterator;
	iterator.begin(g_task_data);

	while (iterator.next())
	{
		s_online_task *task = iterator.get_datum();
		if (task->type == task_type &&
			(task->controller_index == controller_index || controller_index == k_no_controller || controller_index == k_any_controller))
		{
			/* an original bug: with this break the count is never more than 1, so the limits on concurrent session tasks never apply */
			count++;
			break;
		}
	}

	return count;
}

s_online_task *online_task_get(long task_index)
{
	return DATUM_GET(g_task_data, task_index, s_online_task);
}

s_online_task *online_task_try_and_get(long task_index)
{
	return (s_online_task *)datum_try_and_get(g_task_data, task_index);
}

void online_stop_all_tasks(void)
{
	while (g_task_data->actual_count > 0)
	{
		c_data_iterator<s_online_task> iterator;
		iterator.begin(g_task_data);

		while (iterator.next())
		{
			s_online_task *task = iterator.get_datum();
			bool dispose_task = true;

			switch (task->type)
			{
			case _online_task_logon:
				dispose_task = (g_task_data->actual_count == 1);
				break;
			case _online_task_change_logon_users:
				dispose_task = (g_task_data->actual_count <= 2);
				break;
			case _online_task_friends_startup:
				dispose_task = (g_task_data->actual_count <= 3);
				break;
			case _online_task_friends_enumeration:
				break;
			case _online_task_friends_invite:
				break;
			case _online_task_friends_invite_by_gamertag:
				break;
			case _online_task_match_search:
				break;
			case _online_task_session_create:
				break;
			case _online_task_session_delete:
				break;
			case _online_task_session_find_from_id:
				break;
			case _online_task_session_update:
				break;
			case _online_task_mutelist_startup:
				dispose_task = (online_task_count_by_type_and_controller(_online_task_mutelist_enumeration, k_any_controller) == 0);
				break;
			case _online_task_mutelist_enumeration:
				break;
			case _online_task_offering_search_for_new:
				break;
			case _online_task_offering_enumerate:
				break;
			case _online_task_offering_get_details:
				break;
			case _online_task_offering_install:
				break;
			case _online_task_offering_remove:
				break;
			case _online_task_stats_get:
				break;
			case _online_task_stats_set:
				break;
			case _online_task_stats_reset:
				break;
			case _online_task_leaderboard_query:
				break;
			case _online_task_feedback_submission:
				break;
			case _online_task_clans_enumerate:
				break;
			case _online_task_clan_create:
				break;
			case _online_task_clan_delete:
				break;
			case _online_task_clan_update:
				break;
			case _online_task_clan_member_recuit:
				break;
			case _online_task_clan_member_recruit_by_gamertag:
				break;
			case _online_task_clan_answer_recruit:
				break;
			case _online_task_clan_member_change_properties:
				break;
			case _online_task_clan_member_remove:
				break;
			case _online_task_clan_members_enumerate:
				break;
			case _online_task_presence:
				dispose_task = (g_task_data->actual_count <= 4);
				break;
			case _online_task_message_delete:
				break;
			case _online_task_message_send:
				break;
			case _online_task_message_game_invite_send:
				break;
			case _online_task_message_game_invite_answer:
				break;
			case _online_task_message_details_retrieve:
				break;
			case _online_task_message_attachment_download:
				break;
			case _online_task_query_search:
				break;
			case _online_task_network_storage_upload_buffer:
				break;
			case _online_task_network_storage_download_buffer:
				break;
			case _online_task_network_storage_upload_package:
				break;
			case _online_task_network_storage_download_package:
				break;
			/* an original bug: _online_task_string_verify is missing: logging out while a text is being verified fails this assertion */
			default:
				match_assert(THIS_FILE, 831, !"disposing of an unhandled task type!");
				break;
			}

			if (dispose_task)
			{
				online_task_dispose(iterator.get_index());
			}
		}
	}
}

string_id online_task_get_primary_string_id(long task_index)
{
	string_id result = _string_id_empty_string;
	s_online_task *task = online_task_try_and_get(task_index);

	if (task != NULL)
	{
		switch (task->type)
		{
		case _online_task_logon:
			result = _string_id_logon_0;
			break;
		case _online_task_change_logon_users:
			result = _string_id_change_logon_users_0;
			break;
		case _online_task_friends_startup:
			result = _string_id_friends_startup_0;
			break;
		case _online_task_friends_enumeration:
			result = _string_id_friends_enumeration_0;
			break;
		case _online_task_friends_invite:
			result = _string_id_friends_invite_0;
			break;
		case _online_task_friends_invite_by_gamertag:
			result = _string_id_friends_invite_by_gamertag_0;
			break;
		case _online_task_match_search:
			result = _string_id_match_search_0;
			break;
		case _online_task_session_create:
			result = _string_id_session_create_0;
			break;
		case _online_task_session_delete:
			result = _string_id_session_delete_0;
			break;
		case _online_task_session_find_from_id:
			result = _string_id_session_find_from_id_0;
			break;
		case _online_task_session_update:
			result = _string_id_session_update_0;
			break;
		case _online_task_mutelist_startup:
			result = _string_id_mutelist_startup_0;
			break;
		case _online_task_mutelist_enumeration:
			result = _string_id_mutelist_enumeration_0;
			break;
		case _online_task_offering_search_for_new:
			result = _string_id_offering_search_for_new_0;
			break;
		case _online_task_offering_enumerate:
			result = _string_id_offering_enumerate_0;
			break;
		case _online_task_offering_get_details:
			result = _string_id_offering_get_details_0;
			break;
		case _online_task_offering_install:
			result = _string_id_offering_install_0;
			break;
		case _online_task_offering_remove:
			result = _string_id_offering_remove_0;
			break;
		case _online_task_stats_get:
			result = _string_id_stats_get_0;
			break;
		case _online_task_stats_set:
			result = _string_id_stats_set_0;
			break;
		case _online_task_stats_reset:
			result = _string_id_stats_reset_0;
			break;
		case _online_task_leaderboard_query:
			result = _string_id_leaderboard_query_0;
			break;
		case _online_task_feedback_submission:
			result = _string_id_feedback_submission_0;
			break;
		case _online_task_clans_enumerate:
			result = _string_id_clans_enumerate_0;
			break;
		case _online_task_clan_create:
			result = _string_id_clan_create_0;
			break;
		case _online_task_clan_delete:
			result = _string_id_clan_delete_0;
			break;
		case _online_task_clan_update:
			result = _string_id_clan_update_0;
			break;
		case _online_task_clan_member_recuit:
			result = _string_id_clan_member_recuit_0;
			break;
		case _online_task_clan_member_recruit_by_gamertag:
			result = _string_id_clan_member_recruit_by_gamertag_0;
			break;
		case _online_task_clan_answer_recruit:
			result = _string_id_clan_answer_recruit_0;
			break;
		case _online_task_clan_member_change_properties:
			result = _string_id_clan_member_change_properties_0;
			break;
		case _online_task_clan_member_remove:
			result = _string_id_clan_member_remove_0;
			break;
		case _online_task_clan_members_enumerate:
			result = _string_id_clan_members_enumerate_0;
			break;
		case _online_task_presence:
			result = _string_id_presence_0;
			break;
		case _online_task_message_delete:
			result = _string_id_message_delete_0;
			break;
		case _online_task_message_send:
			result = _string_id_message_send_0;
			break;
		case _online_task_message_game_invite_send:
			result = _string_id_message_game_invite_send_0;
			break;
		case _online_task_message_game_invite_answer:
			result = _string_id_message_game_invite_answer_0;
			break;
		case _online_task_message_details_retrieve:
			result = _string_id_message_details_retrieve_0;
			break;
		case _online_task_message_attachment_download:
			result = _string_id_message_attachment_download_0;
			break;
		case _online_task_network_storage_upload_buffer:
			result = _string_id_network_storage_upload_buffer_0;
			break;
		case _online_task_network_storage_download_buffer:
			result = _string_id_network_storage_download_buffer_0;
			break;
		case _online_task_network_storage_upload_package:
			result = _string_id_network_storage_upload_package_0;
			break;
		case _online_task_network_storage_download_package:
			result = _string_id_network_storage_download_package_0;
			break;
		case _online_task_string_verify:
			result = _string_id_string_verify_0;
			break;
		default:
			result = _string_id_invalid;
			break;
		}
	}

	return result;
}

string_id online_task_get_secondary_string_id(long task_index)
{
	string_id result = _string_id_empty_string;
	s_online_task *task = online_task_try_and_get(task_index);

	if (task != NULL)
	{
		switch (task->type)
		{
		case _online_task_logon:
			result = _string_id_logon_1;
			break;
		case _online_task_change_logon_users:
			result = _string_id_change_logon_users_1;
			break;
		case _online_task_friends_startup:
			result = _string_id_friends_startup_1;
			break;
		case _online_task_friends_enumeration:
			result = _string_id_friends_enumeration_1;
			break;
		case _online_task_friends_invite:
			result = _string_id_friends_invite_1;
			break;
		case _online_task_friends_invite_by_gamertag:
			result = _string_id_friends_invite_by_gamertag_1;
			break;
		case _online_task_match_search:
			result = _string_id_match_search_1;
			break;
		case _online_task_session_create:
			result = _string_id_session_create_1;
			break;
		case _online_task_session_delete:
			result = _string_id_session_delete_1;
			break;
		case _online_task_session_find_from_id:
			result = _string_id_session_find_from_id_1;
			break;
		case _online_task_session_update:
			result = _string_id_session_update_1;
			break;
		case _online_task_mutelist_startup:
			result = _string_id_mutelist_startup_1;
			break;
		case _online_task_mutelist_enumeration:
			result = _string_id_mutelist_enumeration_1;
			break;
		case _online_task_offering_search_for_new:
			result = _string_id_offering_search_for_new_1;
			break;
		case _online_task_offering_enumerate:
			result = _string_id_offering_enumerate_1;
			break;
		case _online_task_offering_get_details:
			result = _string_id_offering_get_details_1;
			break;
		case _online_task_offering_install:
			result = _string_id_offering_install_1;
			break;
		case _online_task_offering_remove:
			result = _string_id_offering_remove_1;
			break;
		case _online_task_stats_get:
			result = _string_id_stats_get_1;
			break;
		case _online_task_stats_set:
			result = _string_id_stats_set_1;
			break;
		case _online_task_stats_reset:
			result = _string_id_stats_reset_1;
			break;
		case _online_task_leaderboard_query:
			result = _string_id_leaderboard_query_1;
			break;
		case _online_task_feedback_submission:
			result = _string_id_feedback_submission_1;
			break;
		case _online_task_clans_enumerate:
			result = _string_id_clans_enumerate_1;
			break;
		case _online_task_clan_create:
			result = _string_id_clan_create_1;
			break;
		case _online_task_clan_delete:
			result = _string_id_clan_delete_1;
			break;
		case _online_task_clan_update:
			result = _string_id_clan_update_1;
			break;
		case _online_task_clan_member_recuit:
			result = _string_id_clan_member_recuit_1;
			break;
		case _online_task_clan_member_recruit_by_gamertag:
			result = _string_id_clan_member_recruit_by_gamertag_1;
			break;
		case _online_task_clan_answer_recruit:
			result = _string_id_clan_answer_recruit_1;
			break;
		case _online_task_clan_member_change_properties:
			result = _string_id_clan_member_change_properties_1;
			break;
		case _online_task_clan_member_remove:
			result = _string_id_clan_member_remove_1;
			break;
		case _online_task_clan_members_enumerate:
			result = _string_id_clan_members_enumerate_1;
			break;
		case _online_task_presence:
			result = _string_id_presence_1;
			break;
		case _online_task_message_delete:
			result = _string_id_message_delete_1;
			break;
		case _online_task_message_send:
			result = _string_id_message_send_1;
			break;
		case _online_task_message_game_invite_send:
			result = _string_id_message_game_invite_send_1;
			break;
		case _online_task_message_game_invite_answer:
			result = _string_id_message_game_invite_answer_1;
			break;
		case _online_task_message_details_retrieve:
			result = _string_id_message_details_retrieve_1;
			break;
		case _online_task_message_attachment_download:
			result = _string_id_message_attachment_download_1;
			break;
		case _online_task_network_storage_upload_buffer:
			result = _string_id_network_storage_upload_buffer_1;
			break;
		case _online_task_network_storage_download_buffer:
			result = _string_id_network_storage_download_buffer_1;
			break;
		case _online_task_network_storage_upload_package:
			result = _string_id_network_storage_upload_package_1;
			break;
		case _online_task_network_storage_download_package:
			result = _string_id_network_storage_download_package_1;
			break;
		case _online_task_string_verify:
			result = _string_id_string_verify_1;
			break;
		default:
			result = _string_id_invalid;
			break;
		}
	}

	return result;
}

dword online_get_latest_hresult(s_online_task *task)
{
	return online_continue_task(task);
}

void online_task_process_until_complete(long task_index)
{
	s_online_task *task = online_task_try_and_get(task_index);

	if (task != NULL)
	{
		bool done = false;

		for (; !done; Sleep(1))
		{
			online_process_one_task(task, task_index);
			e_online_task_status status = online_task_get_status(task_index);
			switch (status)
			{
			case _online_task_complete_success:
				done = true;
				break;
			case _online_task_complete_failure:
				done = true;
				break;
			case _online_task_inactive:
				done = true;
				break;
			case _online_task_invalid:
				done = true;
				break;
			default:
				break;
			}
		}
	}
}

bool online_should_use_prerelease_settings(void)
{
	return g_prerelease_test_settings;
}

static void online_determine_prerelease_status(void)
{
	s_transport_unique_identifier const *mac_address = transport_unique_identifier_get();
	bool prerelease = false;

	for (dword index = 0; index < k_number_of_prerelease_mac_addresses; index++)
	{
		if (csmemcmp(mac_address, k_prerelease_mac_addresses[index], sizeof(k_prerelease_mac_addresses[index])) == 0)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"online: prerelease test settings enabled (found MAC %02X:%02X:%02X:%02X:%02X:%02X)",
				mac_address->data[0],
				mac_address->data[1],
				mac_address->data[2],
				mac_address->data[3],
				mac_address->data[4],
				mac_address->data[5]));
			prerelease = true;
			break;
		}
	}

	if (network_globals.prerelease_settings)
	{
		NETWORK_EVENT(_network_event_level_message, ("online: forcing prerelease test settings from init.txt"));
		prerelease = true;
	}

	g_prerelease_test_settings = prerelease;
}

static bool online_process_one_task(s_online_task *task, long task_index)
{
	bool result = true;

	if (TEST_FLAG(task->flags, _online_task_active_bit) && !TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		switch (task->type)
		{
		case _online_task_logon:
			result = online_process_logon_task(task, task_index);
			break;
		case _online_task_change_logon_users:
			online_process_change_logon_users_task(task, task_index);
			break;
		case _online_task_friends_startup:
			{
				long hr = online_process_general_task(task, task_index);
				if (hr < 0 && hr != XONLINE_E_LOGON_NO_NETWORK_CONNECTION)
				{
					online_buddylist_startup(k_any_controller);
				}
			}
			break;
		case _online_task_network_storage_upload_buffer:
		case _online_task_network_storage_download_buffer:
		case _online_task_network_storage_upload_package:
		case _online_task_network_storage_download_package:
			{
				long hr = online_process_general_task(task, task_index);
				if (!TEST_FLAG(task->flags, _online_task_active_bit))
				{
					notify_network_storage_item_queue_of_results(task_index, hr);
				}
			}
			break;
		case _online_task_offering_search_for_new:
			{
				long hr = online_process_general_task(task, task_index);
				if (TEST_FLAG(task->flags, _online_task_complete_bit))
				{
					online_content_search_notify_new_content_results(hr);
				}
			}
			break;
		default:
			online_process_general_task(task, task_index);
			break;
		}
	}

	if (TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		if (TEST_FLAG(task->flags, _online_task_automatic_disposal_bit))
		{
			SET_FLAG(task->flags, _online_task_pending_disposal_bit, true);
			SET_FLAG(task->flags, _online_task_automatic_disposal_bit, false);
		}
		else if (TEST_FLAG(task->flags, _online_task_pending_disposal_bit))
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: autoclosing %s task", online_task_type_to_string(task->type)));
			online_task_dispose(task_index);
		}
	}

	return result;
}

static bool online_process_logon_task(s_online_task *task, long task_index)
{
	bool result = true;

	if (!transport_available())
	{
		SET_FLAG(task->flags, _online_task_complete_bit, true);
	}

	result = !TEST_FLAG(task->flags, _online_task_complete_bit);

	if (result)
	{
		long hr = online_continue_task(task);
		e_online_logon_result logon_result = online_get_logon_task_result(task_index);

		switch (logon_result)
		{
		case _online_logon_pending:
			break;
		case _online_logon_connection_established:
			if (!TEST_FLAG(task->flags, _online_task_partial_results_bit))
			{
				network_set_online_environment(true);
				if (online_handle_successful_logon(task))
				{
					SET_FLAG(task->flags, _online_task_partial_results_bit, true);
					NETWORK_EVENT(_network_event_level_verbose, ("online:task: successfully logged onto PartnerNet / XBox Live"));
				}
				else
				{
					SET_FLAG(task->flags, _online_task_complete_bit, true);
					SET_FLAG(task->flags, _online_task_failed_bit, true);
					if (task->logon_result == _online_logon_pending || task->logon_result == _online_logon_connection_established)
					{
						task->logon_result = _online_logon_failed;
					}
				}
			}
			break;
		default:
			NETWORK_EVENT(_network_event_level_warning, ("online:task: XBOX Online login failed w/ %s", online_error_get_string(hr)));
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			SET_FLAG(task->flags, _online_task_failed_bit, true);
			if (task->logon_result == _online_logon_pending || task->logon_result == _online_logon_connection_established)
			{
				task->logon_result = _online_logon_failed;
			}
			result = false;
			break;
		}
	}

	return result;
}

static bool online_handle_successful_logon(s_online_task *task)
{
	match_assert(THIS_FILE, 1057, task);

	e_online_logon_result result = _online_logon_failed;

	if (online_connection_established())
	{
		_XONLINE_USER *users;
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetLogonUsers", 1066);
		users = XOnlineGetLogonUsers();
		xbox_memory_consumer_end();

		if (users != NULL)
		{
			e_online_logon_user_result user_result =
				(task->type == _online_task_logon) ? online_get_logon_user_result() : online_get_change_logon_user_result(task);
			result = _online_logon_connection_established;

			if (user_result == _online_logon_user_has_message)
			{
				online_set_recommended_message_available(true);
			}
			else if (user_result == _online_logon_user_account_requires_management)
			{
				SET_FLAG(task->flags, _online_task_failed_bit, true);
				task->logon_result = _online_logon_account_requires_management;
				result = _online_logon_account_requires_management;
			}

			if (result == _online_logon_connection_established)
			{
				for (dword service_index = 0; service_index < NUMBEROF(online_services_used_by_title); service_index++)
				{
					DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetServiceInfo", 1101);
					hr = XOnlineGetServiceInfo(online_services_used_by_title[service_index].service_id, NULL);
					xbox_memory_consumer_end();

					if (hr >= 0)
					{
						online_services_used_by_title[service_index].granted = true;
						NETWORK_EVENT(_network_event_level_verbose, (
							"online:task: XOnlineGetServiceInfo succeeded for service 0x%08lX",
							online_services_used_by_title[service_index].service_id));
					}
					else
					{
						online_services_used_by_title[service_index].granted = false;

						if (!online_services_used_by_title[service_index].required)
						{
							NETWORK_EVENT(_network_event_level_message, (
								"online:task: XOnlineGetServiceInfo returned error 0x%08lX for non-required service 0x%08lX",
								hr,
								online_services_used_by_title[service_index].service_id));
						}
						else
						{
							switch (hr)
							{
							case XONLINE_E_LOGON_SERVICE_NOT_AUTHORIZED:
								NETWORK_EVENT(_network_event_level_error, (
									"online:task: XOnlineGetServiceInfo failed w/ XONLINE_E_LOGON_SERVICE_NOT_AUTHORIZED for service 0x%08lX",
									online_services_used_by_title[service_index].service_id));
								break;
							case XONLINE_E_LOGON_SERVICE_TEMPORARILY_UNAVAILABLE:
								NETWORK_EVENT(_network_event_level_error, (
									"online:task: XOnlineGetServiceInfo failed w/ XONLINE_E_LOGON_SERVICE_TEMPORARILY_UNAVAILABLE for service 0x%08lX",
									online_services_used_by_title[service_index].service_id));
								break;
							default:
								NETWORK_EVENT(_network_event_level_error, (
									"online:task: XOnlineGetServiceInfo failed w/ error 0x%08lX for service 0x%08lX",
									hr,
									online_services_used_by_title[service_index].service_id));
								break;
							}

							result = _online_logon_failed;
							break;
						}
					}
				}
			}

			if (result == _online_logon_connection_established)
			{
				e_controller_index primary_controller;

				online_initialize_logged_on_controllers_mutelist(users);
				online_update_logged_on_controllers_presence_status(users);
				voice_initialize_voice_engine();
				primary_controller = user_interface_controller_get_primary_xbox_live_controller_signed_in(users);

				if (task->type == _online_task_logon)
				{
					network_configuration_start_download(primary_controller);
					multiplayer_game_hopper_file_start_download(primary_controller);
					user_interface_banned_machine_start_download(primary_controller);
					scenarios_online_signatures_start_download(primary_controller);
					bungienet_user_begin_download();
					message_of_the_day_begin_download(primary_controller);
					online_buddylist_startup(k_no_controller);
					online_content_search_for_new_content();
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:task: somehow managed to logon to XBox Live but no users returned?"));
			result = _online_logon_failed;
		}
	}
	else
	{
		result = _online_logon_connection_lost;
	}

	task->logon_result = result;
	return result == _online_logon_connection_established;
}

static void online_initialize_logged_on_controllers_mutelist(_XONLINE_USER *users)
{
	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		if (users[controller_index].xuid.userid != 0 &&
			users[controller_index].szGamertag[0] != 0 &&
			users[controller_index].hr >= 0 &&
			!online_xuid_is_guest_account(online_user_get_xuid(&users[controller_index])))
		{
			online_mutelist_dispose(controller_index);
			online_mutelist_startup(controller_index);
			online_mutelist_get(controller_index);
		}
	}
}

static void online_update_logged_on_controllers_presence_status(_XONLINE_USER *users)
{
	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		bool logged_in = false;

		if (users[controller_index].xuid.userid != 0 && users[controller_index].szGamertag[0] != 0)
		{
			if (users[controller_index].hr >= 0)
			{
				s_halo_state_data state_data;
				s_halo_state_data_wire wire_state_data;

				if (!online_xuid_is_guest_account(online_user_get_xuid(&users[controller_index])))
				{
					s_transport_secure_identifier session_id = { 0 };

					state_data.player_state = _mgs_player_state_in_menu;
					state_data.elapsed_time = 0;
					state_data.remaining_time = SHORT_MAX;
					state_data.party_state = _party_state_not_in_party;
					state_data.game_state = _game_state_not_in_game;

					online_set_mgs_title_friend_state_data(&wire_state_data, &state_data);
					online_update_player_status(controller_index, &session_id, &wire_state_data, 0);
				}

				logged_in = true;
				NETWORK_EVENT(_network_event_level_message, (
					"online:task: gamertag '%s' (xuid= 0x%08lX%08lX) @ controller #%d logged in successfully to XBox Live",
					users[controller_index].szGamertag,
					(dword)(users[controller_index].xuid.userid >> 32),
					(dword)(users[controller_index].xuid.userid & 0xFFFFFFFF),
					controller_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"online:task: failed to logon player %s at controller #%d",
					users[controller_index].szGamertag,
					controller_index));
			}
		}
	}
}

static bool online_process_change_logon_users_task(s_online_task *task, long task_index)
{
	bool succeeded = false;
	long hr = online_continue_task(task);

	switch (hr)
	{
	case XONLINETASK_S_RUNNING:
	case XONLINE_S_LOGON_COMMIT_USER_CHANGE:
		task->logon_result = _online_logon_pending;
		succeeded = true;
		break;
	case XONLINE_S_LOGON_USER_CHANGE_COMPLETE:
		task->logon_result = _online_logon_connection_established;
		SET_FLAG(task->flags, _online_task_complete_bit, true);
		if (online_handle_successful_logon(task))
		{
			succeeded = true;
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: logged on user set changed successfully"));
		}
		else
		{
			SET_FLAG(task->flags, _online_task_failed_bit, true);
			if (task->logon_result == _online_logon_pending || task->logon_result == _online_logon_connection_established)
			{
				task->logon_result = _online_logon_failed;
			}
			NETWORK_EVENT(_network_event_level_verbose, ("online:task: logged on user set NOT changed successfully"));
		}
		break;
	case XONLINE_E_LOGON_CHANGE_USER_FAILED:
		{
			e_online_logon_user_result user_result = online_get_change_logon_user_result(task);
			task->logon_result = _online_logon_failed;
			if (user_result == _online_logon_user_account_requires_management)
			{
				task->logon_result = _online_logon_account_requires_management;
			}
		}
		break;
	case XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE:
		task->logon_result = _online_logon_cannot_access_service;
		break;
	case XONLINE_E_LOGON_SERVERS_TOO_BUSY:
		task->logon_result = _online_logon_servers_too_busy;
		break;
	case XONLINE_E_LOGON_UPDATE_REQUIRED:
		task->logon_result = _online_logon_update_required;
		break;
	case XONLINE_E_LOGON_INVALID_USER:
		task->logon_result = _online_logon_invalid_user;
		break;
	default:
		task->logon_result = _online_logon_failed;
		break;
	}

	if (!succeeded)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:task: XBOX Online login failed w/ %s", online_error_get_string(hr)));
		SET_FLAG(task->flags, _online_task_complete_bit, true);
		SET_FLAG(task->flags, _online_task_failed_bit, true);
	}

	return succeeded;
}

static long online_process_general_task(s_online_task *task, long task_index)
{
	long hr = online_continue_task(task);

	if (hr >= 0)
	{
		switch (hr)
		{
		case XONLINETASK_S_RESULTS_AVAIL:
			SET_FLAG(task->flags, _online_task_partial_results_bit, true);
			break;
		case XONLINETASK_S_RUNNING:
		case XONLINETASK_S_RUNNING_IDLE:
			break;
		default:
			NETWORK_EVENT(_network_event_level_message, (
				"online:task: %s succeeded but with non-success HRESULT %s",
				online_task_type_to_string(task->type),
				online_error_get_string(hr)));
			/* fall through */
		case XONLINETASK_S_SUCCESS:
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			SET_FLAG(task->flags, _online_task_active_bit, false);
			break;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"online:task: %s failed w/ error %s",
			online_task_type_to_string(task->type),
			online_error_get_string(hr)));
		SET_FLAG(task->flags, _online_task_failed_bit, true);
		SET_FLAG(task->flags, _online_task_complete_bit, true);
		SET_FLAG(task->flags, _online_task_active_bit, false);
	}

	return hr;
}

static void notify_network_storage_item_queue_of_results(long task_index, long hr)
{
	e_online_storage_request_results result = _online_storage_request_unknown_error;

	switch (hr)
	{
	case 0:
	case XONLINETASK_S_SUCCESS:
		result = _online_storage_request_success;
		break;
	case E_OUTOFMEMORY:
	case XONLINE_E_NO_SESSION:
	case XONLINE_E_USER_NOT_LOGGED_ON:
	case XONLINE_E_NOT_INITIALIZED:
	case XONLINE_E_NO_USER:
	case XONLINE_E_OUT_OF_MEMORY:
		result = _online_storage_request_service_error;
		break;
	case XONLINE_E_NO_GUEST_ACCESS:
	case XONLINE_E_STORAGE_ACCESS_DENIED:
		result = _online_storage_request_permission_error;
		break;
	case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
	case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
	case XONLINE_E_STORAGE_INVALID_FACILITY:
		result = _online_storage_request_location_error;
		break;
	case XONLINE_E_STORAGE_FILE_NOT_FOUND:
	case XONLINE_E_STORAGE_FILE_IS_ELSEWHERE:
		result = _online_storage_request_file_not_found;
		break;
	default:
		result = _online_storage_request_unknown_error;
		break;
	}

	network_storage_handle_task_result(task_index, result);
}

long online_continue_task(s_online_task *task)
{
	long hr = E_FAIL;

	if (task != NULL && task->handle != NULL && task->handle != (void *)NONE)
	{
		if ((task->type == _online_task_logon && transport_available()) || online_connection_established())
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTaskContinue", 1677);
			hr = XOnlineTaskContinue(task->handle);
			xbox_memory_consumer_end();
		}
		else
		{
			hr = XONLINE_E_LOGON_NO_NETWORK_CONNECTION;
		}
	}
	else
	{
		error(_error_silent, "tried to process an invalid task");
	}

	return hr;
}

long init_string_verify_task(e_controller_index controller_index, wchar_t *string)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);
	wchar_t *strings = string;

	if (task != NULL)
	{
		long hresult;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineQuerySearch", 1705);
		hresult = XOnlineStringVerify(1, &strings, XGetLanguage(), 0, &task->handle);
		xbox_memory_consumer_end();

		if (hresult >= 0)
		{
			e_controller_index task_controller = controller_index;
			online_task_setup(task, _online_task_string_verify, FLAG(_online_task_active_bit), task_controller);
			NETWORK_EVENT(_network_event_level_message, ("online:textmessage: XOnlineStringVerify task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:textmessage: XOnlineStringVerify() failed w/ error %s", online_error_get_string(hresult)));
			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:textmessage: failed to allocate task resources for XOnlineStringVerify"));
	}

	return index;
}

long xonline_string_verify_get_results(long task_index)
{
	long hr = 0;
	long verify_result = 0;
	s_online_task *task = online_task_try_and_get(task_index);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStringVerifyGetResults", 1748);
		hr = XOnlineStringVerifyGetResults(task->handle, 1, &verify_result);
		if (hr < 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("online:textmessage: XOnlineStringVerifyGetResults() failed w/ error %s", online_error_get_string(hr)));
		}
		xbox_memory_consumer_end();
	}

	return verify_result;
}

e_online_logon_user_result online_get_logon_user_result(void)
{
	e_online_logon_user_result result = _online_logon_user_ok;
	_XONLINE_USER users[k_number_of_controllers];

	online_get_logged_on_users(users);

	for (long index = 0; index < k_number_of_controllers; index++)
	{
		long hr = users[index].hr;

		if (online_user_is_valid(&users[index]) && hr != 0)
		{
			if (hr == XONLINE_S_LOGON_USER_HAS_MESSAGE)
			{
				result = _online_logon_user_has_message;
			}
			else if (hr == XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT)
			{
				result = _online_logon_user_account_requires_management;
				break;
			}
			else
			{
				match_vassert(THIS_FILE, 1790, false, "Xbox Live docs say this error code is not possible.");
			}
		}
	}

	return result;
}

e_online_logon_user_result online_get_change_logon_user_result(s_online_task *task)
{
	long results[k_number_of_controllers];
	long hr;
	e_online_logon_user_result result = _online_logon_user_ok;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineChangeLogonUsersTaskGetResults", 1805);
	hr = XOnlineChangeLogonUsersTaskGetResults(task->handle, results);
	xbox_memory_consumer_end();

	for (long index = 0; index < k_number_of_controllers; index++)
	{
		if (results[index] != 0)
		{
			if (results[index] == XONLINE_S_LOGON_USER_HAS_MESSAGE)
			{
				result = _online_logon_user_has_message;
			}
			else if (results[index] == XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT)
			{
				result = _online_logon_user_account_requires_management;
				break;
			}
			else
			{
				match_vassert(THIS_FILE, 1825, false, "Xbox Live docs say this error code is not possible.");
			}
		}
	}

	return result;
}
