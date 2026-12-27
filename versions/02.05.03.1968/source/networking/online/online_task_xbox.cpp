/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "memory/data.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\online\\online_task_xbox.cpp"

enum
{
	k_maximum_online_tasks = 24
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineTitleUpdate(dword dwTitleUpdateType);
	long __stdcall XOnlineFriendsStartup(void *hWorkEvent, void **phTask);
	long __stdcall XOnlineFriendsEnumerateFinish(void *hTask);
	long __stdcall XOnlineMutelistStartup(void *hWorkEvent, void **phTask);
	long __stdcall XOnlineTaskClose(void *hTask);
	long __stdcall XOnlineTaskContinue(void *hTask);
	_XONLINE_USER *__stdcall XOnlineGetLogonUsers(void);
	long __stdcall XOnlineGetServiceInfo(dword dwServiceId, void *pServiceInfo);
	long __stdcall XOnlineLogon(_XONLINE_USER *pUsers, dword *pdwServiceIds, dword cServices, void *hWorkEvent, void **phTask);
}

static void online_process_logon_task(s_online_task *task, long task_index);
static bool online_handle_successful_logon(void);
static void online_process_general_task(s_online_task *task, long task_index);
static bool online_reestablish_service_logon(long logon_task_index);

/* ---------- globals */

static s_data_array *g_task_data = NULL;

/* ---------- code */

void online_initialize(void)
{
	g_task_data = data_new("online tasks", k_maximum_online_tasks, sizeof(s_online_task));
	match_assert(THIS_FILE, 47, g_task_data!=NULL);
	data_make_valid(g_task_data);
}

void online_dispose(void)
{
	online_stop_all_tasks();
	data_dispose(g_task_data);
}

void online_update(void)
{
	s_data_iterator iterator;
	s_online_task *task;

	data_iterator_begin(&iterator, g_task_data);
	while ((task = (s_online_task *)data_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(task->flags, _online_task_active_bit))
		{
			match_assert(THIS_FILE, 76, task->handle!=NULL);

			switch (task->type)
			{
			case _online_task_logon:
				online_process_logon_task(task, iterator.index);
				break;
			default:
				online_process_general_task(task, iterator.index);
				break;
			}
		}
	}
}

void online_begin_title_update(void)
{
	dword param = 0;
	long hr;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTitleUpdate", 100);
	hr = XOnlineTitleUpdate(param);
	xbox_memory_consumer_end();

	if (hr < 0)
	{
		error(_error_silent, "title update failed");
	}
}

e_online_task_status online_task_get_status(long task_index)
{
	s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);
	e_online_task_status status;

	if (TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		status = _online_task_complete;
	}
	else if (TEST_FLAG(task->flags, _online_task_results_available_bit))
	{
		status = _online_task_results_available;
	}
	else if (TEST_FLAG(task->flags, _online_task_active_bit))
	{
		status = _online_task_in_progress;
	}
	else
	{
		status = _online_task_inactive;
	}

	return status;
}

void online_task_dispose(long task_index)
{
	s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);

	if (task->handle != NULL)
	{
		long hr;

		switch (task->type)
		{
		case _online_task_friends_enumeration:
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsEnumerateFinish", 153);
			hr = XOnlineFriendsEnumerateFinish(task->handle);
			xbox_memory_consumer_end();
			if (hr < 0)
			{
				error(_error_silent, "XOnlineFriendsEnumerateFinish() failed w/ error 0x%08lX", hr);
			}
			break;
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTaskClose", 166);
		hr = XOnlineTaskClose(task->handle);
		xbox_memory_consumer_end();
		match_vassert(THIS_FILE, 169, hr >= 0, "SUCCEEDED(hr)");
	}

	datum_delete(g_task_data, task_index);
}

long online_get_new_task(void)
{
	long task_index = datum_new(g_task_data);

	if (task_index != NONE)
	{
		s_online_task *task = DATUM_GET(g_task_data, task_index, s_online_task);

		task->handle = NULL;
		task->type = (e_online_task_type)NONE;
		task->controller_index = k_no_controller;
		task->flags = FLAG(_online_task_inactive_bit);
	}

	return task_index;
}

void online_task_recycle(long generic_task_index)
{
	s_online_task *task = DATUM_GET(g_task_data, generic_task_index, s_online_task);
	e_online_task_type type = task->type;
	char controller_index = task->controller_index;
	char const *description = task->description;
	long index;

	online_task_dispose(generic_task_index);

	index = datum_new_at_index(g_task_data, generic_task_index);
	match_assert(THIS_FILE, 211, index==generic_task_index);

	task = DATUM_GET(g_task_data, index, s_online_task);
	SET_FLAG(task->flags, _online_task_inactive_bit, true);
	task->type = type;
	task->controller_index = controller_index;
	task->description = description;
}

char *online_task_type_to_string(e_online_task_type task_type)
{
	char *result;

	switch (task_type)
	{
	case _online_task_unknown_type:
		result = "_online_task_unknown_type";
		break;
	case _online_task_logon:
		result = "_online_task_logon";
		break;
	case _online_task_content_installation:
		result = "_online_task_content_installation";
		break;
	case _online_task_content_removal:
		result = "_online_task_content_removal";
		break;
	case _online_task_content_verification:
		result = "_online_task_content_verification";
		break;
	case _online_task_session_enumeration:
		result = "_online_task_session_enumeration";
		break;
	case _online_task_get_accepted_game_invites:
		result = "_online_task_get_accepted_game_invites";
		break;
	case _online_task_friends_startup:
		result = "_online_task_friends_startup";
		break;
	case _online_task_friends_enumeration:
		result = "_online_task_friends_enumeration";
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
	case _online_task_notification_enumerate:
		result = "_online_task_notification_enumerate";
		break;
	case _online_task_notification_set_user_data:
		result = "_online_task_notification_set_user_data";
		break;
	case _online_task_offering_search_for_new:
		result = "_online_task_offering_search_for_new";
		break;
	case _online_task_offering_cancel:
		result = "_online_task_offering_cancel";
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
	case _online_task_title_update:
		result = "_online_task_title_update";
		break;
	case _online_task_verify_nickname:
		result = "_online_task_verify_nickname";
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
	default:
		result = "<unknown>";
		break;
	}

	return result;
}

s_online_task *online_task_get(long task_index)
{
	return DATUM_GET(g_task_data, task_index, s_online_task);
}

void online_stop_all_tasks(void)
{
	long task_index;

	for (task_index = data_next_index(g_task_data, NONE); task_index != NONE; task_index = data_next_index(g_task_data, task_index))
	{
		online_task_dispose(task_index);
	}
}

/* ---------- private code */

static void online_process_logon_task(s_online_task *task, long task_index)
{
	if (!TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTaskContinue", 449);
		hr = XOnlineTaskContinue(task->handle);
		xbox_memory_consumer_end();

		switch (hr)
		{
		case XONLINETASK_S_RUNNING:
			break;
		case XONLINE_S_LOGON_CONNECTION_ESTABLISHED:
			if (!TEST_FLAG(task->flags, _online_task_results_available_bit))
			{
				if (online_handle_successful_logon())
				{
					SET_FLAG(task->flags, _online_task_results_available_bit, true);
					console_printf("Welcome to PartnerNet (XBox Live)");
				}
				else
				{
					SET_FLAG(task->flags, _online_task_complete_bit, true);
				}
			}
			break;
		case XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE:
			error(_error_silent, "XBOX Online login failed w/ XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE");
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		case XONLINE_E_LOGON_CONNECTION_LOST:
			error(_error_silent, "XBOX Online login failed w/ XONLINE_E_LOGON_CONNECTION_LOST");
			if (TEST_FLAG(task->flags, _online_task_complete_bit))
			{
				online_reestablish_service_logon(task_index);
			}
			break;
		case XONLINE_E_LOGON_INVALID_USER:
			error(_error_silent, "XBox Online login failed w/ XONLINE_E_LOGON_INVALID_USER");
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		case XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON:
			error(_error_silent, "XBOX Online login failed w/ XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON");
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		case XONLINE_E_LOGON_SERVERS_TOO_BUSY:
			error(_error_silent, "XBOX Online login failed w/ XONLINE_E_LOGON_SERVERS_TOO_BUSY");
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		case XONLINE_E_LOGON_UPDATE_REQUIRED:
			error(_error_silent, "XBOX Online login failed w/ XONLINE_E_LOGON_UPDATE_REQUIRED");
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		default:
			error(_error_silent, "XBOX Online login failed w/ error 0x%08lX", hr);
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			break;
		}

		if (TEST_FLAG(task->flags, _online_task_complete_bit))
		{
			_XONLINE_USER empty_account;
			char controller_index;

			csmemset(&empty_account, 0, sizeof(empty_account));

			for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
				controller_index != k_no_controller;
				controller_index = user_interface_controller_get_next_controller(controller_index))
			{
				user_interface_controller_set_xbox_live_account(controller_index, &empty_account);
			}
		}
	}
}

static bool online_handle_successful_logon(void)
{
	dword service_ids[] =
	{
		XONLINE_MATCHMAKING_SERVICE,
		XONLINE_STATISTICS_SERVICE,
		XONLINE_FEEDBACK_SERVICE,
		XONLINE_CONTENT_AVAILABLE_SERVICE
	};
	e_online_logon_result logon_result = _online_logon_connection_established;
	char controller_index;
	_XONLINE_USER *logon_users;
	long index;
	long hr;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetLogonUsers", 300);
	logon_users = XOnlineGetLogonUsers();
	xbox_memory_consumer_end();

	if (logon_users != NULL)
	{
		for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			bool signed_in = false;

			if (logon_users[controller_index].xuid.userid != 0 && logon_users[controller_index].szGamertag[0] != '\0')
			{
				if (logon_users[controller_index].hr >= 0)
				{
					console_printf("player %s logged in successfully to XBox Live", logon_users[controller_index].szGamertag);
					online_update_player_status(controller_index, 0);
					user_interface_controller_set_xbox_live_account_signed_in(controller_index, true);
					signed_in = true;
				}
				else
				{
					error(_error_silent, "failed to logon player %s", logon_users[controller_index].szGamertag);
				}
			}

			if (!signed_in)
			{
				_XONLINE_USER empty_account;

				csmemset(&empty_account, 0, sizeof(empty_account));
				user_interface_controller_set_xbox_live_account(controller_index, &empty_account);
			}
		}

		for (index = 0; index < NUMBEROF(service_ids); index++)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetServiceInfo", 347);
			hr = XOnlineGetServiceInfo(service_ids[index], NULL);
			xbox_memory_consumer_end();

			if (hr < 0)
			{
				switch (hr)
				{
				case XONLINE_E_LOGON_SERVICE_NOT_AUTHORIZED:
					logon_result = _online_logon_service_not_authorized;
					break;
				case XONLINE_E_LOGON_SERVICE_TEMPORARILY_UNAVAILABLE:
					logon_result = _online_logon_service_temporarily_unavailable;
					break;
				default:
					logon_result = _online_logon_failed;
					break;
				}

				error(_error_silent, "service #0x%08lX unavailable", service_ids[index]);
				break;
			}
		}

		if (logon_result == _online_logon_connection_established)
		{
			long friends_task_index;
			long mutelist_task_index;
			s_online_task *task;

			if ((friends_task_index = online_get_new_task()) != NONE &&
				(mutelist_task_index = online_get_new_task()) != NONE)
			{
				task = online_task_get(friends_task_index);
				task->type = _online_task_friends_startup;
				task->controller_index = k_no_controller;
				SET_FLAG(task->flags, _online_task_persistent_bit, true);
				task->description = "buddylist task";

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsStartup", 390);
				hr = XOnlineFriendsStartup(NULL, &task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					SET_FLAG(task->flags, _online_task_active_bit, true);
				}
				else
				{
					error(_error_silent, "buddylist task failed to startup");
					online_task_dispose(friends_task_index);
				}

				task = online_task_get(mutelist_task_index);
				task->type = _online_task_mutelist_startup;
				task->controller_index = k_no_controller;
				SET_FLAG(task->flags, _online_task_persistent_bit, true);
				task->description = "mutelist task";

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMutelistStartup", 410);
				hr = XOnlineMutelistStartup(NULL, &task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					SET_FLAG(task->flags, _online_task_active_bit, true);
				}
				else
				{
					error(_error_silent, "mutelist task failed to startup!");
					online_task_dispose(mutelist_task_index);
				}
			}
			else
			{
				error(_error_silent, "failed to allocate resources for buddylist & mutelist tasks");

				if (friends_task_index != NONE)
				{
					online_task_dispose(friends_task_index);
				}

				if (mutelist_task_index != NONE)
				{
					online_task_dispose(mutelist_task_index);
				}
			}
		}
	}
	else
	{
		error(_error_silent, "somehow managed to logon to XBOX online but no users returned?");
		logon_result = _online_logon_failed;
	}

	return logon_result == _online_logon_connection_established;
}

static void online_process_general_task(s_online_task *task, long task_index)
{
	long hr;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTaskContinue", 537);
	hr = XOnlineTaskContinue(task->handle);
	xbox_memory_consumer_end();

	switch (hr)
	{
	case XONLINETASK_S_RESULTS_AVAIL:
		SET_FLAG(task->flags, _online_task_results_available_bit, true);
		break;
	case XONLINETASK_S_RUNNING:
		break;
	default:
		if (TEST_FLAG(task->flags, _online_task_automatic_disposal_bit))
		{
			console_printf("autoclosing %s task", online_task_type_to_string(task->type));
			online_task_dispose(task_index);
		}
		else
		{
			SET_FLAG(task->flags, _online_task_complete_bit, true);
			SET_FLAG(task->flags, _online_task_active_bit, false);
		}
		break;
	}
}

static bool online_reestablish_service_logon(long logon_task_index)
{
	dword service_ids[] =
	{
		XONLINE_MATCHMAKING_SERVICE,
		XONLINE_STATISTICS_SERVICE,
		XONLINE_FEEDBACK_SERVICE,
		XONLINE_CONTENT_AVAILABLE_SERVICE
	};
	_XONLINE_USER accounts[k_number_of_controllers];
	s_online_task *logon_task;
	char controller;
	bool succeeded;
	long hr;

	online_task_recycle(logon_task_index);
	logon_task = DATUM_GET(g_task_data, logon_task_index, s_online_task);
	match_assert(THIS_FILE, 578, logon_task->type==_online_task_logon);

	for (controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		user_interface_controller_get_xbox_live_account(controller, &accounts[controller]);
	}

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineLogon", 587);
	hr = XOnlineLogon(accounts, service_ids, NUMBEROF(service_ids), NULL, &logon_task->handle);
	xbox_memory_consumer_end();

	if (hr >= 0)
	{
		SET_FLAG(logon_task->flags, _online_task_active_bit, true);
		succeeded = true;
	}
	else
	{
		error(_error_silent, "XOnlineLogon() failed w/ error 0x%08lX in online_reestablish_service_logon()", hr);
		SET_FLAG(logon_task->flags, _online_task_complete_bit, true);
		succeeded = false;
	}

	return succeeded;
}
