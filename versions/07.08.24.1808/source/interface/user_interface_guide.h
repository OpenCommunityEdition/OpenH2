#ifndef __USER_INTERFACE_GUIDE_H__
#define __USER_INTERFACE_GUIDE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/static_arrays.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

/* what a button of the guide does with a player of the party; the names follow the captions */
enum e_guide_party_action
{
	_guide_party_action_boot = 0,
	_guide_party_action_mute,
	_guide_party_action_bring,
	_guide_party_action_leave_and_designate,
	k_number_of_guide_party_actions
};

/* ---------- forward declarations */

enum string_id;
class c_network_session;

/* ---------- types */

typedef bool (*guide_signin_callback)(e_controller_index controller_index);
typedef bool (*guide_party_action_callback)(void);

struct s_guide_party_action
{
	bool active;
	s_xlive_player_list_button button;
	unsigned long key_code;
};

/* The name of the class is in its messages; most names of its functions and members are ours. */
class c_user_interface_guide_state_manager
{
public:
	void initialize(void);
	void update(void);
	void dispose(void);

	void show_signin(bool online_only, guide_signin_callback signin_callback);
	void clear_custom_actions(void);
	bool set_custom_action(long action_index, wchar_t const *text, unsigned long flags, long party_action);
	bool has_multiplayer_privilege(void);
	bool has_user_created_content_privilege(void);
	bool has_communications_privilege(void);
	void show_party_management(long x_button_action, long y_button_action, guide_party_action_callback unused);

	bool is_showing(void) const
	{
		return showing;
	}

	char const *get_gamertag(void) const
	{
		return gamertag;
	}

	/* the session that the user is invited to, or NULL */
	s_xlive_session_info const *get_invite_session(void) const
	{
		return invite_accepted ? &invite_session : NULL;
	}

	bool get_invited_from_game(void) const
	{
		return invited_from_game;
	}

	void clear_invite(void)
	{
		invited_from_game = false;
		invite_accepted = false;
	}

	/* set while the user is on the way to another game: then the screens do not follow the session */
	bool get_joining_game(void) const
	{
		return joining_game;
	}

	void set_joining_game(bool new_joining_game)
	{
		joining_game = new_joining_game;
	}

	void *listener;
	bool showing;
	e_xlive_signin_state signin_state;
	bool signin_state_unknown;
	bool invite_accepted;
	bool player_list_pending;
	bool leader_designation_pending;
	bool party_actions_initialized;
	s_xlive_session_info invite_session;
	bool invited_from_game;
	char gamertag[16];
	guide_signin_callback signin_callback;
	s_xlive_player_list_user players[16];
	s_guide_party_action party_actions[k_number_of_guide_party_actions];
	s_xlive_player_list_result player_list_result;
	s_xlive_overlapped player_list_overlapped;
	long custom_party_action;
	bool joining_game;
	bool custom_actions_set;

private:
	void install_title_update(void);
	bool can_leave_party(void);
	bool party_action_allowed(long party_action);
	void handle_signin_state(e_xlive_signin_state new_signin_state);
	void handle_party_action(long party_action, s_xlive_player_list_result const *result);
	void initialize_party_actions(void);
	long build_player_list(c_network_session *session, long unused);
	void show_player_list(long x_button_action, long y_button_action, guide_party_action_callback unused, string_id title, string_id description);
};

typedef c_user_interface_guide_state_manager c_user_interface_guide;

/* ---------- prototypes */

c_user_interface_guide_state_manager *user_interface_guide_get(void);
void user_interface_guide_get_string(string_id id, c_static_wchar_string<512> *text);

#endif // __USER_INTERFACE_GUIDE_H__
