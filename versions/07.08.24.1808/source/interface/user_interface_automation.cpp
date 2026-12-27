/*
USER_INTERFACE_AUTOMATION.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_automation.cpp"

enum
{
	k_automation_network_session_name_length = 32,
	k_automation_event_interval_milliseconds = 1000
};

/* ---------- types */

struct s_automation_controller_settings
{
	short desired_team_index;
	wchar_t player_profile_name[k_saved_game_file_display_name_length];
	char gamertag[XONLINE_GAMERTAG_SIZE];
};

struct s_automation_settings
{
	e_user_interface_automation_mode desired_mode;
	e_user_interface_automation_mode mode;
	e_game_variant_type desired_variant_type;
	e_map_id desired_variant_map_id;
	short desired_local_user_count;
	short desired_network_game_player_count;
	long desired_network_game_length_seconds;
	wchar_t desired_network_session_name[k_automation_network_session_name_length];
	s_automation_controller_settings controllers[k_number_of_controllers];
	unsigned long last_event_time_milliseconds;
};

/* ---------- prototypes */

static void user_interface_sign_in_controllers_automatically(short count);

/* ---------- globals */

s_automation_settings g_user_interface_automation_globals;

/* ---------- public code */

void user_interface_automation_initialize(void)
{
	g_user_interface_automation_globals.desired_mode = _automation_mode_none;
	g_user_interface_automation_globals.mode = _automation_mode_none;
	g_user_interface_automation_globals.desired_variant_type = _game_variant_type_slayer;
	g_user_interface_automation_globals.desired_variant_map_id = _map_id_none;
	g_user_interface_automation_globals.desired_local_user_count = 0;
	g_user_interface_automation_globals.desired_network_game_player_count = 0;
	g_user_interface_automation_globals.desired_network_game_length_seconds = 0;
	g_user_interface_automation_globals.desired_network_session_name[0] = L'\0';

	for (short controller = 0; controller < NUMBEROF(g_user_interface_automation_globals.controllers); controller++)
	{
		g_user_interface_automation_globals.controllers[controller].desired_team_index = NONE;
		g_user_interface_automation_globals.controllers[controller].player_profile_name[0] = L'\0';
		g_user_interface_automation_globals.controllers[controller].gamertag[0] = '\0';
	}
}

void user_interface_automation_update(void)
{
	if (g_user_interface_automation_globals.mode != g_user_interface_automation_globals.desired_mode)
	{
		error(_error_delayed, "Setting automation mode from %d to %d.",
			g_user_interface_automation_globals.mode,
			g_user_interface_automation_globals.desired_mode);
		g_user_interface_automation_globals.mode = g_user_interface_automation_globals.desired_mode;

		if (g_user_interface_automation_globals.mode != _automation_mode_none &&
			g_user_interface_automation_globals.mode != _automation_mode_matchmaking &&
			g_user_interface_automation_globals.desired_local_user_count > 0)
		{
			user_interface_sign_in_controllers_automatically(g_user_interface_automation_globals.desired_local_user_count);
		}
	}

	if (g_user_interface_automation_globals.mode != _automation_mode_none)
	{
		unsigned long current_time = user_interface_milliseconds();

		if (current_time - g_user_interface_automation_globals.last_event_time_milliseconds >= k_automation_event_interval_milliseconds)
		{
			s_event_record event;
			event.type = _event_type_automation;
			event.controller = _controller0;
			event.component = _controller_component_button_a;
			event.event_value = (short)g_user_interface_automation_globals.mode;
			user_interface_queue_event(&event);
			g_user_interface_automation_globals.last_event_time_milliseconds = current_time;
		}
	}
}

bool user_interface_automation_is_active(void)
{
	return g_user_interface_automation_globals.mode != _automation_mode_none;
}

short user_interface_get_automation_mode(void)
{
	return (short)g_user_interface_automation_globals.mode;
}

void user_interface_set_automation_mode(e_user_interface_automation_mode mode)
{
	if (mode >= 0 && mode < k_automation_mode_count)
	{
		g_user_interface_automation_globals.desired_mode = mode;
	}
	else
	{
		error(_error_silent, "invalid automation mode (must be between 0 and %d inclusive)", k_automation_mode_count - 1);
	}
}

void user_interface_set_automation_variant_type_and_map(short variant_type, unsigned long map_id)
{
	/* an original bug: <= lets the count itself pass, which build_default_game_variant turns into slayer */
	if (variant_type >= 0 && variant_type <= k_game_variant_type_count)
	{
		g_user_interface_automation_globals.desired_variant_type = (e_game_variant_type)variant_type;
		g_user_interface_automation_globals.desired_variant_map_id = (e_map_id)map_id;
	}
	else
	{
		error(_error_silent, "invalid automation desired variant type (must be between %d and %d inclusive)", 0, k_game_variant_type_count - 1);
	}
}

void user_interface_set_automation_desired_local_user_count(short count)
{
	count = (short)PIN(count, 1, k_number_of_controllers);
	g_user_interface_automation_globals.desired_local_user_count = count;

	if (g_user_interface_automation_globals.mode != _automation_mode_none &&
		g_user_interface_automation_globals.desired_local_user_count > 0)
	{
		user_interface_sign_in_controllers_automatically(g_user_interface_automation_globals.desired_local_user_count);
	}
}

void user_interface_set_automation_desired_desired_network_game_player_count(short count)
{
	count = (short)PIN(count, 1, k_maximum_players);
	g_user_interface_automation_globals.desired_network_game_player_count = count;
}

void user_interface_set_automation_desired_network_game_length_seconds(long seconds)
{
	g_user_interface_automation_globals.desired_network_game_length_seconds = PIN(seconds, 0, LONG_MAX);
}

void user_interface_set_automation_desired_network_session_name(char const *name)
{
	if (name != NULL && name[0] != '\0')
	{
		usnzprintf(g_user_interface_automation_globals.desired_network_session_name,
			k_automation_network_session_name_length,
			L"%hs",
			name);
	}
}

void user_interface_set_automation_desired_controller_team(short controller, short team)
{
	if (controller >= 0 && controller < k_number_of_controllers)
	{
		if (team >= 0 && team < k_maximum_teams)
		{
			g_user_interface_automation_globals.controllers[controller].desired_team_index = team;
		}
		else
		{
			error(_error_silent, "user_interface_set_automation_desired_controller_team: team index invalid");
		}
	}
	else
	{
		error(_error_silent, "user_interface_set_automation_desired_controller_team: controller index invalid");
	}
}

void user_interface_set_automation_desired_controller_player_profile(
	short controller,
	char const *profile_name,
	char const *gamertag)
{
	if (controller >= 0 &&
		controller < k_number_of_controllers &&
		!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error))
	{
		saved_game_files_memory_initialize_for_automation();

		if (profile_name[0] != '\0')
		{
			usnzprintf(g_user_interface_automation_globals.controllers[controller].player_profile_name,
				k_saved_game_file_display_name_length,
				L"%hs",
				profile_name);
		}

		if (gamertag[0] != '\0')
		{
			csstrnzcpy(g_user_interface_automation_globals.controllers[controller].gamertag,
				gamertag,
				XONLINE_GAMERTAG_SIZE);
		}

		s_player_profile profile;
		long profile_index;
		if (!player_profile_get_by_name(
			g_user_interface_automation_globals.controllers[controller].player_profile_name,
			&profile,
			&profile_index))
		{
			error(_error_silent, "failed to find existing profile w/ name '%s'; attempting to create it...", profile_name);
			profile_index = player_profile_new(
				(e_controller_index)controller,
				g_user_interface_automation_globals.controllers[controller].player_profile_name);
			if (profile_index != NONE)
			{
				if (!player_profile_get(profile_index, &profile))
				{
					error(_error_silent, "failed to retrieve player profile '%s'", profile_name);
				}
			}
			else
			{
				error(_error_silent, "failed to create new player profile named '%s'", profile_name);
			}
		}

		if (profile_index != NONE)
		{
			_XONLINE_USER online_user;
			if (g_user_interface_automation_globals.controllers[controller].gamertag[0] != '\0' &&
				!online_get_online_user_by_gamertag(
					g_user_interface_automation_globals.controllers[controller].gamertag,
					&online_user))
			{
				error(_error_silent, "failed to locate an online account by the name of '%s'", gamertag);
			}
			else
			{
				user_interface_controller_sign_in_profile((e_controller_index)controller, profile_index, false);
			}
		}

		saved_game_files_memory_dispose_from_automation();
	}
	else
	{
		error(_error_silent, "user_interface_set_automation_desired_controller_team: controller index invalid");
	}
}

e_game_variant_type user_interface_get_automation_variant_type(void)
{
	return g_user_interface_automation_globals.desired_variant_type;
}

e_map_id user_interface_get_automation_variant_map_id(void)
{
	return g_user_interface_automation_globals.desired_variant_map_id;
}

short user_interface_get_automation_desired_local_user_count(void)
{
	return g_user_interface_automation_globals.desired_local_user_count;
}

short user_interface_get_automation_desired_network_game_player_count(void)
{
	return g_user_interface_automation_globals.desired_network_game_player_count;
}

long user_interface_get_automation_desired_network_game_length_seconds(void)
{
	return g_user_interface_automation_globals.desired_network_game_length_seconds;
}

wchar_t const *user_interface_get_automation_desired_network_session_name(void)
{
	return g_user_interface_automation_globals.desired_network_session_name;
}

short user_interface_get_automation_desired_team_index_for_controller(e_controller_index controller)
{
	short team_index;

	if (controller >= 0 && controller < k_number_of_controllers)
	{
		team_index = g_user_interface_automation_globals.controllers[controller].desired_team_index;
	}
	else
	{
		team_index = NONE;
	}

	return team_index;
}

/* ---------- private code */

static void user_interface_sign_in_controllers_automatically(short count)
{
	match_assert(THIS_FILE, 371, count<=k_number_of_controllers);

	for (e_controller_index controller = first_controller();
		controller != k_no_controller;
		controller = next_controller(controller))
	{
		if (user_interface_controller_is_player_profile_valid(controller))
		{
			count--;
		}
	}

	while (count-- > 0)
	{
		e_controller_index controller = (e_controller_index)count;
		match_assert(THIS_FILE, 385, 0<=controller && controller<k_number_of_controllers);

		if (!user_interface_controller_is_player_profile_valid(controller))
		{
			long profile_index = NONE;
			s_player_profile profile;
			if (player_profile_get(profile_index, &profile))
			{
				user_interface_controller_set_player_profile((e_controller_index)count, &profile, profile_index, false);
				console_printf("automation signed in controller #%d", count);
			}
			else
			{
				error(_error_silent, "###automation error: failed to setup default player profile for controller #%d", count);
			}
		}
	}
}
