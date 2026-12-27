/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "input/input.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\online\\online_account_xbox.cpp"

enum
{
	XONLINE_PASSCODE_DPAD_UP = 1,
	XONLINE_PASSCODE_DPAD_DOWN = 2,
	XONLINE_PASSCODE_DPAD_LEFT = 3,
	XONLINE_PASSCODE_DPAD_RIGHT = 4,
	XONLINE_PASSCODE_GAMEPAD_X = 5,
	XONLINE_PASSCODE_GAMEPAD_Y = 6,
	XONLINE_PASSCODE_GAMEPAD_LEFT_TRIGGER = 9,
	XONLINE_PASSCODE_GAMEPAD_RIGHT_TRIGGER = 10
};

enum _XONLINE_NOTIFICATION_TYPE
{
	XONLINE_NOTIFICATION_FRIEND_REQUEST = 0,
	XONLINE_NOTIFICATION_GAME_INVITE,
	XONLINE_NOTIFICATION_NEW_GAME_INVITE,
	XONLINE_NOTIFICATION_GAME_INVITE_ANSWER
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineGetUsers(_XONLINE_USER *users, dword *user_count);
	long __stdcall XOnlineLogon(_XONLINE_USER *users, dword *service_ids, dword service_count, void *work_event, void **task_handle);
	long __stdcall XOnlineLogonTaskGetResults(void *task_handle);
	long __stdcall XOnlineNotificationSetState(dword user_index, dword state_flags, s_transport_secure_identifier session_id, dword state_data_size, void const *state_data);
	int __stdcall XOnlineGetNotification(dword user_index, _XONLINE_NOTIFICATION_TYPE notification_type);
	long __stdcall XOnlineFriendsGetAcceptedGameInvite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite);
}

/* ---------- public code */

word online_enumerate_accounts(char controller_index, _XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS])
{
	dword number_of_accounts;
#ifdef DEBUG
	unsigned long start_time = system_milliseconds();
#endif
	long hr;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetUsers", 37);
	hr = XOnlineGetUsers(accounts, &number_of_accounts);
	xbox_memory_consumer_end();

	if (hr >= 0)
	{
		match_assert(THIS_FILE, 43, number_of_accounts <= XONLINE_MAX_STORED_ONLINE_USERS);
	}
	else
	{
		number_of_accounts = 0;
	}

#ifdef DEBUG
	console_printf("enumeration of XBox Online accounts took %ld milliseconds", system_milliseconds() - start_time);
#endif

	return (word)number_of_accounts;
}

bool online_account_requires_passcode(_XONLINE_USER *account)
{
	bool result = false;

	match_assert(THIS_FILE, 61, account!=NULL);

	if ((account->xuid.user_flags & XONLINE_USER_GUEST_MASK) != 0)
	{
	}
	else if ((account->dwUserOptions & XONLINE_USER_OPTION_REQUIRE_PASSCODE) != 0)
	{
		result = true;
	}

	return result;
}

byte online_gamepad_button_to_passcode_byte(byte button)
{
	byte result;

	switch (button)
	{
	case _gamepad_analog_button_x:
		result = XONLINE_PASSCODE_GAMEPAD_X;
		break;
	case _gamepad_analog_button_y:
		result = XONLINE_PASSCODE_GAMEPAD_Y;
		break;
	case _gamepad_analog_button_left_trigger:
		result = XONLINE_PASSCODE_GAMEPAD_LEFT_TRIGGER;
		break;
	case _gamepad_analog_button_right_trigger:
		result = XONLINE_PASSCODE_GAMEPAD_RIGHT_TRIGGER;
		break;
	case _gamepad_binary_button_dpad_up:
		result = XONLINE_PASSCODE_DPAD_UP;
		break;
	case _gamepad_binary_button_dpad_down:
		result = XONLINE_PASSCODE_DPAD_DOWN;
		break;
	case _gamepad_binary_button_dpad_left:
		result = XONLINE_PASSCODE_DPAD_LEFT;
		break;
	case _gamepad_binary_button_dpad_right:
		result = XONLINE_PASSCODE_DPAD_RIGHT;
		break;
	default:
		result = 0;
		break;
	}

	return result;
}

void online_set_pin_for_user(char controller_index, byte pin[XONLINE_PASSCODE_LENGTH])
{
}

long online_logon_players(_XONLINE_USER players[k_number_of_controllers])
{
	bool success = false;
	long task_index = online_get_new_task();
	s_online_task *task;

	if (task_index != NONE)
	{
		dword service_ids[] =
		{
			XONLINE_MATCHMAKING_SERVICE,
			XONLINE_STATISTICS_SERVICE,
			XONLINE_FEEDBACK_SERVICE,
			XONLINE_CONTENT_AVAILABLE_SERVICE
		};
		long hr;

		task = online_task_get(task_index);
		task->type = _online_task_logon;
		task->controller_index = k_no_controller;
		SET_FLAG(task->flags, _online_task_active_bit, true);
#ifdef DEBUG
		task->description = "logon task";
#endif

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineLogon", 126);
		hr = XOnlineLogon(players, service_ids, NUMBEROF(service_ids), NULL, &task->handle);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			success = true;
		}
		else
		{
			error(_error_silent, "XOnlineLogon() failed w/ error 0x%08lX", hr);
		}
	}
	else
	{
		error(_error_silent, "unable to allocate task resources for XBox Online logon");
	}

	if (!success)
	{
		if (task_index != NONE)
		{
			online_task_dispose(task_index);
		}

		task_index = NONE;
	}

	return task_index;
}

e_online_logon_result online_get_player_logon_results(long task_index)
{
	e_online_logon_result result = _online_logon_failed;
	s_online_task *task = online_task_get(task_index);

	match_assert(THIS_FILE, 163, task->type==_online_task_logon);

	if (TEST_FLAG(task->flags, _online_task_results_available_bit) || TEST_FLAG(task->flags, _online_task_complete_bit))
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineLogonTaskGetResults", 170);
		hr = XOnlineLogonTaskGetResults(task->handle);
		xbox_memory_consumer_end();

		switch (hr)
		{
		case XONLINETASK_S_RUNNING:
			result = _online_logon_pending;
			break;
		case XONLINE_S_LOGON_CONNECTION_ESTABLISHED:
			result = _online_logon_connection_established;
			break;
		case XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE:
			result = _online_logon_cannot_access_service;
			break;
		case XONLINE_E_LOGON_CONNECTION_LOST:
			result = _online_logon_connection_lost;
			break;
		case XONLINE_E_LOGON_INVALID_USER:
			result = _online_logon_invalid_user;
			break;
		case XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON:
			result = _online_logon_kicked_by_duplicate_logon;
			break;
		case XONLINE_E_LOGON_SERVERS_TOO_BUSY:
			result = _online_logon_servers_too_busy;
			break;
		case XONLINE_E_LOGON_UPDATE_REQUIRED:
			result = _online_logon_update_required;
			break;
		default:
			result = _online_logon_failed;
			break;
		}
	}
	else
	{
		result = _online_logon_pending;
	}

	return result;
}

void online_logout_players(long task_index)
{
	_XONLINE_USER empty_account;
	char controller_index;

	online_stop_all_tasks();
	csmemset(&empty_account, 0, sizeof(empty_account));

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		user_interface_controller_set_xbox_live_account(controller_index, &empty_account);
	}
}

void online_update_player_status(char controller_index, dword flags)
{
	dword state_flags = XONLINE_FRIENDSTATE_FLAG_ONLINE;
	s_transport_secure_identifier empty_session_id;
	long hr;

	if (TEST_FLAG(flags, _online_player_status_joinable_bit))
	{
		state_flags |= XONLINE_FRIENDSTATE_FLAG_JOINABLE;
	}

	if (TEST_FLAG(flags, _online_player_status_playing_bit))
	{
		state_flags |= XONLINE_FRIENDSTATE_FLAG_PLAYING;
	}

	if (voice_device_is_connected(controller_index))
	{
		state_flags |= XONLINE_FRIENDSTATE_FLAG_VOICE;
	}

	csmemset(&empty_session_id, 0, sizeof(empty_session_id));

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineNotificationSetState", 257);
	hr = XOnlineNotificationSetState(controller_index, state_flags, empty_session_id, 0, NULL);
	xbox_memory_consumer_end();

	if (hr < 0)
	{
		error(_error_silent, "XOnlineNotificationSetState() failed");
	}
}

e_online_notification_type online_notification_retrieve(char controller_index)
{
	e_online_notification_type result = _online_notification_none;
	int notification_available;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNotification", 281);
	notification_available = XOnlineGetNotification(controller_index, XONLINE_NOTIFICATION_FRIEND_REQUEST);
	xbox_memory_consumer_end();
	if (notification_available)
	{
		result = _online_notification_friend_invite;
	}
	else
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNotification", 292);
		notification_available = XOnlineGetNotification(controller_index, XONLINE_NOTIFICATION_GAME_INVITE);
		xbox_memory_consumer_end();
		if (notification_available)
		{
			result = _online_notification_game_invite;
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNotification", 303);
			notification_available = XOnlineGetNotification(controller_index, XONLINE_NOTIFICATION_NEW_GAME_INVITE);
			xbox_memory_consumer_end();
			if (notification_available)
			{
				result = _online_notification_game_invite;
			}
			else
			{
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNotification", 314);
				XOnlineGetNotification(controller_index, XONLINE_NOTIFICATION_GAME_INVITE_ANSWER);
				xbox_memory_consumer_end();
				/* an original bug: the result of this call is not looked at */
				if (notification_available)
				{
					result = _online_notification_game_invite_answer;
				}
			}
		}
	}

	return result;
}

bool online_get_logged_in_player(char controller_index, _XONLINE_USER *online_user)
{
	user_interface_controller_get_xbox_live_account(controller_index, online_user);

	return user_interface_controller_xbox_live_account_signed_in(controller_index);
}

bool online_search_for_stored_game_invite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite)
{
	long hr;

	match_assert(THIS_FILE, 345, stored_invite!=NULL);

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsGetAcceptedGameInvite", 347);
	hr = XOnlineFriendsGetAcceptedGameInvite(stored_invite);
	xbox_memory_consumer_end();

	return hr >= 0;
}
