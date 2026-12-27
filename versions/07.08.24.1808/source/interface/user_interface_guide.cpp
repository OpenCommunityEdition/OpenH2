/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "achievements/achievement_manager.h"
#include "game/game_time.h"
#include "ime/ime_interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "main/main.h"
#include "main/main_game.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/online/online_task_xbox.h"
#include "networking/panorama/panorama_achievements.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/panorama/panorama_user_history.h"
#include "networking/panorama/panorama_user_profile.h"
#include "networking/session/network_session.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

#include <shellapi.h>
#include <stdio.h>

/* ---------- prototypes */

class c_panorama_friends *user_interface_friends_get(void); /* user_interface_controller.cpp */
class c_panorama_user_profile *user_interface_user_profile_get(void);

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_guide.cpp"

enum
{
	k_guide_x_button_key_code = 0x5802,
	k_guide_y_button_key_code = 0x5803,
	k_guide_notification_areas = 0xb
};

/* the notifications that the guide listens to */
enum
{
	_guide_notification_ui = 0x9,
	_guide_notification_signin_changed = 0xa,
	_guide_notification_profile_setting_changed = 0xe,
	_guide_notification_unknown15 = 0x15, /* these two: an update is there */
	_guide_notification_unknown16 = 0x16,
	_guide_notification_invite_accepted = 0x2000002,
	_guide_notification_custom_action_pressed = 0x6000003
};

/* ---------- globals */

/* the names of these texts are ours */
static wchar_t const *g_update_command_line_end = L"\"";
static wchar_t const *g_update_command_line_command = L" -cmd:";
static wchar_t const *g_update_command_line_begin = L"/c:\"update_internal.exe -pid:";
static wchar_t const *g_update_file_name = L"update.exe";
static wchar_t const *g_restart_argument = L" -restart_from_update";
static wchar_t const *g_startup_file_name = L"startup.exe ";

/* ---------- private code */

static wchar_t *copy_command_line(bool replace_quotes)
{
	char const *command_line = shell_get_command_line();
	long length = strlen(command_line);
	char const *source = command_line;
	char *copy = NULL;
	wchar_t *wide_copy = NULL;
	size_t converted_count;
	bool success = true;

	if (replace_quotes)
	{
		copy = new char[length + 1];
		success = copy != NULL;
		if (success)
		{
			strcpy_s(copy, length + 1, command_line);

			char const *end = copy + length + 1;
			for (char *character = copy; *character != '\0' && character < end; character++)
			{
				if (*character == '"')
				{
					*character = '|';
				}
			}
			source = copy;
		}
	}

	if (success)
	{
		wide_copy = new wchar_t[length + 1];
		success = wide_copy != NULL;
	}
	success = success && mbstowcs_s(&converted_count, wide_copy, length + 1, source, length) == 0;

	delete[] copy;

	if (!success)
	{
		delete[] wide_copy;
		wide_copy = NULL;
	}

	return wide_copy;
}

/* ---------- public code */

void c_user_interface_guide_state_manager::initialize(void)
{
	listener = NULL;
	showing = false;
	signin_state = _xlive_signin_state_not_signed_in;
	player_list_pending = false;
	leader_designation_pending = false;
	csmemset(&invite_session, 0, sizeof(invite_session));
	invited_from_game = false;
	invite_accepted = false;
	custom_party_action = NONE;
	joining_game = false;
	gamertag[0] = '\0';
	signin_callback = NULL;
	signin_state_unknown = true;
	csmemset(&player_list_overlapped, 0, sizeof(player_list_overlapped));

	if (global_panorama_initialized)
	{
		listener = XNotifyCreateListener(k_guide_notification_areas);
		if (listener == NULL)
		{
			NETWORK_EVENT(_network_event_level_error, ("c_user_interface_guide_state_manager::initialize: failed to create Live listener object"));
		}
	}

	party_actions_initialized = false;
	if (user_interface_shared_tag_globals_try_and_get() != NULL)
	{
		initialize_party_actions();
	}

	for (long i = 0; i < k_number_of_guide_party_actions; i++)
	{
		party_actions[i].active = false;
		party_actions[i].key_code = 0;
	}
}

void c_user_interface_guide_state_manager::handle_signin_state(e_xlive_signin_state new_signin_state)
{
	e_xlive_signin_state old_signin_state = signin_state;

	switch (new_signin_state)
	{
	case _xlive_signin_state_signed_in_to_live:
		{
			signin_state = _xlive_signin_state_signed_in_to_live;

			unsigned long status = XUserGetName(0, gamertag, sizeof(gamertag));
			if (status != 0)
			{
				error(_error_silent, "XUserGetName status: %d", status);
				match_assert(THIS_FILE, 171, 0);
				gamertag[0] = '\0';
			}

			panorama_presence_set(0);
			user_interface_friends_get()->cancel();
			user_interface_controller_get_achievements()->clear();
			user_interface_friends_get()->start_enumeration();
			user_interface_favorites_get()->start_download();
			user_interface_controller_get_achievements()->cancel();
			user_interface_controller_get_achievements()->start_enumeration();
			user_interface_user_profile_get()->start_download();

			if (user_interface_controller_is_player_profile_valid(_controller0))
			{
				_XONLINE_USER account;
				if (online_get_controller_xuid(_controller0, &account.xuid))
				{
					user_interface_controller_set_xbox_live_account(_controller0, &account);
					user_interface_controller_xbox_live_account_set_signed_in(_controller0, true);
				}
			}
		}
		break;

	case _xlive_signin_state_signed_in_locally:
		signin_state = _xlive_signin_state_signed_in_locally;
		if (old_signin_state == _xlive_signin_state_signed_in_to_live)
		{
			gamertag[0] = '\0';
			user_interface_controller_switch_to_offline(_controller0);
			user_interface_controller_update_network_properties(_controller0);
			user_interface_friends_get()->cancel();
			user_interface_controller_get_achievements()->clear();
		}
		if (user_interface_get_bungie_news_active())
		{
			network_life_cycle_end();
			user_interface_dispose_all_active_ui_except_gameshell_and_game_error();
			main_menu_launch();
		}
		break;

	default:
		signin_state = _xlive_signin_state_not_signed_in;
		gamertag[0] = '\0';
		user_interface_controller_sign_out_all();
		user_interface_friends_get()->cancel();
		user_interface_controller_get_achievements()->clear();
		if (old_signin_state != _xlive_signin_state_not_signed_in)
		{
			network_life_cycle_end();
			main_menu_launch();
		}
		break;
	}

	user_interface_controller_get_user_history()->signin_state_changed(signin_state);
	achievement_manager::get()->handle_live_signin_notification(signin_state == _xlive_signin_state_signed_in_to_live);
}

void c_user_interface_guide_state_manager::install_title_update(void)
{
	s_xlive_update_information information;

	csmemset(&information, 0, sizeof(information));
	information.size = sizeof(information);

	bool success = XLiveGetUpdateInformation(&information) >= 0;
	if (success)
	{
		wchar_t directory[260];

		if (information.system_update)
		{
			/* the game starts again after the update of the Live client */
			long startup_length = wcslen(g_startup_file_name);
			long restart_length = wcslen(g_restart_argument);
			wchar_t *relaunch_command_line = NULL;
			long command_line_length = strlen(shell_get_command_line());
			unsigned long directory_length = GetCurrentDirectoryW(NUMBEROF(directory), directory);
			long size;

			success = directory_length != 0;
			if (success)
			{
				size = directory_length + command_line_length + restart_length + startup_length + 2;
				relaunch_command_line = new wchar_t[size];
				success = relaunch_command_line != NULL;
			}
			success = success && wcscpy_s(relaunch_command_line, size, directory) == 0;
			if (success && directory_length > 0 && directory[directory_length - 1] != L'\\')
			{
				success = wcscat_s(relaunch_command_line, size, L"\\") == 0;
			}
			success = success && wcscat_s(relaunch_command_line, size, g_startup_file_name) == 0;
			if (success)
			{
				wchar_t *command_line = copy_command_line(false);

				success = command_line != NULL && wcscat_s(relaunch_command_line, size, command_line) == 0;
				delete[] command_line;
			}
			success = success && wcscat_s(relaunch_command_line, size, g_restart_argument) == 0;
			success = success && XLiveUpdateSystem(relaunch_command_line) >= 0;

			delete[] relaunch_command_line;
		}
		else
		{
			wchar_t *file_name = NULL;
			wchar_t *parameters = NULL;
			wchar_t *command_line = copy_command_line(true);
			success = command_line != NULL;
			unsigned long path_length = wcslen(information.update_path);
			long update_length = wcslen(g_update_file_name);
			long begin_length = wcslen(g_update_command_line_begin);
			long command_length = wcslen(g_update_command_line_command);
			long command_line_length = success ? wcslen(command_line) : 0;
			long end_length = wcslen(g_update_command_line_end);
			long file_name_size = update_length + path_length + 2;
			/* 10 for the number of the process */
			long parameters_size = end_length + command_line_length + command_length + begin_length + 10 + 1;

			if (success)
			{
				file_name = new wchar_t[file_name_size];
				parameters = new wchar_t[parameters_size];
				success = file_name != NULL && parameters != NULL;
			}
			success = success && wcscpy_s(file_name, file_name_size, information.update_path) == 0;
			if (success && path_length != 0 && information.update_path[path_length - 1] != L'\\')
			{
				success = wcscat_s(file_name, file_name_size, L"\\") == 0;
			}
			success = success && wcscat_s(file_name, file_name_size, g_update_file_name) == 0;
			success = success && wcscpy_s(parameters, parameters_size, g_update_command_line_begin) == 0;
			if (success)
			{
				swprintf_s(parameters + wcslen(parameters), 10, L"%u", GetCurrentProcessId());
			}
			success = success && wcscat_s(parameters, parameters_size, g_update_command_line_command) == 0;
			success = success && wcscat_s(parameters, parameters_size, command_line) == 0;
			success = success && wcscat_s(parameters, parameters_size, g_update_command_line_end) == 0;
			success = success && GetCurrentDirectoryW(NUMBEROF(directory), directory) != 0;

			long result = (long)ShellExecuteW(NULL, NULL, file_name, parameters, directory, SW_SHOWNORMAL);
			success = success && result > 32;

			delete[] command_line;
			delete[] file_name;
			delete[] parameters;
		}
	}

	if (success)
	{
		main_exit_game();
	}
}

void c_user_interface_guide_state_manager::show_signin(bool online_only, guide_signin_callback new_signin_callback)
{
	match_vassert(THIS_FILE, 445, new_signin_callback != NULL, "signin_callback!=NULL");
	signin_callback = new_signin_callback;

	if (online_only)
	{
		XShowSigninUI(1, 2);
	}
	else
	{
		XShowSigninUI(1, 0);
	}
}

void c_user_interface_guide_state_manager::clear_custom_actions(void)
{
	if (custom_actions_set)
	{
		XCustomSetAction(0, NULL, 0);
		XCustomSetAction(1, NULL, 0);
		XCustomSetAction(2, NULL, 0);
		custom_party_action = NONE;
		custom_actions_set = false;
	}
}

bool c_user_interface_guide_state_manager::set_custom_action(long action_index, wchar_t const *text, unsigned long flags, long party_action)
{
	XCustomSetAction(action_index, text, flags);
	custom_party_action = party_action;
	custom_actions_set = true;

	return true;
}

bool c_user_interface_guide_state_manager::has_multiplayer_privilege(void)
{
	int result = false;

	if (XUserCheckPrivilege(0, _xlive_privilege_multiplayer_sessions, &result) != 0)
	{
		result = false;
	}

	return result != 0;
}

bool c_user_interface_guide_state_manager::can_leave_party(void)
{
	e_session_game_mode game_mode = user_interface_get_session_game_mode();

	bool can_leave = game_mode != _session_game_mode_postgame;
	can_leave |= custom_party_action == _guide_party_action_leave_and_designate;

	return can_leave;
}

bool c_user_interface_guide_state_manager::party_action_allowed(long party_action)
{
	bool allowed = true;

	if (party_action == _guide_party_action_boot)
	{
		allowed = user_interface_squad_is_booting_allowed();
	}

	return allowed;
}

bool c_user_interface_guide_state_manager::has_user_created_content_privilege(void)
{
	int result = false;

	if (signin_state != _xlive_signin_state_signed_in_to_live)
	{
		result = true;
	}
	else if (XUserCheckPrivilege(0, _xlive_privilege_user_created_content, &result) != 0)
	{
		result = false;
	}

	return result != 0;
}

bool c_user_interface_guide_state_manager::has_communications_privilege(void)
{
	int result = false;

	if (signin_state != _xlive_signin_state_signed_in_to_live)
	{
		result = true;
	}
	else if (XUserCheckPrivilege(0, _xlive_privilege_communications, &result) != 0)
	{
		result = false;
	}

	return result != 0;
}

long c_user_interface_guide_state_manager::build_player_list(c_network_session *session, long unused)
{
	s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
	csmemset(players, 0, sizeof(players));

	if (membership == NULL)
	{
		return 0;
	}

	long player_count = membership->player_count;
	long current_player = 0;
	c_static_wchar_string<512> muted_text;
	c_static_wchar_string<512> not_muted_text;
	user_interface_guide_get_string(_string_id_is_muted, &muted_text);
	user_interface_guide_get_string(_string_id_not_muted, &not_muted_text);

	for (long i = 0; i < k_network_maximum_players_per_session; i++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 569, &membership->player_valid_flags), i))
		{
			dword mute_mask;

			players[current_player].xuid = *(t_xuid const *)&membership->players[i].player_identifier;
			match_vassert(THIS_FILE, 575,
				network_session_interface_get_local_user_properties(0, NULL, NULL, NULL, &mute_mask),
				"network_session_interface_get_local_user_properties failed");
			wcscpy_s(
				players[current_player].custom_text,
				NUMBEROF(players[current_player].custom_text) - 1,
				TEST_BIT(mute_mask, i) ? muted_text.get_string() : not_muted_text.get_string());
			current_player++;
		}
	}

	match_assert(THIS_FILE, 585, current_player == player_count);

	return player_count;
}

void c_user_interface_guide_state_manager::handle_party_action(long party_action, s_xlive_player_list_result const *result)
{
	long player_index = user_interface_squad_get_player_index((s_player_identifier const *)&result->selected_xuid);

	switch (party_action)
	{
	case _guide_party_action_boot:
		user_interface_squad_boot_player(player_index);
		break;

	case _guide_party_action_mute:
		{
			e_controller_index controller_index;
			s_player_configuration player_data;
			dword voice_settings;
			dword text_chat;

			match_vassert(THIS_FILE, 609,
				network_session_interface_get_local_user_properties(0, &controller_index, &player_data, &voice_settings, &text_chat),
				"network_session_interface_get_local_user_properties failed");
			SET_FLAG(text_chat, player_index, !TEST_BIT(text_chat, player_index));
			SET_FLAG(voice_settings, player_index, !TEST_BIT(voice_settings, player_index));
			network_session_interface_set_local_user_properties(0, controller_index, &player_data, voice_settings, text_chat);
		}
		break;

	case _guide_party_action_bring:
		if (!user_interface_squad_is_leader())
		{
			user_interface_leave_squad(true);
		}
		if (can_leave_party())
		{
			user_interface_join_online_friend_squad((s_xsession_info const *)&invite_session, _controller0, invited_from_game);
		}
		invited_from_game = false;
		invite_accepted = false;
		leader_designation_pending = false;
		break;

	case _guide_party_action_leave_and_designate:
		user_interface_squad_delegate_leadership(player_index);
		user_interface_leave_squad(true);
		if (can_leave_party())
		{
			user_interface_join_online_friend_squad((s_xsession_info const *)&invite_session, _controller0, invited_from_game);
		}
		invited_from_game = false;
		invite_accepted = false;
		leader_designation_pending = false;
		break;
	}
}

void c_user_interface_guide_state_manager::dispose(void)
{
	if (listener != NULL)
	{
		XCloseHandle(listener);
		listener = NULL;
	}

	party_actions_initialized = false;
}

void c_user_interface_guide_state_manager::update(void)
{
	if (listener != NULL)
	{
		if (signin_state_unknown)
		{
			handle_signin_state(XUserGetSigninState(0));
			signin_state_unknown = false;
		}

		if (player_list_pending && !xlive_overlapped_is_pending(&player_list_overlapped))
		{
			unsigned long result = 0;
			XGetOverlappedResult(&player_list_overlapped, &result, false);

			for (long i = 0; i < k_number_of_guide_party_actions; i++)
			{
				if (party_actions[i].active && party_actions[i].key_code == player_list_result.key_code)
				{
					player_list_pending = false;
					handle_party_action(i, &player_list_result);
					party_actions[i].active = false;
				}
			}
			csmemset(&player_list_overlapped, 0, sizeof(player_list_overlapped));
		}

		unsigned long notification = 0;
		unsigned long param = 0;
		bool showing_changed = false;

		if (XNotifyGetNext(listener, 0, &notification, &param))
		{
			switch (notification)
			{
			case _guide_notification_ui:
				{
					bool old_showing = showing;
					showing = param != 0;
					showing_changed = showing != old_showing;
					if (showing_changed && !showing && c_ime_interface::get()->is_composing())
					{
						c_ime_interface::get()->disable();
						c_ime_interface::get()->enable();
					}
				}
				break;

			case _guide_notification_signin_changed:
				handle_signin_state(XUserGetSigninState(0));
				break;

			case _guide_notification_profile_setting_changed:
				user_interface_user_profile_get()->start_download();
				break;

			case _guide_notification_unknown15:
			case _guide_notification_unknown16:
				install_title_update();
				break;

			case _guide_notification_invite_accepted:
				{
					s_xlive_invite_info invite_info;

					match_assert(THIS_FILE, 772, param == 0);
					csmemset(&invite_info, 0, sizeof(invite_info));
					unsigned long result = XInviteGetAcceptedInfo(param, &invite_info);
					if (result != 0)
					{
						NETWORK_EVENT(_network_event_level_error, ("c_user_interface_guide_state_manager::update: XInviteGetAcceptedInfo failed (%d)", result));
					}
					else
					{
						achievement_manager::get()->start_level_chosen(false);
						invite_session = invite_info.session_info;
						invited_from_game = invite_info.from_game_invite != 0;
						invite_accepted = true;
					}
				}
				break;

			case _guide_notification_custom_action_pressed:
				{
					unsigned long user_index = param & 0xffff;
					unsigned long action_index = param >> 16;
					t_xuid xuid;

					if (XCustomGetLastActionPress(&user_index, &action_index, &xuid))
					{
						switch (custom_party_action)
						{
						case _guide_party_action_boot:
							user_interface_squad_boot_player(user_interface_squad_get_player_index((s_player_identifier const *)&xuid));
							break;

						case _guide_party_action_leave_and_designate:
							if (can_leave_party())
							{
								user_interface_squad_delegate_leadership(user_interface_squad_get_player_index((s_player_identifier const *)&xuid));
								user_interface_leave_squad(true);
								if (user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_screen, _console_window, _screen_postgame_statistics))
								{
									main_menu_launch();
									joining_game = true;
								}
								user_interface_join_online_friend_squad((s_xsession_info const *)&invite_session, _controller0, invited_from_game);
							}
							invited_from_game = false;
							invite_accepted = false;
							break;
						}
					}
				}
				break;
			}
		}

		scenario *scenario = global_scenario_try_and_get();
		short scenario_type = scenario != NULL ? scenario->type : NONE;

		if (showing_changed)
		{
			if (signin_callback != NULL && !showing)
			{
				signin_callback(_controller0);
				signin_callback = NULL;
			}

			if (scenario_type == _scenario_type_solo)
			{
				if (showing)
				{
					game_time_set_paused(true);
					sound_pause(_sound_pause_state_pausing);
				}
				else if (!user_interface_active_any_channel_any_window())
				{
					game_time_set_paused(false);
					sound_pause(_sound_pause_state_resuming);
				}
			}
		}

		if (invite_accepted && notification == _guide_notification_invite_accepted && !leader_designation_pending)
		{
			bool join = true;

			switch (scenario_type)
			{
			case _scenario_type_solo:
				main_save_and_exit_campaign();
				break;

			case _scenario_type_main_menu:
				if (user_interface_get_edit_player_profile() != NULL)
				{
					user_interface_save_edit_player_profile_nonblocking();
				}
				/* fall through */

			case _scenario_type_multiplayer:
				if (signin_state != _xlive_signin_state_not_signed_in)
				{
					long player_count = 0;

					network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, &player_count, NULL, NULL);
					if (user_interface_squad_is_leader() && user_interface_squad_session_class_is_xbox_live() && player_count > 1)
					{
						leader_designation_pending = true;
						join = false;
					}
					else if (can_leave_party())
					{
						user_interface_leave_squad(true);
					}
				}
				break;
			}

			if (join)
			{
				user_interface_join_online_friend_squad((s_xsession_info const *)&invite_session, _controller0, invited_from_game);
				invited_from_game = false;
				invite_accepted = false;
			}
		}

		if (!showing)
		{
			clear_custom_actions();
		}

		if (!showing && leader_designation_pending)
		{
			c_static_wchar_string<512> text;

			user_interface_guide_get_string(_string_id_guide_party_management_leave_and_designate_button_caption, &text);
			set_custom_action(0, text.get_string(), 1, _guide_party_action_leave_and_designate);
			show_player_list(
				_guide_party_action_bring,
				NONE,
				0,
				_string_id_guide_party_management_leaving_game_title,
				_string_id_guide_party_management_leaving_game_description);
			leader_designation_pending = false;
		}
	}
}

void c_user_interface_guide_state_manager::show_party_management(long x_button_action, long y_button_action, guide_party_action_callback unused)
{
	show_player_list(
		x_button_action,
		y_button_action,
		unused,
		_string_id_guide_party_management_title,
		_string_id_guide_party_management_description);
}

void c_user_interface_guide_state_manager::initialize_party_actions(void)
{
	c_static_wchar_string<512> text;

	user_interface_guide_get_string(_string_id_guide_party_management_boot_button_caption, &text);
	party_actions[_guide_party_action_boot].button.type = 6;
	wcsncpy_s(party_actions[_guide_party_action_boot].button.custom_text, text.get_string(), _TRUNCATE);

	user_interface_guide_get_string(_string_id_guide_party_management_mute_button_caption, &text);
	party_actions[_guide_party_action_mute].button.type = 6;
	wcsncpy_s(party_actions[_guide_party_action_mute].button.custom_text, text.get_string(), _TRUNCATE);

	user_interface_guide_get_string(_string_id_guide_party_management_bring_button_caption, &text);
	party_actions[_guide_party_action_bring].button.type = 5;
	wcsncpy_s(party_actions[_guide_party_action_bring].button.custom_text, text.get_string(), _TRUNCATE);

	user_interface_guide_get_string(_string_id_guide_party_management_leave_and_designate_button_caption, &text);
	party_actions[_guide_party_action_leave_and_designate].button.type = 6;
	wcsncpy_s(party_actions[_guide_party_action_leave_and_designate].button.custom_text, text.get_string(), _TRUNCATE);

	party_actions_initialized = true;
}

void c_user_interface_guide_state_manager::show_player_list(long x_button_action, long y_button_action, guide_party_action_callback unused, string_id title, string_id description)
{
	c_network_session *session = NULL;
	network_life_cycle_in_session(&session);

	for (long i = 0; i < k_number_of_guide_party_actions; i++)
	{
		party_actions[i].active = false;
	}

	if (xlive_overlapped_is_pending(&player_list_overlapped))
	{
		XCancelOverlapped(&player_list_overlapped);
	}
	csmemset(&player_list_result, 0, sizeof(player_list_result));

	if (session != NULL && session->session_class() == _network_session_class_xbox_live)
	{
		long player_count = build_player_list(session, 1);
		if (player_count > 0)
		{
			s_xlive_player_list_button *x_button = NULL;
			s_xlive_player_list_button *y_button = NULL;

			if (!party_actions_initialized)
			{
				initialize_party_actions();
			}

			if (x_button_action != NONE && party_action_allowed(x_button_action))
			{
				x_button = &party_actions[x_button_action].button;
				party_actions[x_button_action].active = true;
				party_actions[x_button_action].key_code = k_guide_x_button_key_code;
			}

			if (y_button_action != NONE && party_action_allowed(y_button_action))
			{
				y_button = &party_actions[y_button_action].button;
				party_actions[y_button_action].active = true;
				party_actions[y_button_action].key_code = k_guide_y_button_key_code;
			}

			c_static_wchar_string<512> title_text;
			c_static_wchar_string<512> description_text;
			user_interface_guide_get_string(title, &title_text);
			user_interface_guide_get_string(description, &description_text);

			GetLastError();
			if (XShowCustomPlayerListUI(
				0,
				1,
				title_text.get_string(),
				description_text.get_string(),
				NULL,
				0,
				players,
				player_count,
				x_button,
				y_button,
				&player_list_result,
				&player_list_overlapped) != k_xlive_error_io_pending)
			{
				error(_error_silent, "Failed to bring up guide in player list mode");
				for (long i = 0; i < k_number_of_guide_party_actions; i++)
				{
					party_actions[i].active = false;
				}
			}
			else
			{
				player_list_pending = true;
			}
		}
	}
}

void user_interface_guide_get_string(string_id id, c_static_wchar_string<512> *text)
{
	match_assert(THIS_FILE, 988, text);

	s_user_interface_shared_globals const *ui_shared_globals = user_interface_shared_tag_globals_try_and_get();
	if (ui_shared_globals != NULL)
	{
		string_list_get_normal_string(ui_shared_globals->global_text_strings.index, id, text);
	}
	else
	{
		text->set(L"Default");
	}
}
