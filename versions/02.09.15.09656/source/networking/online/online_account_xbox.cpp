/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper_file.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_message_of_the_day.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\online\\online_account_xbox.cpp"

enum
{
	k_xonline_user_country_shift = 8,
	k_country_code_count = 109
};

enum e_country_code
{
	_country_code_none = 0
};

enum
{
	XC_AUTO_LOGON_ALLOWED = 1
};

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

enum
{
	XONLINE_NOTIFICATION_STATE_FLAG_MORE_ITEMS = 0x00000001,
	XONLINE_NOTIFICATION_STATE_FLAG_OVERFLOW_ITEMS = 0x00000002,
	XONLINE_NOTIFICATION_STATE_FLAG_PENDING_SYNC = 0x80000000
};

/* ---------- types */

struct _XONLINE_SERVICE_INFO
{
	dword dwServiceID;
	dword serviceIP;
	word wServicePort;
	word wReserved;
};

#pragma pack(push, 1)
struct _XONLINE_NOTIFICATION_EX_INFO
{
	byte bMessageType;
	dword dwMessageID;
	dword dwNotifyFlags;
};
#pragma pack(pop)

/* ---------- prototypes */

extern "C"
{
	dword __stdcall XGetAutoLogonFlag(void);
	int __stdcall XNetUnregisterInAddr(dword in_addr);
	long __stdcall XOnlineGetUsers(_XONLINE_USER *users, long *user_count);
	long __stdcall XOnlineLogon(_XONLINE_USER *users, dword *service_ids, dword service_count, void *work_event, void **task_handle);
	long __stdcall XOnlineChangeLogonUsers(_XONLINE_USER *users, void *work_event, void **task_handle);
	long __stdcall XOnlineLogonTaskGetResults(void *task_handle);
	_XONLINE_USER *__stdcall XOnlineGetLogonUsers(void);
	long __stdcall XOnlineNotificationSetState(dword user_index, dword state_flags, s_transport_secure_identifier session_id, dword state_data_size, void const *state_data);
	int __stdcall XOnlineGetNotificationEx(dword user_index, _XONLINE_NOTIFICATION_EX_INFO *notification, dword *flags);
	long __stdcall XOnlineFriendsGetAcceptedGameInvite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite);
	long __stdcall XOnlineGetServiceInfo(dword service_id, _XONLINE_SERVICE_INFO *service_info);
}

void get_service_ids(dword service_ids[k_number_of_online_services]);
bool online_get_logged_in_player(e_controller_index controller_index, _XONLINE_USER *online_user);
static void PrepareForChangeLogonUsers(void);
static void connection_lost(void);

/* ---------- globals */

long g_last_logon_task_result_code;
long g_last_change_logon_task_result_code;
bool g_override_logon_task;
long g_logon_task_override_result_code;

static long g_logon_task_index = NONE;
static e_online_logon_result g_last_logon_task_result = _online_logon_failed;

/* ---------- public code */

bool online_logon_task_active_without_error(void)
{
	bool result = false;

	if (g_logon_task_index != NONE)
	{
		switch (online_get_logon_task_result(g_logon_task_index))
		{
		case _online_logon_pending:
		case _online_logon_connection_established:
			result = true;
			break;
		}
	}

	return result;
}

bool online_logon_task_in_progress(e_online_logon_result *result, bool *recommended_messages_available)
{
	bool in_progress = (g_logon_task_index != NONE);

	match_assert(THIS_FILE, 82, result!=NULL);
	match_assert(THIS_FILE, 83, recommended_messages_available!=NULL);

	*recommended_messages_available = false;
	*result = online_get_logon_task_result(g_logon_task_index);

	if (*result == _online_logon_connection_established)
	{
		s_online_task *task = online_task_try_and_get(g_logon_task_index);

		if (task != NULL)
		{
			*recommended_messages_available = TEST_FLAG(task->flags, _online_task_recommended_messages_bit);
			SET_FLAG(task->flags, _online_task_recommended_messages_bit, false);
		}
	}

	return in_progress;
}

bool online_connection_established(void)
{
	bool result = false;

	if (g_logon_task_index != NONE)
	{
		switch (online_get_logon_task_result(g_logon_task_index))
		{
		case _online_logon_connection_established:
			result = true;
			break;
		}
	}

	return result;
}

bool online_service_granted(dword service_id)
{
	bool result = false;

	for (long index = 0; index < k_number_of_online_services; index++)
	{
		if (online_services_used_by_title[index].service_id == service_id)
		{
			result = online_services_used_by_title[index].granted;
		}
	}

	return result;
}

long online_enumerate_accounts(e_controller_index controller_index, _XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS])
{
	unsigned long start_time = system_milliseconds();
	long user_count;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetUsers", 145);
	long hr = XOnlineGetUsers(accounts, &user_count);
	xbox_memory_consumer_end();

	unsigned long end_time = system_milliseconds();

	if (hr >= 0)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("online:account: enumeration of XBox Online accounts took %d milliseconds", end_time - start_time));
	}
	else
	{
		user_count = 0;
	}

	return user_count;
}

bool online_account_requires_passcode(_XONLINE_USER *account)
{
	bool result = false;

	match_assert(THIS_FILE, 167, account!=NULL);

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

bool online_get_auto_logon_allowed(void)
{
	dword flag = XGetAutoLogonFlag();

	return (flag & XC_AUTO_LOGON_ALLOWED) ? true : false;
}

long online_logon_one_controller(e_controller_index controller_index, _XONLINE_USER *player)
{
	long result = NONE;
	s_online_task *task;

	match_assert(THIS_FILE, 219, 0<=controller_index && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 220, player!=NULL);

	if (transport_available())
	{
		_XONLINE_USER users[k_number_of_controllers];

		if (g_logon_task_index == NONE)
		{
			csmemset(users, 0, sizeof(users));
			csmemcpy(&users[controller_index], player, sizeof(_XONLINE_USER));

			g_logon_task_index = online_get_new_logon_task();
			task = online_task_try_and_get(g_logon_task_index);

			if (task != NULL)
			{
				dword service_ids[k_number_of_online_services];

				get_service_ids(service_ids);

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineLogon", 241);
				long hr = XOnlineLogon(users, service_ids, k_number_of_online_services, NULL, &task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					online_task_setup(task, _online_task_logon, FLAG(_online_task_active_bit), k_no_controller);

					NETWORK_EVENT(_network_event_level_verbose, ("online:account: XOnlineLogon task initiated successfully"));

					result = g_logon_task_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogon() failed w/ error 0x%08lX", hr));

					online_task_dispose(g_logon_task_index);
					g_logon_task_index = NONE;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: failed to allocate task resources for XOnlineLogon"));
			}
		}
		else
		{
			csmemset(users, 0, sizeof(users));
			csmemcpy(&users[controller_index], player, sizeof(_XONLINE_USER));

			long index;
			for (index = 0; index < k_number_of_controllers; index++)
			{
				if (index != controller_index)
				{
					_XONLINE_USER other_user;

					if (online_get_logged_in_player((e_controller_index)index, &other_user))
					{
						csmemcpy(&users[index], &other_user, sizeof(_XONLINE_USER));
					}
				}
			}

			long task_index = online_get_new_task();
			task = online_task_try_and_get(task_index);

			if (task != NULL)
			{
				match_assert(THIS_FILE, 300, !online_change_logon_users_task_in_progress());

				PrepareForChangeLogonUsers();

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineChangeLogonUsers", 304);
				long hr = XOnlineChangeLogonUsers(users, NULL, &task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					online_task_setup(task, _online_task_change_logon_users, FLAG(_online_task_active_bit), controller_index);

					NETWORK_EVENT(_network_event_level_verbose, ("online:account: XOnlineChangeLogonUsers() task initiated successfully"));

					result = task_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineChangeLogonUsers() failed w/ error 0x%08lX", hr));

					online_task_dispose(task_index);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: failed to allocate task resources for XOnlineChangeLogonUsers"));
			}
		}
	}

	return result;
}

inline void get_service_ids(dword service_ids[k_number_of_online_services])
{
	for (long index = 0; index < k_number_of_online_services; index++)
	{
		service_ids[index] = online_services_used_by_title[index].service_id;
	}
}

void online_transport_shutdown(void *unused)
{
	if (g_logon_task_index != NONE)
	{
		connection_lost();
	}
	else if (user_interface_is_active_mode_system_link() && game_in_progress() && game_is_multiplayer())
	{
		user_interface_squad_end_game();
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_network_link_lost, _console_window, NONE, NULL, NULL);
	}
}

void online_logout(void)
{
	if (g_logon_task_index != NONE)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("online:account: logging out of xbox live"));

		network_storage_queue_stop_all_tasks();
		online_stop_all_tasks();
		g_logon_task_index = NONE;
	}

	for (e_controller_index controller = first_controller(); controller != k_no_controller; controller = next_controller(controller))
	{
		user_interface_controller_switch_to_offline(controller);
	}

	network_set_online_environment(false);
	message_of_the_day_clear_ready_flag();
	multiplayer_game_hopper_file_clear_ready_flag();
	network_configuration_clear_ready_flag();
}

long online_logout_one_controller(e_controller_index controller_index)
{
	long logoff_task_index = NONE;
	long index;
	long task_index;
	long remaining_users;

	if (g_logon_task_index != NONE)
	{
		task_index = online_task_find_by_type_and_controller(_online_task_friends_enumeration, controller_index);

		if (task_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:account: disposing of friends list enumeration task for controller #%d", controller_index));

			online_task_dispose(task_index);
		}

		user_interface_controller_task_reset(controller_index);

		_XONLINE_USER users[k_number_of_controllers];
		csmemset(users, 0, sizeof(users));

		remaining_users = 0;

		for (index = remaining_users; index < k_number_of_controllers; index++)
		{
			if (index != controller_index)
			{
				_XONLINE_USER other_user;

				if (online_get_logged_in_player((e_controller_index)index, &other_user))
				{
					csmemcpy(&users[index], &other_user, sizeof(_XONLINE_USER));
					remaining_users++;
				}
			}
		}

		if (remaining_users > 0)
		{
			task_index = online_get_new_task();
			s_online_task *task = online_task_try_and_get(task_index);

			if (task != NULL)
			{
				PrepareForChangeLogonUsers();

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineChangeLogonUsers", 449);
				long hr = XOnlineChangeLogonUsers(users, NULL, &task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					online_task_setup(task, _online_task_change_logon_users, FLAG(_online_task_active_bit), controller_index);

					NETWORK_EVENT(_network_event_level_verbose, ("online:account: XOnlineChangeLogonUsers task initiated successfully"));

					logoff_task_index = task_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineChangeLogonUsers() failed w/ error 0x%08lX", hr));

					online_task_dispose(task_index);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: failed to allocate task resources for XOnlineChangeLogonUsers()"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:account: signed out the last controller, logging off of xbox live..."));

			online_logout();
		}
	}

	return logoff_task_index;
}

e_online_logon_result online_get_logon_task_result(long task_index)
{
	e_online_logon_result result = _online_logon_failed;
	s_online_task *task = NULL;
	long hr;

	if (task_index != NONE)
	{
		task = online_task_try_and_get(task_index);
	}

	if (task == NULL)
	{
		result = g_last_logon_task_result;
	}
	else if (task->type == _online_task_change_logon_users)
	{
		result = task->logon_result;
	}
	else if (TEST_FLAG(task->flags, _online_task_failed_bit))
	{
		result = g_last_logon_task_result;
	}
	else if (task->handle == NULL || task->handle == (void *)NONE)
	{
		result = _online_logon_failed;
		g_last_logon_task_result = result;
	}
	else if (!transport_available())
	{
		NETWORK_EVENT(_network_event_level_error, ("online:account: reporting _online_logon_connection_lost because link cable was disconnected"));

		SET_FLAG(task->flags, _online_task_failed_bit, true);
		result = _online_logon_connection_lost;
		g_last_logon_task_result = result;
	}
	else
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineLogonTaskGetResults", 531);
		hr = XOnlineLogonTaskGetResults(task->handle);
		xbox_memory_consumer_end();

#ifdef DEBUG
		g_last_logon_task_result_code = hr;

		if (g_override_logon_task)
		{
			hr = g_logon_task_override_result_code;
		}
#endif

		switch (hr)
		{
		case XONLINETASK_S_RUNNING:
			result = _online_logon_pending;
			break;

		case XONLINE_S_LOGON_CONNECTION_ESTABLISHED:
			result = _online_logon_connection_established;
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				e_online_logon_user_result user_result = online_get_logon_user_result();

				if (user_result == _online_logon_user_has_message)
				{
					SET_FLAG(task->flags, _online_task_recommended_messages_bit, true);
				}
				else if (user_result == _online_logon_user_account_requires_management)
				{
					SET_FLAG(task->flags, _online_task_failed_bit, true);
					result = _online_logon_account_requires_management;
				}
			}
			else
			{
				result = _online_logon_failed;
			}
			break;

		case XONLINE_S_LOGON_USER_HAS_MESSAGE:
			match_vassert(THIS_FILE, 574, false, "Live docs say XONLINE_S_LOGON_USER_HAS_MESSAGE can't be returned here.");
			result = _online_logon_connection_established;
			SET_FLAG(task->flags, _online_task_recommended_messages_bit, true);
			if (TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				result = _online_logon_failed;
			}
			break;

		case XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT:
			match_vassert(THIS_FILE, 583, false, "Live docs say XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT can't be returned here.");
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_account_requires_management;
			break;

		case XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_cannot_access_service;
			break;

		case XONLINE_E_LOGON_CONNECTION_LOST:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_CONNECTION_LOST"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_connection_lost;
			break;

		case XONLINE_E_LOGON_INVALID_USER:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_INVALID_USER"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_invalid_user;
			break;

		case XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_kicked_by_duplicate_logon;
			break;

		case XONLINE_E_LOGON_SERVERS_TOO_BUSY:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_SERVERS_TOO_BUSY"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_servers_too_busy;
			break;

		case XONLINE_E_LOGON_UPDATE_REQUIRED:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned XONLINE_E_LOGON_UPDATE_REQUIRED"));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_update_required;
			break;

		default:
			if (!TEST_FLAG(task->flags, _online_task_failed_bit))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineLogonTaskGetResults returned 0x%08lX", hr));
				SET_FLAG(task->flags, _online_task_failed_bit, true);
			}
			result = _online_logon_failed;
			break;
		}

		g_last_logon_task_result = result;
	}

	return result;
}

void online_get_logged_on_users(_XONLINE_USER players[k_number_of_controllers])
{
	match_assert(THIS_FILE, 661, players!=NULL);

	csmemset(players, 0, sizeof(_XONLINE_USER) * k_number_of_controllers);

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetLogonUsers", 665);
	_XONLINE_USER *logged_on_users = XOnlineGetLogonUsers();
	xbox_memory_consumer_end();

	if (logged_on_users != NULL)
	{
		csmemcpy(players, logged_on_users, sizeof(_XONLINE_USER) * k_number_of_controllers);
	}
}

void online_set_mgs_title_friend_state_data(s_halo_state_data_wire *user_data_wire, s_halo_state_data const *user_data)
{
	dword magic = k_halo_state_data_magic;

	match_assert(THIS_FILE, 683, user_data!=NULL);
	match_assert(THIS_FILE, 684, user_data_wire!=NULL);

	csmemset(user_data_wire, 0, sizeof(s_halo_state_data_wire));
	csmemcpy(user_data_wire, &magic, sizeof(word));

	byte time_byte = 0;

	if (user_data->elapsed_time > 0)
	{
		if (user_data->elapsed_time < 60)
		{
			time_byte = (byte)user_data->elapsed_time;
		}
		else if (user_data->elapsed_time < 180)
		{
			time_byte = (byte)((user_data->elapsed_time - 60) / 5 + 60);
		}
		else if (user_data->elapsed_time < 600)
		{
			time_byte = (byte)((user_data->elapsed_time - 180) / 10 + 84);
		}
		else
		{
			time_byte = 126;
		}
	}
	else if (user_data->remaining_time > 0)
	{
		if (user_data->remaining_time < 60)
		{
			time_byte = (byte)user_data->remaining_time;
		}
		else if (user_data->remaining_time < 180)
		{
			time_byte = (byte)((user_data->remaining_time - 60) / 5 + 60);
		}
		else if (user_data->remaining_time < 600)
		{
			time_byte = (byte)((user_data->remaining_time - 180) / 10 + 84);
		}
		else
		{
			time_byte = 126;
		}
		time_byte += 127;
	}

	user_data_wire->time = time_byte;

	byte flags = 0;

	switch (user_data->player_state)
	{
	case _mgs_player_state_in_menu:
		SET_FLAG(flags, _halo_state_data_in_game_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_low_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_high_bit, false);
		break;

	case _mgs_player_state_downloading:
		SET_FLAG(flags, _halo_state_data_in_game_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_low_bit, true);
		SET_FLAG(flags, _halo_state_data_menu_activity_high_bit, false);
		break;

	case _mgs_player_state_replay:
		SET_FLAG(flags, _halo_state_data_in_game_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_low_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_high_bit, true);
		break;

	case _mgs_player_state_searching_for_games:
		SET_FLAG(flags, _halo_state_data_in_game_bit, false);
		SET_FLAG(flags, _halo_state_data_menu_activity_low_bit, true);
		SET_FLAG(flags, _halo_state_data_menu_activity_high_bit, true);
		break;

	case _mgs_player_state_solo_game:
		SET_FLAG(flags, _halo_state_data_in_game_bit, true);
		SET_FLAG(flags, _halo_state_data_multiplayer_bit, false);
		break;

	case _mgs_player_state_multiplayer_game:
		SET_FLAG(flags, _halo_state_data_in_game_bit, true);
		SET_FLAG(flags, _halo_state_data_multiplayer_bit, true);
		break;
	}

	user_data_wire->flags = flags;
	user_data_wire->game_state = user_data->game_state;
	user_data_wire->party_state = user_data->party_state;
}

void online_update_player_status(
	e_controller_index controller_index,
	s_transport_secure_identifier const *session_id,
	s_halo_state_data_wire *state_data_wire,
	dword state_flags)
{
	long hr;

	if (online_connection_established())
	{
		s_transport_secure_identifier xnkid;

		match_assert(THIS_FILE, 792, state_data_wire!=NULL);

		if (session_id != NULL)
		{
			csmemcpy(&xnkid, session_id, sizeof(s_transport_secure_identifier));

			NETWORK_EVENT(_network_event_level_verbose, ("online:account: setting session id for controller #%d: %s", controller_index, transport_secure_identifier_to_string(session_id)));
		}
		else
		{
			csmemset(&xnkid, 0, sizeof(s_transport_secure_identifier));
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineNotificationSetState", 807);
		hr = XOnlineNotificationSetState(controller_index, state_flags, xnkid, sizeof(s_halo_state_data_wire), state_data_wire);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:account: XOnlineNotificationSetState succeeded for controller #%d", controller_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:account: XOnlineNotificationSetState() failed w/ error 0x%08lX for controller [#%d]", hr, controller_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:account: cannot set player notification state if we are not logged into live"));
	}
}

bool online_notification_retrieve(e_controller_index controller_index, s_online_notification *notification)
{
	bool result = false;

	match_assert(THIS_FILE, 838, notification!=NULL);

	if (!user_interface_controller_xbox_live_is_guest_account(controller_index) && online_connection_established())
	{
		_XONLINE_NOTIFICATION_EX_INFO xnotification;
		dword flags;
		long message_count;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetNotificationEx", 846);
		result = XOnlineGetNotificationEx(controller_index, &xnotification, &flags) ? true : false;
		xbox_memory_consumer_end();

		if (result)
		{
			switch (xnotification.bMessageType)
			{
			case XONLINE_MSG_TYPE_TITLE_CUSTOM:
				notification->type = _online_notification_title_specific_custom;
				break;
			case XONLINE_MSG_TYPE_FRIEND_REQUEST:
				notification->type = _online_notification_friend_invite;
				break;
			case XONLINE_MSG_TYPE_GAME_INVITE:
				notification->type = _online_notification_game_invite;
				break;
			case XONLINE_MSG_TYPE_TEAM_RECRUIT:
				notification->type = _online_notification_clan_recruit;
				break;
			case XONLINE_MSG_TYPE_COMP_REMINDER:
				notification->type = _online_notification_tournament_reminder;
				break;
			case XONLINE_MSG_TYPE_COMP_REQUEST:
				notification->type = _online_notification_tournament_game_invite;
				break;
			case XONLINE_MSG_TYPE_LIVE_MESSAGE:
				notification->type = _online_notification_system;
				break;
			default:
				notification->type = _online_notification_title_specific_custom;
				break;
			}

			notification->message_id = xnotification.dwMessageID;
			csmemset(&notification->message_summary, 0, sizeof(s_message_summary));

			notification->has_text = (xnotification.dwNotifyFlags & XONLINE_MSG_FLAG_HAS_TEXT) ? true : false;
			notification->has_voice = (xnotification.dwNotifyFlags & XONLINE_MSG_FLAG_HAS_VOICE) ? true : false;
			notification->from_alternate_title = (xnotification.dwNotifyFlags & XONLINE_MSG_FLAG_ALTERNATE_TITLE) ? true : false;
			notification->has_title_reserved_flags = (xnotification.dwNotifyFlags & XONLINE_MSG_FLAGS_TITLE_RESERVED) ? true : false;

			s_message_summary messages[k_maximum_number_of_messages];
			message_count = k_maximum_number_of_messages;

			online_received_messages_enumerate(controller_index, messages, &message_count);

			for (long index = 0; index < message_count; index++)
			{
				if (messages[index].message_id == notification->message_id)
				{
					csmemcpy(&notification->message_summary, &messages[index], sizeof(s_message_summary));
					break;
				}
			}

			if ((flags & XONLINE_NOTIFICATION_STATE_FLAG_PENDING_SYNC) != 0)
			{
				console_printf("messaging is currently synching with the servers");
			}

			if ((flags & XONLINE_NOTIFICATION_STATE_FLAG_MORE_ITEMS) != 0)
			{
				console_printf("there are more unread notifications pending");
			}

			if ((flags & XONLINE_NOTIFICATION_STATE_FLAG_OVERFLOW_ITEMS) != 0)
			{
				console_printf("notifications have been dropped & will not be reported!");
			}
		}
	}

	return result;
}

bool online_get_logged_in_player(e_controller_index controller_index, _XONLINE_USER *online_user)
{
	user_interface_controller_get_xbox_live_account(controller_index, online_user);

	return user_interface_controller_xbox_live_account_signed_in(controller_index);
}

bool online_search_for_stored_game_invite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite)
{
	match_assert(THIS_FILE, 924, stored_invite!=NULL);

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsGetAcceptedGameInvite", 926);
	long hr = XOnlineFriendsGetAcceptedGameInvite(stored_invite);
	xbox_memory_consumer_end();

	NETWORK_EVENT(_network_event_level_verbose, ("online:account: XOnlineFriendsGetAcceptedGameInvite returned 0x%08lX", hr));

	return hr >= 0;
}

bool online_get_online_user_by_gamertag(char const *gamertag, _XONLINE_USER *account)
{
	bool success = false;

	match_assert(THIS_FILE, 945, gamertag!=NULL);
	match_assert(THIS_FILE, 946, account!=NULL);

	_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS];
	long count = online_enumerate_accounts(k_any_controller, accounts);

	for (long index = 0; index < count; index++)
	{
		if (csstrnicmp(gamertag, accounts[index].szGamertag, XONLINE_GAMERTAG_SIZE) == 0)
		{
			csmemcpy(account, &accounts[index], sizeof(_XONLINE_USER));
			success = true;
			break;
		}
	}

	return success;
}

bool online_xuid_voice_banned(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 967, xuid!=NULL);

	bool result = (xuid->user_flags & XONLINE_USER_VOICE_NOT_ALLOWED) ? true : false;

	return result;
}

bool online_xuid_purchase_banned(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 975, xuid!=NULL);

	bool result = (xuid->user_flags & XONLINE_USER_PURCHASE_NOT_ALLOWED) ? true : false;

	return result;
}

bool online_xuid_nickname_banned(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 983, xuid!=NULL);

	bool result = (xuid->user_flags & XONLINE_USER_NICKNAME_NOT_ALLOWED) ? true : false;

	return result;
}

bool online_xuid_is_guest_account(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 991, xuid!=NULL);

	bool result = (xuid->user_flags & XONLINE_USER_GUEST_MASK) != 0;

	return result;
}

short online_xuid_get_guest_account_number(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 1000, xuid!=NULL);

	short result = (short)(xuid->user_flags & XONLINE_USER_GUEST_MASK);

	return result;
}

e_country_code online_xuid_get_country(s_xuid const *xuid)
{
	match_assert(THIS_FILE, 1008, xuid!=NULL);

	byte country = (byte)((xuid->user_flags & XONLINE_USER_COUNTRY_MASK) >> k_xonline_user_country_shift);
	e_country_code return_value;

	if (country >= 0 && country < k_country_code_count)
	{
		return_value = (e_country_code)country;
	}
	else
	{
		return_value = _country_code_none;
	}

	return return_value;
}

/* ---------- private code */

static void PrepareForChangeLogonUsers(void)
{
	dword service_ids[] = { XONLINE_NAT_TYPE_DETECTION_SERVICE };
	long error;
	unsigned long service_index;

	for (service_index = 0; service_index < NUMBEROF(service_ids); service_index++)
	{
		if (online_service_granted(service_ids[service_index]))
		{
			_XONLINE_SERVICE_INFO info;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGetServiceInfo", 1044);
			error = XOnlineGetServiceInfo(service_ids[service_index], &info);
			xbox_memory_consumer_end();

			if (error >= 0)
			{
				XNetUnregisterInAddr(info.serviceIP);
			}
		}
	}
}

static void connection_lost(void)
{
	bool changing_logon_users = false;
	bool account_has_message = false;

	user_interface_disconnect();
	user_interface_dispose_all_active_ui();
	user_interface_handle_online_logon_result(_online_logon_connection_lost, changing_logon_users, account_has_message);
}
