/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game_grief.h"
#include "game/players.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "memory/data.h"
#include "networking/network_configuration.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_maximum_game_grief_users = 1
};

/* ---------- types */

struct s_game_grief_user
{
	unsigned long last_betrayal_time;
	unsigned long last_ejection_time;
	long profile_index;
	unsigned long last_update_time;
};

struct s_game_grief_globals
{
	s_game_grief_user users[k_maximum_game_grief_users];
};

/* ---------- prototypes */

static s_game_grief_user *game_grief_get_user_from_player_index(long player_index);
#ifndef TAG_BUILD
static s_game_grief_user *game_grief_get_user_from_profile_index(long profile_index);
#endif

/* ---------- globals */

s_game_grief_globals game_grief_globals;

/* ---------- public code */

void game_grief_initialize(void)
{
	csmemset(&game_grief_globals, 0, sizeof(game_grief_globals));

	for (long user_index = 0; user_index < k_maximum_game_grief_users; user_index++)
	{
		game_grief_globals.users[user_index].profile_index = NONE;
	}
}

void game_grief_dispose(void)
{
}

#ifndef TAG_BUILD
void game_grief_update(void)
{
	unsigned long current_time = system_milliseconds();

	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = DATUM_GET(player_data, player_index, player_datum);
		s_game_grief_user *user_data = game_grief_get_user_from_player_index(player_index);

		if (user_data)
		{
			real betrayal_count = global_preferences_get_betrayal_count();
			if (betrayal_count > 0.0f)
			{
				unsigned long time_since_betrayal = current_time - user_data->last_betrayal_time;
				if (time_since_betrayal > g_network_configuration.griefer_config.betrayal_decrement_time)
				{
					console_printf("betrayal count decremented!");
					betrayal_count -= 1.0f;
					betrayal_count = MAX(betrayal_count, 0.0f);
					user_data->last_betrayal_time = current_time;
					global_preferences_set_betrayal_count(betrayal_count);

					if (betrayal_count < g_network_configuration.griefer_config.betrayal_cutoff)
					{
						user_interface_controller_set_griefer(player->controller_index, false);
						user_interface_controller_update_network_properties(player->controller_index);
					}
				}
			}

			long eviction_count = global_preferences_get_eviction_count();
			if (eviction_count > 0)
			{
				unsigned long time_since_ejection = current_time - user_data->last_ejection_time;
				if (time_since_ejection > g_network_configuration.griefer_config.eject_decrement_time)
				{
					console_printf("ejection count decremented!");
					eviction_count--;
					eviction_count = MAX(eviction_count, 0);
					user_data->last_ejection_time = current_time;
					global_preferences_set_eviction_count(eviction_count);
				}
			}

			user_data->last_update_time = current_time;
			break;
		}
	}
}
#else
void game_grief_update(void)
{
}
#endif

#ifndef TAG_BUILD
void game_grief_record_betrayal(long betraying_player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(betraying_player_index);

	if (user_data)
	{
		player_datum *player = DATUM_GET(player_data, betraying_player_index, player_datum);

		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		betrayal_count += 1.0f;
		if (betrayal_count >= g_network_configuration.griefer_config.betrayal_cutoff)
		{
			user_interface_controller_set_griefer(player->controller_index, true);
			user_interface_controller_update_network_properties(player->controller_index);
		}
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed!", DATUM_INDEX_TO_ABSOLUTE_INDEX(betraying_player_index));
}
#else
void game_grief_record_betrayal(long betraying_player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(betraying_player_index);

	if (user_data)
	{
		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		betrayal_count += 1.0f;
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed!", DATUM_INDEX_TO_ABSOLUTE_INDEX(betraying_player_index));
}
#endif

#ifndef TAG_BUILD
void game_grief_record_betrayal_assist(long player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(player_index);

	if (user_data)
	{
		player_datum *player = DATUM_GET(player_data, player_index, player_datum);

		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		betrayal_count += g_network_configuration.griefer_config.friendly_assist_amount;
		if (betrayal_count >= g_network_configuration.griefer_config.betrayal_cutoff)
		{
			user_interface_controller_set_griefer(player->controller_index, true);
			user_interface_controller_update_network_properties(player->controller_index);
		}
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed-by-assist!", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index));
}
#else
void game_grief_record_betrayal_assist(long player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(player_index);

	if (user_data)
	{
		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed-by-assist!", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index));
}
#endif

void game_grief_record_ejection(long ejecting_player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(ejecting_player_index);

	if (user_data)
	{
		long eviction_count = global_preferences_get_eviction_count();

		user_data->last_ejection_time = system_milliseconds();
		eviction_count++;
		global_preferences_set_eviction_count(eviction_count);
	}

	console_printf("ejection recorded for player %d", DATUM_INDEX_TO_ABSOLUTE_INDEX(ejecting_player_index));
}

#ifndef TAG_BUILD
bool game_grief_can_eject(long player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(player_index);
	bool ejection_enabled = false;

	if (user_data)
	{
		long eviction_count = global_preferences_get_eviction_count();
		if (eviction_count <= g_network_configuration.griefer_config.ejection_cutoff)
		{
			ejection_enabled = true;
		}
	}

	return ejection_enabled;
}
#else
bool game_grief_can_eject(long player_index)
{
	bool ejection_enabled = false;

	return ejection_enabled;
}
#endif

/* ---------- private code */

#ifndef TAG_BUILD
static s_game_grief_user *game_grief_get_user_from_player_index(long player_index)
{
	s_game_grief_user *user = NULL;

	if (player_index != NONE)
	{
		player_datum *player = DATUM_GET(player_data, player_index, player_datum);
		if (player->controller_index != NONE)
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
			user = game_grief_get_user_from_profile_index(profile_index);
		}
	}

	return user;
}
#else
static s_game_grief_user *game_grief_get_user_from_player_index(long player_index)
{
	s_game_grief_user *user = NULL;

	return user;
}
#endif

#ifndef TAG_BUILD
static s_game_grief_user *game_grief_get_user_from_profile_index(long profile_index)
{
	s_game_grief_user *user = &game_grief_globals.users[0];

	return user;
}
#endif
