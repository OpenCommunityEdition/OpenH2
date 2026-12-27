#ifndef __USER_INTERFACE_CONTROLLER_SIGN_IN_H__
#define __USER_INTERFACE_CONTROLLER_SIGN_IN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online_xbox.h"
#include "saved_games/player_profile.h"

/* ---------- forward declarations */

enum e_ui_error;
class c_screen_xbox_live_task_progress_dialog;

/* ---------- classes */

class c_controller_sign_in_setup
{
public:
	enum e_sign_in_state
	{
		_sign_in_state_none = 0,
		_sign_in_state_signing_in,
		_sign_in_state_signing_out
	};

	c_controller_sign_in_setup();

	void begin(e_controller_index controller_index);
	void set_player_profile(long player_profile_index);
	void set_player_profile_explicit(s_player_profile *profile, long player_profile_index);
	long get_player_profile();
	void set_live_account(_XONLINE_USER const *online_user);
	void get_live_account(_XONLINE_USER *online_user);
	bool verify_passcode(byte const * const passcode);
	void set_completion_callback(void (*completion_callback)(e_controller_index, bool));
	void sign_in(void (*completion_callback)(e_controller_index, bool));
	void sign_in_or_out_failed_externally();
	void sign_out(void (*completion_callback)(e_controller_index, bool));
	void sign_out_confirm(e_ui_error confirmation_error, void (*completion_callback)(e_controller_index, bool));
	void switch_profile(long player_profile_index);

private:
	void sign_out_internal();
	void sign_in_to_live_internal();
	static void sign_in_to_live_update(c_screen_xbox_live_task_progress_dialog *dialog);
	void sign_in_to_or_out_from_live_succeeded();
	void sign_in_to_live_failed();
	void sign_out_of_live_failed();
	static bool sign_out_confirmed(e_controller_index controller_index);
	static void set_dialog_sign_in_text(c_controller_sign_in_setup *setup, c_screen_xbox_live_task_progress_dialog *dialog);

	static unsigned long m_logon_last_completed_time;

	e_controller_index m_controller_index;
	long m_player_profile_index;
	s_player_profile m_player_profile;
	_XONLINE_USER m_online_user;
	byte m_passcode[XONLINE_PASSCODE_LENGTH];
	void (*m_completion_callback)(e_controller_index, bool);
	e_sign_in_state m_state;
};

#endif // __USER_INTERFACE_CONTROLLER_SIGN_IN_H__
