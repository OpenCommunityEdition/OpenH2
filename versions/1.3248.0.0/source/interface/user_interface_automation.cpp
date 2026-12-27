#include "mcc/vista.h"

/*
USER_INTERFACE_AUTOMATION.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "shell/halo_guid.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_automation.cpp"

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
	s_halo_guid desired_variant_map_id;
	short desired_local_user_count;
	short desired_network_game_player_count;
	long desired_network_game_length_seconds;
	wchar_t desired_network_session_name[k_automation_network_session_name_length];
	s_automation_controller_settings controllers[k_number_of_controllers];
	unsigned long last_event_time_milliseconds;
};

/* ---------- prototypes */

void user_interface_sign_in_controllers_automatically(short count);

/* ---------- globals */

s_automation_settings g_user_interface_automation_globals;

/* ---------- public code */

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

void user_interface_set_automation_desired_desired_network_game_player_count(short count)
{
	count = (short)PIN(count, 1, k_maximum_players);
	g_user_interface_automation_globals.desired_network_game_player_count = count;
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

void user_interface_sign_in_controllers_automatically(short count)
{
	match_assert(THIS_FILE, 373, count<=k_number_of_controllers);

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
		match_assert(THIS_FILE, 387, 0<=controller && controller<k_number_of_controllers);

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

void user_interface_set_automation_desired_network_game_length_seconds(long seconds)
{
	g_user_interface_automation_globals.desired_network_game_length_seconds = PIN(seconds, 0, LONG_MAX);
}

short user_interface_get_automation_desired_local_user_count(void)
{
	return g_user_interface_automation_globals.desired_local_user_count;
}

short user_interface_get_automation_mode(void)
{
	return (short)g_user_interface_automation_globals.mode;
}

bool user_interface_automation_is_active(void)
{
	return g_user_interface_automation_globals.mode != _automation_mode_none;
}
