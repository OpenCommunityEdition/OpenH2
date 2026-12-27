/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/online_processes/login_and_qos_process.h"
#include "interface/screens/screen_error_dialog.h"
#include "networking/online/voice_xbox.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "main/game_preferences.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_controller_sign_in.cpp"

/* ---------- macros */

#ifdef _XBOX
#define ONLINE_USER_VALID(user) ((user).xuid.userid != 0 && (user).szGamertag[0] != '\0')
#else
#define ONLINE_USER_VALID(user) false
#endif

/* ---------- globals */

unsigned long c_controller_sign_in_setup::m_logon_last_completed_time;

/* ---------- public code */

c_controller_sign_in_setup::c_controller_sign_in_setup(void)
{
	m_controller_index = k_no_controller;
	m_player_profile_index = NONE;
	csmemset(&m_player_profile, 0, sizeof(m_player_profile));
	csmemset(&m_online_user, 0, sizeof(m_online_user));
	csmemset(m_passcode, 0, sizeof(m_passcode));
	m_completion_callback = NULL;
	m_state = _sign_in_state_none;
}

void c_controller_sign_in_setup::begin(e_controller_index controller_index)
{
	m_controller_index = controller_index;
	m_player_profile_index = NONE;
	csmemset(&m_player_profile, 0, sizeof(m_player_profile));
	csmemset(&m_online_user, 0, sizeof(m_online_user));
	csmemset(m_passcode, 0, sizeof(m_passcode));
	m_completion_callback = NULL;
	m_state = _sign_in_state_none;
}

void c_controller_sign_in_setup::set_player_profile(long player_profile_index)
{
	match_assert(THIS_FILE, 54, player_profile_index != NONE);
	match_assert(THIS_FILE, 55, m_state == _sign_in_state_none);

	if (player_profile_get(player_profile_index, &m_player_profile))
	{
		m_player_profile_index = player_profile_index;
	}
}

void c_controller_sign_in_setup::set_player_profile_explicit(s_player_profile *profile, long player_profile_index)
{
	match_assert(THIS_FILE, 69, profile);
	match_assert(THIS_FILE, 70, player_profile_index != NONE);
	match_assert(THIS_FILE, 71, m_state == _sign_in_state_none);

	csmemcpy(&m_player_profile, profile, sizeof(m_player_profile));
	m_player_profile_index = player_profile_index;
}

long c_controller_sign_in_setup::get_player_profile(void)
{
	return m_player_profile_index;
}

void c_controller_sign_in_setup::set_live_account(_XONLINE_USER const *online_user)
{
	match_assert(THIS_FILE, 90, online_user);
	match_assert(THIS_FILE, 91, m_state == _sign_in_state_none);

	csmemcpy(&m_online_user, online_user, sizeof(m_online_user));
}

void c_controller_sign_in_setup::get_live_account(_XONLINE_USER *online_user)
{
	match_assert(THIS_FILE, 101, online_user);

	/* only copies the size of the pointer */
	csmemcpy(online_user, &m_online_user, sizeof(online_user));
}

bool c_controller_sign_in_setup::verify_passcode(byte const passcode[XONLINE_PASSCODE_LENGTH])
{
#ifdef _XBOX
	match_assert(THIS_FILE, 114, m_state == _sign_in_state_none);

	return csmemcmp(m_online_user.passcode, passcode, XONLINE_PASSCODE_LENGTH) == 0;
#else
	return false;
#endif
}

void c_controller_sign_in_setup::set_completion_callback(void (*completion_callback)(e_controller_index, bool))
{
	m_completion_callback = completion_callback;
}

void c_controller_sign_in_setup::sign_in(void (*completion_callback)(e_controller_index, bool))
{
	match_assert(THIS_FILE, 132, m_state == _sign_in_state_none);
	match_assert(THIS_FILE, 133, m_player_profile_index != NONE);

	if (m_player_profile_index != NONE)
	{
		if (online_user_is_valid(&m_online_user))
		{
			m_state = _sign_in_state_signing_in;
			m_completion_callback = completion_callback;
			sign_in_to_live_internal();
		}
		else
		{
			char empty_gamertag[XONLINE_GAMERTAG_SIZE] = "";

			m_state = _sign_in_state_none;
			user_interface_controller_set_player_profile(m_controller_index, &m_player_profile, m_player_profile_index);
			global_preferences_set_last_used_player_profile(m_controller_index, m_player_profile.name);
			user_interface_controller_set_last_used_gamertag(m_controller_index, empty_gamertag);

			if (completion_callback != NULL)
			{
				completion_callback(m_controller_index, true);
			}
		}
	}
	else if (completion_callback != NULL)
	{
		completion_callback(m_controller_index, false);
	}
}

void c_controller_sign_in_setup::sign_out(void (*completion_callback)(e_controller_index, bool))
{
	set_completion_callback(completion_callback);
	sign_out_internal();
}

void c_controller_sign_in_setup::sign_out_confirm(e_ui_error confirmation_error, void (*completion_callback)(e_controller_index, bool))
{
	set_completion_callback(completion_callback);
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		(short)FLAG(m_controller_index),
		sign_out_confirmed,
		confirmation_error);
}

void c_controller_sign_in_setup::switch_profile(long player_profile_index)
{
	match_assert(THIS_FILE, 203, m_state == _sign_in_state_none);
	match_assert(THIS_FILE, 204, player_profile_index != NONE);

	if (player_profile_get(player_profile_index, &m_player_profile))
	{
		c_static_string<XONLINE_GAMERTAG_SIZE> gamertag;

		m_player_profile_index = player_profile_index;

#ifdef _XBOX
		if (online_user_is_valid(&m_online_user))
		{
			gamertag.set(m_online_user.szGamertag);
		}
#endif

		user_interface_controller_set_player_profile(m_controller_index, &m_player_profile, m_player_profile_index);
		global_preferences_set_last_used_player_profile(m_controller_index, m_player_profile.name);
		user_interface_controller_set_last_used_gamertag(m_controller_index, gamertag.get_string());
	}
}

void c_controller_sign_in_setup::sign_out_internal(void)
{
	if (user_interface_controller_xbox_live_account_signed_in(m_controller_index))
	{
		match_assert(THIS_FILE, 234, m_state == _sign_in_state_none);

		if (!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error))
		{
			m_state = _sign_in_state_signing_out;

			if (online_connection_established() && user_interface_controller_get_signed_in_controller_count() <= 1)
			{
				user_interface_controller_sign_out_all();

				if (m_completion_callback != NULL)
				{
					m_completion_callback(m_controller_index, true);
				}
			}
			else
			{
				user_interface_controller_clear_profile(m_controller_index);
				user_interface_controller_xbox_live_account_set_signed_in(m_controller_index, false);
				voice_dispose_voice_engine();
				online_mutelist_dispose(m_controller_index);

				long task_index = online_logout_one_controller(m_controller_index);

				if (task_index != NONE)
				{
					login_and_qos_process_reset();
					user_interface_display_task_progress_dialog(
						task_index,
						m_controller_index,
						sign_in_to_live_update,
						NULL,
						this);
				}
				else
				{
					error(_error_silent, "failed to initiate live sign-out");
				}
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 288, m_state == _sign_in_state_none);

		user_interface_controller_reset(m_controller_index);
		m_state = _sign_in_state_none;

		if (m_completion_callback != NULL)
		{
			m_completion_callback(m_controller_index, true);
		}
	}
}

void c_controller_sign_in_setup::sign_in_to_live_internal(void)
{
	match_assert(THIS_FILE, 308, m_state == _sign_in_state_signing_in);

	if (!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error))
	{
		voice_dispose_voice_engine();

		long task_index = online_logon_one_controller(m_controller_index, &m_online_user);

		if (task_index != NONE)
		{
			login_and_qos_process_reset();
			user_interface_display_task_progress_dialog(
				task_index,
				m_controller_index,
				sign_in_to_live_update,
				NULL,
				this);
		}
		else
		{
			sign_in_to_live_failed();
		}
	}
}

void c_controller_sign_in_setup::sign_in_to_live_update(c_screen_xbox_live_task_progress_dialog *dialog)
{
	match_assert(THIS_FILE, 342, dialog);
	match_assert(THIS_FILE, 343, dialog->get_data());

	long task = dialog->get_task_index();
	c_controller_sign_in_setup *setup = (c_controller_sign_in_setup *)dialog->get_data();

	set_dialog_sign_in_text(setup, dialog);

	if (task != NONE && online_task_try_and_get(task) != NULL)
	{
		bool completed_successfully = false;
		bool done = login_and_qos_process_update_function(task, &completed_successfully);

		if (!done || completed_successfully)
		{
			bool is_logon = online_task_get_type(task) == _online_task_logon;
			e_online_logon_result logon_result = online_get_logon_task_result(task);
			_XONLINE_USER players[k_number_of_controllers];

			online_get_logged_on_users(players);

#ifdef _XBOX
			if (logon_result == _online_logon_connection_established &&
				ONLINE_USER_VALID(players[setup->m_controller_index]) &&
				players[setup->m_controller_index].hr >= 0)
			{
				if (is_logon)
				{
					dialog->set_task(NONE);
				}

				dialog->close_dialog();
				setup->sign_in_to_or_out_from_live_succeeded();
			}
			else
#endif
			{
				if (setup->m_state == _sign_in_state_signing_in)
				{
					setup->sign_in_to_live_failed();
				}
				else
				{
					setup->sign_out_of_live_failed();
				}

				if (is_logon)
				{
					dialog->set_task(NONE);
				}

				dialog->close_dialog();
			}

			m_logon_last_completed_time = user_interface_milliseconds();
		}
	}
	else
	{
		dialog->close_dialog();
	}
}

void c_controller_sign_in_setup::sign_in_to_or_out_from_live_succeeded(void)
{
	_XONLINE_USER players[k_number_of_controllers];

	online_get_logged_on_users(players);

	if (m_state == _sign_in_state_signing_in)
	{
		match_assert(THIS_FILE, 425, ONLINE_USER_VALID(players[m_controller_index]));

		m_state = _sign_in_state_none;
		user_interface_controller_xbox_live_account_set_signed_in(m_controller_index, true);
		user_interface_controller_set_player_profile(m_controller_index, &m_player_profile, m_player_profile_index);
		global_preferences_set_last_used_player_profile(m_controller_index, m_player_profile.name);
		user_interface_controller_set_xbox_live_account(m_controller_index, &m_online_user);
#ifdef _XBOX
		user_interface_controller_set_last_used_gamertag(m_controller_index, m_online_user.szGamertag);
#endif
		user_interface_controller_initiate_search_for_clan(m_controller_index);

		if (online_get_recommended_message_available())
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_game_error,
				_ui_error_warning_xblive_recommended_messages_available,
				_console_window,
				FLAG(m_controller_index),
				xbox_live_logon_success_account_has_message,
				NULL,
				NULL);
			online_set_recommended_message_available(false);
		}
	}
	else if (m_state == _sign_in_state_signing_out)
	{
		match_assert(THIS_FILE, 463, !ONLINE_USER_VALID(players[m_controller_index]));

		m_state = _sign_in_state_none;
		user_interface_controller_reset_all_guests_of_controller(m_controller_index);
		user_interface_controller_reset(m_controller_index);
	}

	if (m_completion_callback != NULL)
	{
		m_completion_callback(m_controller_index, false);
	}
}

void c_controller_sign_in_setup::sign_in_to_live_failed(void)
{
	voice_initialize_voice_engine();
	m_state = _sign_in_state_none;

	if (m_completion_callback != NULL)
	{
		m_completion_callback(m_controller_index, false);
	}
}

void c_controller_sign_in_setup::sign_out_of_live_failed(void)
{
	user_interface_controller_reset_all_guests_of_controller(m_controller_index);
	user_interface_controller_reset(m_controller_index);
	voice_initialize_voice_engine();
	m_state = _sign_in_state_none;

	if (m_completion_callback != NULL)
	{
		m_completion_callback(m_controller_index, false);
	}
}

void c_controller_sign_in_setup::sign_in_or_out_failed_externally(void)
{
	if (m_state == _sign_in_state_signing_in)
	{
		sign_in_to_live_failed();
	}
	else if (m_state == _sign_in_state_signing_out)
	{
		sign_out_of_live_failed();
	}
}

bool c_controller_sign_in_setup::sign_out_confirmed(e_controller_index controller_index)
{
	c_controller_sign_in_setup *setup = user_interface_controller_get_sign_in_setup(controller_index);

	setup->sign_out_internal();

	return true;
}

void c_controller_sign_in_setup::set_dialog_sign_in_text(
	c_controller_sign_in_setup *setup,
	c_screen_xbox_live_task_progress_dialog *dialog)
{
	if (setup->m_state == _sign_in_state_signing_in)
	{
		dialog->set_header_text_from_local_string_id_list(
			c_screen_xbox_live_task_progress_dialog::_local_string_id_section_sign_in,
			c_screen_xbox_live_task_progress_dialog::_local_string_section_message_signing_in_header);
		dialog->set_message_text_from_local_string_id_list(
			c_screen_xbox_live_task_progress_dialog::_local_string_id_section_sign_in,
			c_screen_xbox_live_task_progress_dialog::_local_string_section_message_signing_in_body);
	}
	else
	{
		dialog->set_header_text_from_local_string_id_list(
			c_screen_xbox_live_task_progress_dialog::_local_string_id_section_sign_in,
			c_screen_xbox_live_task_progress_dialog::_local_string_section_message_signing_out_header);
		dialog->set_message_text_from_local_string_id_list(
			c_screen_xbox_live_task_progress_dialog::_local_string_id_section_sign_in,
			c_screen_xbox_live_task_progress_dialog::_local_string_section_message_signing_out_body);
	}
}
