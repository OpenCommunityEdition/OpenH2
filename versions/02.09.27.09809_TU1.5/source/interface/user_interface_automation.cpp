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
#include "interface/user_interface_controller_sign_in.h"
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

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_automation.cpp"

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
	bool is_guest;
	short desired_guest_count;
};

struct s_automation_settings
{
	e_user_interface_automation_mode desired_mode;
	e_user_interface_automation_mode mode;
	e_network_game_hopper desired_hopper_type;
	e_game_variant_type desired_variant_type;
	e_map_id desired_variant_map_id;
	short desired_local_user_count;
	short desired_network_game_player_count;
	long desired_network_game_length_seconds;
	wchar_t desired_network_session_name[k_automation_network_session_name_length];
	s_automation_controller_settings controllers[k_number_of_controllers];
	unsigned long last_event_time_milliseconds;
	bool matchmaking_initialized;
};

/* ---------- prototypes */

static void user_interface_sign_in_controllers_automatically(short count);
static e_controller_index get_controller_index_from_gamertag(char *gamertag);

/* ---------- globals */

s_automation_settings g_user_interface_automation_globals;

/* ---------- public code */

void user_interface_automation_initialize(void)
{
	g_user_interface_automation_globals.desired_mode = _automation_mode_none;
	g_user_interface_automation_globals.mode = _automation_mode_none;
	g_user_interface_automation_globals.desired_hopper_type = _network_game_hopper_none;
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
		g_user_interface_automation_globals.controllers[controller].is_guest = false;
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

		if (g_user_interface_automation_globals.mode == _automation_mode_matchmaking &&
			multiplayer_game_hopper_file_ready() &&
			!g_user_interface_automation_globals.matchmaking_initialized)
		{
			g_user_interface_automation_globals.matchmaking_initialized = true;

			if (g_user_interface_automation_globals.desired_hopper_type == _network_game_hopper_none ||
				!multiplayer_game_hopper_is_valid(g_user_interface_automation_globals.desired_hopper_type))
			{
				error(_error_silent, "automation:matchmaking: setting random hopper");
				g_user_interface_automation_globals.desired_hopper_type =
					(e_network_game_hopper)_random_range(
						get_local_random_seed_address(),
						NULL,
						THIS_FILE,
						127,
						0,
						7);
			}
			error(_error_silent, "automation:matchmaking: setting desired hopper= %d",
				g_user_interface_automation_globals.desired_hopper_type);

			c_hopper_configuration const *hopper_configuration =
				multiplayer_game_hoppers_get_hopper_configuration(g_user_interface_automation_globals.desired_hopper_type);
			match_assert(THIS_FILE, 136, hopper_configuration!=NULL);

			long desired_squad_user_count = g_user_interface_automation_globals.desired_network_game_player_count;
			if (desired_squad_user_count == NONE ||
				desired_squad_user_count <= 0 ||
				desired_squad_user_count > hopper_configuration->get_maximum_squad_size())
			{
				error(_error_silent, "automation:matchmaking: setting random squad user count");
				desired_squad_user_count = _random_range(
					get_local_random_seed_address(),
					NULL,
					THIS_FILE,
					143,
					1,
					(short)hopper_configuration->get_maximum_squad_size());
			}
			error(_error_silent, "automation:matchmaking: setting squad user count= %d", desired_squad_user_count);

			long local_count = g_user_interface_automation_globals.desired_local_user_count;
			if (local_count == NONE ||
				local_count <= 0 ||
				local_count > desired_squad_user_count)
			{
				error(_error_silent, "automation:matchmaking: setting random local user count");
				local_count = _random_range(
					get_local_random_seed_address(),
					NULL,
					THIS_FILE,
					154,
					1,
					(short)desired_squad_user_count);
			}
			error(_error_silent, "automation:matchmaking: setting local user count= %d", local_count);

			g_user_interface_automation_globals.desired_local_user_count = (short)local_count;
			g_user_interface_automation_globals.desired_network_game_player_count = (short)desired_squad_user_count;
			g_user_interface_automation_globals.desired_network_game_length_seconds = 10;
			g_user_interface_automation_globals.controllers[_controller0].desired_team_index = 0;
			g_user_interface_automation_globals.controllers[_controller1].desired_team_index = 0;
			g_user_interface_automation_globals.controllers[_controller2].desired_team_index = 0;
			g_user_interface_automation_globals.controllers[_controller3].desired_team_index = 0;
			user_interface_set_automation_desired_network_session_name("automation");
			game_state_set_test_options("matchmaking");
		}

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

void user_interface_set_automation_hopper_type(short hopper_type)
{
	if (hopper_type >= 0 && hopper_type < k_network_game_hopper_count)
	{
		g_user_interface_automation_globals.desired_hopper_type = (e_network_game_hopper)hopper_type;
	}
	else
	{
		error(_error_silent, "invalid automation desired hopper type (must be between %d and %d inclusive)", 0, k_network_game_hopper_count - 1);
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
	char const *gamertag,
	bool is_guest)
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
			g_user_interface_automation_globals.controllers[controller].is_guest = is_guest;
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
			if (g_user_interface_automation_globals.controllers[controller].gamertag[0] != '\0')
			{
				_XONLINE_USER online_user;
				if (online_get_online_user_by_gamertag(
					g_user_interface_automation_globals.controllers[controller].gamertag,
					&online_user))
				{
					if (g_user_interface_automation_globals.controllers[controller].is_guest)
					{
						e_controller_index host_controller =
							get_controller_index_from_gamertag(g_user_interface_automation_globals.controllers[controller].gamertag);
						long guest_index = user_interface_controller_get_signed_in_guest_count(host_controller) + 1;
						online_user_set_guest(&online_user, (word)guest_index);
					}

					c_controller_sign_in_setup *sign_in_setup =
						user_interface_controller_get_sign_in_setup((e_controller_index)controller);
					sign_in_setup->begin((e_controller_index)controller);
					sign_in_setup->set_player_profile(profile_index);
					sign_in_setup->set_live_account(&online_user);
					sign_in_setup->sign_in(NULL);
				}
				else
				{
					error(_error_silent, "failed to locate an online account by the name of '%s'", gamertag);
				}
			}
			else
			{
				c_controller_sign_in_setup *sign_in_setup =
					user_interface_controller_get_sign_in_setup((e_controller_index)controller);
				sign_in_setup->begin((e_controller_index)controller);
				sign_in_setup->set_player_profile(profile_index);
				sign_in_setup->sign_in(NULL);
			}
		}

		saved_game_files_memory_dispose_from_automation();
	}
	else
	{
		error(_error_silent, "user_interface_set_automation_desired_controller_team: controller index invalid");
	}
}

void user_interface_set_automation_desired_controller_guest_count(short controller, short count)
{
	e_controller_index controller_index = (e_controller_index)controller;
	if (IN_RANGE(controller_index, 0, k_number_of_controllers - 1))
	{
		g_user_interface_automation_globals.controllers[controller_index].desired_guest_count = count;
	}
	else
	{
		error(_error_silent, "user_interface_set_automation_desired_controller_guest_count: controller index invalid");
	}
}

short user_interface_get_automation_desired_controller_guest_count(e_controller_index controller)
{
	short guest_count = NONE;

	if (IN_RANGE(controller, 0, k_number_of_controllers - 1))
	{
		guest_count = g_user_interface_automation_globals.controllers[controller].desired_guest_count;
	}

	return guest_count;
}

short user_interface_get_automation_desired_total_guest_count(void)
{
	short guest_count = 0;

	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		guest_count += user_interface_get_automation_desired_controller_guest_count(controller);
	}

	return guest_count;
}

e_network_game_hopper user_interface_get_automation_hopper_type(void)
{
	return g_user_interface_automation_globals.desired_hopper_type;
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
	match_assert(THIS_FILE, 527, count<=k_number_of_controllers);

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
		match_assert(THIS_FILE, 541, 0<=controller && controller<k_number_of_controllers);

		if (!user_interface_controller_is_player_profile_valid(controller))
		{
			long profile_index = NONE;
			s_player_profile profile;
			if (player_profile_get(profile_index, &profile))
			{
				user_interface_controller_set_player_profile((e_controller_index)count, &profile, profile_index);
				console_printf("automation signed in controller #%d", count);
			}
			else
			{
				error(_error_silent, "###automation error: failed to setup default player profile for controller #%d", count);
			}
		}
	}
}

static e_controller_index get_controller_index_from_gamertag(char *gamertag)
{
	e_controller_index controller_index = k_no_controller;

	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		if (!csstrnicmp(user_interface_controller_get_player_gamertag(controller), gamertag, XONLINE_GAMERTAG_SIZE) &&
			!user_interface_controller_xbox_live_is_guest_account(controller))
		{
			controller_index = controller;
		}
	}

	return controller_index;
}
