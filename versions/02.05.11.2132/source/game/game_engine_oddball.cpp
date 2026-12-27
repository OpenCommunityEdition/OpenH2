/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_oddball.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface_utilities.h"
#include "items/items.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine_oddball.cpp"

enum
{
	oddball_message_you_have_the_ball = 30,
	oddball_message_ally_has_the_ball,
	oddball_message_enemy_has_the_ball,
	oddball_message_you_are_it,
	oddball_message_ally_is_it,
	oddball_message_enemy_is_it,
	oddball_message_ball_was_reset,
	oddball_message_enemy_has_the_ball_tick,
	oddball_message_ally_has_the_ball_tick,
	oddball_message_you_have_the_ball_tick
};

/* ---------- types */

struct oddball_globals_type
{
	long score_to_win;
	long team_score[MAXIMUM_MULTIPLAYER_PLAYERS];
	long individual_score[MAXIMUM_MULTIPLAYER_PLAYERS];
	long ball_spawn_timer[MAXIMUM_MULTIPLAYER_PLAYERS];
	long current_ball_owner[MAXIMUM_MULTIPLAYER_PLAYERS];
};

/* ---------- prototypes */

static bool oddball_engine_initialize_for_new_map(void);
static void create_the_ball(long ball_index);
static real_point3d find_position_for_ball(long ball_index);
static void oddball_engine_dispose_from_old_map(void);
static void oddball_engine_player_added(long player_index);
static void oddball_engine_game_ending(void);
static void oddball_engine_game_starting(void);
static void oddball_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics);
static void oddball_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void oddball_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void oddball_engine_pregame_post_rasterize(void);
static void oddball_engine_post_rasterize(void);
static void oddball_engine_player_update(long player_index);
static void oddball_add_time_with_ball(long player_index);
static void oddball_add_score(long player_index);
static long player_ball_count(long player_index);
static void update_ball_ownership(long player_index);
static void oddball_engine_weapon_update(long weapon_index, weapon_datum *weapon);
static void reset_ball(long weapon_index);
static void oddball_engine_update(void);
static void oddball_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void oddball_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
static bool oddball_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static void oddball_engine_prespawn_player_update(long player_index);
static bool oddball_weapon_pickup(long weapon_index, long player_index);
static void oddball_weapon_drop(long weapon_index);
static long oddball_get_score(long player_index, get_score_type get_score_type);
static bool oddball_ball_transfer_by_killing(void);
static bool accumulate_score_by_time(void);
static bool terminator_scoring_rules(void);
static bool oddball_test_flag(long flag);
static bool oddball_test_trait(long player_index, long trait);
static wchar_t *oddball_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
static wchar_t *oddball_get_score_header_string(long buffer_size, wchar_t *text_buffer);
static wchar_t *oddball_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer);

/* ---------- globals */

game_engine oddball_engine =
{
	"oddball",
	_game_engine_oddball,
	oddball_engine_initialize_for_new_map,
	oddball_engine_dispose_from_old_map,
	oddball_engine_player_added,
	oddball_engine_game_ending,
	oddball_engine_game_starting,
	oddball_engine_statistics_append,
	oddball_engine_handle_client_message,
	oddball_engine_handle_server_message,
	oddball_engine_pregame_post_rasterize,
	oddball_engine_post_rasterize,
	oddball_engine_player_update,
	oddball_engine_weapon_update,
	oddball_weapon_pickup,
	oddball_weapon_drop,
	oddball_engine_update,
	oddball_get_score,
	oddball_get_score_string,
	oddball_get_score_header_string,
	oddball_get_team_score_string,
	NULL,                                            /* allow_pick_up */
	oddball_engine_player_damaged_player,
	oddball_engine_player_killed_player,
	oddball_engine_display_score,
	NULL,                                            /* starting_location_rating */
	oddball_engine_prespawn_player_update,
	NULL,                                            /* postspawn_player_update */
	NULL,                                            /* game_engine_player_get_team_index */
	NULL,                                            /* goal_matches_player */
	oddball_test_flag,
	oddball_test_trait,
	NULL                                             /* game_engine_did_player_win */
};

static oddball_globals_type oddball_globals;

/* ---------- code */

static bool oddball_engine_initialize_for_new_map(void)
{
	long index;

	csmemset(&oddball_globals, 0, sizeof(oddball_globals));
	oddball_globals.score_to_win = game_engine_get_variant()->universal_variant.score_to_win;

	if (accumulate_score_by_time())
	{
		oddball_globals.score_to_win *= TICKS_PER_MINUTE;
	}

	if (find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, 0) == NONE)
	{
		error(_error_silent, "### failed to find ball spawn team id 0");
	}

	if (find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, 1) == NONE)
	{
		error(_error_silent, "### failed to find ball spawn team id 1");
	}

	for (index = 0; index < MAXIMUM_MULTIPLAYER_PLAYERS; index++)
	{
		oddball_globals.current_ball_owner[index] = NONE;
	}

	if (!oddball_ball_transfer_by_killing())
	{
		long i;
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
		long ball_spawn_time = 0;
		long spawn_delay = 15 * TICKS_PER_SECOND;

		for (i = 0; i < ball_count; i++)
		{
			ball_spawn_time += spawn_delay;
			oddball_globals.ball_spawn_timer[i] = ball_spawn_time;
		}
	}
	else
	{
		long i;
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;

		for (i = 0; i < ball_count; i++)
		{
			oddball_globals.ball_spawn_timer[i] = 0;
			create_the_ball(i);
		}
	}

	return true;
}

static void create_the_ball(long ball_index)
{
	if (!oddball_ball_transfer_by_killing())
	{
		object_placement_data placement_data;
		long ball_definition_index = get_ball_definition_index();
		long object_index = NONE;

		if (ball_definition_index == NONE)
		{
			error(_error_silent, "### failed to find the flag object");
		}
		else
		{
			weapon_datum *weapon;

			object_placement_data_new(&placement_data, ball_definition_index, NONE);
			placement_data.position = find_position_for_ball(ball_index);
			object_index = object_new(&placement_data);
			weapon = weapon_get(object_index);
			weapon->object.owner_team_index = (short)ball_index;
			object_set_automatic_deactivation(object_index, false);
		}
	}
}

static real_point3d find_position_for_ball(long ball_index)
{
	scenario *scenario = global_scenario_get();
	real_point3d result;
	long netgame_flag_index = NONE;

	if (!game_engine_get_variant()->game_engine_variant.oddball.random_start)
	{
		netgame_flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, (short)ball_index);
	}

	if (netgame_flag_index == NONE)
	{
		long flag_count = 0;
		short index;

		for (index = 0; index < scenario->netgame_flags.count; index++)
		{
			scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, scenario_netgame_flag);

			if (flag->type == _netgame_flag_oddball_ball_spawn)
			{
				flag_count++;
			}
		}

		if (!flag_count)
		{
			error(_error_silent, "### failed to find any suitable netgame flag to create the ball");
			match_assert(THIS_FILE, 170, 0 && "this map was not correctly setup for oddball");
		}
		else
		{
			flag_count = _random_range(get_global_random_seed_address(), THIS_FILE, 173, 0, (short)flag_count);

			for (index = 0; index < scenario->netgame_flags.count; index++)
			{
				scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, scenario_netgame_flag);

				if (flag->type == _netgame_flag_oddball_ball_spawn)
				{
					if (flag_count == 0)
					{
						netgame_flag_index = index;
						break;
					}

					flag_count--;
				}
			}
		}
	}

	if (netgame_flag_index != NONE)
	{
		result = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag)->position;
	}

	return result;
}

static void oddball_engine_dispose_from_old_map(void)
{
}

static void oddball_engine_player_added(long player_index)
{
}

static void oddball_engine_game_ending(void)
{
}

static void oddball_engine_game_starting(void)
{
}

static void oddball_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics)
{
}

static void oddball_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void oddball_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void oddball_engine_pregame_post_rasterize(void)
{
}

static void oddball_engine_post_rasterize(void)
{
}

static void oddball_engine_player_update(long player_index)
{
	player_datum *player = player_get(player_index);
	long ball_count;

	game_engine_state_message(player_index, NONE, NONE);
	update_ball_ownership(player_index);
	ball_count = player_ball_count(player_index);
	player->multiplayer.speed_multiplier = 1.0f;

	if (ball_count > 0 && game_engine_get_variant()->game_engine_variant.oddball.trait_with_ball != _game_trait_invisible)
	{
		game_engine_player_depower_active_camo(player_index);
	}

	if (ball_count > 0)
	{
		switch (game_engine_get_variant()->game_engine_variant.oddball.speed_with_ball)
		{
		default:
			player->multiplayer.speed_multiplier = 0.75f;
			break;
		case _oddball_speed_normal:
			player->multiplayer.speed_multiplier = 1.0f;
			break;
		case _oddball_speed_faster:
			player->multiplayer.speed_multiplier = 1.25f;
			break;
		}
	}

	if (game_engine_can_score() && accumulate_score_by_time() && ball_count > 0)
	{
		long ball_index;

		for (ball_index = 0; ball_index < ball_count; ball_index++)
		{
			oddball_add_time_with_ball(player_index);
		}
	}

	if (oddball_ball_transfer_by_killing() && ball_count > 0)
	{
		game_engine_state_message(player_index, oddball_message_you_are_it, player_index);
	}

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);

		if (unit->unit.current_weapon_index != NONE)
		{
			long weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];

			if (weapon_index != NONE && weapon_is_flag(weapon_index))
			{
				long score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] / TICKS_PER_SECOND;
				weapon_datum *weapon = weapon_get(weapon_index);
				long ticks = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];
				long interval = 5 * TICKS_PER_SECOND;

				if (ticks > 0 && ticks % interval == 0 && ticks < oddball_globals.score_to_win)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
				}

				weapon->weapon.magazines[0].rounds_loaded = (short)score;
			}
		}
	}
}

static void oddball_add_time_with_ball(long player_index)
{
	player_datum *player = player_get(player_index);

	if (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type == _oddball_normal)
	{
		game_engine_state_message(player_index, oddball_message_you_have_the_ball_tick, player_index);
	}

	player->statistics.multiplayer_statistics.oddball_statistics.time_with_the_ball++;
	oddball_add_score(player_index);
}

static void oddball_add_score(long player_index)
{
	player_datum *player = player_get(player_index);

	oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)]++;
	oddball_globals.team_score[player->team_index]++;

	if (oddball_globals.score_to_win - oddball_globals.team_score[player->team_index] == 30 * TICKS_PER_SECOND)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_blue_30_seconds : _multiplayer_sound_red_30_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_30_seconds);
		}
	}

	if (oddball_globals.score_to_win - oddball_globals.team_score[player->team_index] == 60 * TICKS_PER_SECOND)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_blue_60_seconds : _multiplayer_sound_red_60_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_60_seconds);
		}
	}

	if (oddball_globals.team_score[player->team_index] >= oddball_globals.score_to_win)
	{
		game_engine_end_game();
	}
}

static long player_ball_count(long player_index)
{
	long result = 0;
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	long i;

	for (i = 0; i < ball_count; i++)
	{
		if (oddball_globals.current_ball_owner[i] == player_index)
		{
			result++;
		}
	}

	return result;
}

static void update_ball_ownership(long player_index)
{
	player_datum *player = player_get(player_index);

	if (!oddball_ball_transfer_by_killing())
	{
		long i;

		for (i = 0; i < MAXIMUM_MULTIPLAYER_PLAYERS; i++)
		{
			if (oddball_globals.current_ball_owner[i] == player_index)
			{
				oddball_globals.current_ball_owner[i] = NONE;
			}
		}

		long unit_index = unit_index = player->unit_index;

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->unit.current_weapon_index != NONE)
			{
				long weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];

				if (weapon_index != NONE && weapon_is_flag(weapon_index))
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					oddball_globals.current_ball_owner[weapon->object.owner_team_index] = player_index;
				}
			}
		}
	}
}

static void oddball_engine_weapon_update(long weapon_index, weapon_datum *weapon)
{
	long ball_reset_delay = 40 * TICKS_PER_SECOND;
	real vertical_offset = 0.0f;
	real_point3d position;

	match_assert(THIS_FILE, 582, weapon_is_flag(weapon_index));

	item_get_position_even_if_in_inventory(weapon_index, &position);
	game_engine_set_goal_position(weapon->object.owner_team_index, &position, vertical_offset, "ball_blue", NONE, NONE, oddball_globals.current_ball_owner[weapon->object.owner_team_index]);

	if ((unsigned long)(game_time_get() - weapon->item.last_owned_time) > ball_reset_delay && weapon_is_flag(weapon_index))
	{
		bool connected = TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit);
		bool attached = weapon->object.parent_object_index != NONE;

		if (connected && !attached)
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag))
			{
				game_show_score(NONE, oddball_message_ball_was_reset);
			}

			reset_ball(weapon_index);
		}
	}
}

static void reset_ball(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	real_point3d result = find_position_for_ball(weapon->object.owner_team_index);

	if (game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count <= 2)
	{
		game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);
	}

	game_engine_flag_reset(weapon_index, &result);
	SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag, false);
}

static void oddball_engine_update(void)
{
	long ball_count;
	long i;

	if (game_time_get() == 2 * TICKS_PER_SECOND)
	{
		game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_oddball : _multiplayer_sound_oddball);
	}

	ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;

	for (i = 0; i < ball_count; i++)
	{
		if (oddball_globals.ball_spawn_timer[i] > 0 && --oddball_globals.ball_spawn_timer[i] == 0)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_oddball_spawn);
			create_the_ball(i);
		}
	}

	if (oddball_ball_transfer_by_killing())
	{
		for (i = 0; i < ball_count; i++)
		{
			long owner_index = oddball_globals.current_ball_owner[i];

			if (owner_index == NONE)
			{
				game_engine_clear_goal_position((short)i);
			}
			else
			{
				player_datum *player = player_get(owner_index);

				if (player->unit_index != NONE)
				{
					unit_datum *unit = unit_get(player->unit_index);
					real vertical_offset = 0.0f;

					game_engine_set_goal_position((short)i, &unit->object.bounding_sphere_center, vertical_offset, "target_blue", NONE, NONE, owner_index);
				}
			}
		}
	}
}

static void oddball_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

bool player_has_ball(long player_index)
{
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	bool result = false;
	long i;

	for (i = 0; i < ball_count; i++)
	{
		if (oddball_globals.current_ball_owner[i] == player_index)
		{
			result = true;
			break;
		}
	}

	return result;
}

bool ball_available(void)
{
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	bool result = false;
	long i;

	for (i = 0; i < ball_count; i++)
	{
		if (oddball_globals.ball_spawn_timer[i] != 0)
		{
			continue;
		}

		if (oddball_globals.current_ball_owner[i] == NONE)
		{
			result = true;
			break;
		}
	}

	return result;
}

static void oddball_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
	if (oddball_ball_transfer_by_killing())
	{
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
		long capture_index = NONE;
		long i;

		match_assert(THIS_FILE, 742, dead_player_index != NONE);

		if (killing_player_index != NONE && !friendly_fire)
		{
			player_datum *killing_player = player_get(killing_player_index);

			if (player_has_ball(dead_player_index))
			{
				killing_player->statistics.multiplayer_statistics.oddball_statistics.ball_carrier_kills++;

				if (terminator_scoring_rules() && game_engine_can_score())
				{
					oddball_add_score(killing_player_index);
				}
			}
			else if (player_has_ball(killing_player_index))
			{
				killing_player->statistics.multiplayer_statistics.oddball_statistics.kills_as_ball_carrier++;

				if (terminator_scoring_rules() && game_engine_can_score())
				{
					oddball_add_score(killing_player_index);
				}
			}
			else if (ball_available())
			{
				oddball_add_score(killing_player_index);
			}

			if (killing_player->unit_index != NONE)
			{
				for (i = 0; i < ball_count; i++)
				{
					if (oddball_globals.ball_spawn_timer[i] == 0 && capture_index == NONE && oddball_globals.current_ball_owner[i] == NONE)
					{
						capture_index = i;
					}

					if (oddball_globals.current_ball_owner[i] == dead_player_index)
					{
						capture_index = i;
						break;
					}
				}

				match_assert(THIS_FILE, 793, !ball_available() || (capture_index != NONE));

				if (capture_index != NONE)
				{
					game_show_score_you_ally_enemy(killing_player_index, oddball_ball_transfer_by_killing() ? NONE : oddball_message_you_are_it, oddball_message_ally_is_it, oddball_message_enemy_is_it, killing_player_index);
					oddball_globals.current_ball_owner[capture_index] = killing_player_index;
				}
			}
		}

		for (i = 0; i < ball_count; i++)
		{
			if (oddball_globals.current_ball_owner[i] == dead_player_index)
			{
				oddball_globals.current_ball_owner[i] = NONE;
			}
		}
	}
}

static bool oddball_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	bool handled = true;
	wchar_t const *format;

	switch (message)
	{
	case oddball_message_you_are_it:
		format = user_interface_global_string_get(_string_you_are_it);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case oddball_message_ally_is_it:
		format = user_interface_global_string_get(_string_ally_is_it);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case oddball_message_enemy_is_it:
	{
		player_datum *message_player = player_get(message_data);

		format = user_interface_global_string_get(_string_name_is_it);
		usnzprintf(buffer, buffer_size, format, message_player->name);
		break;
	}
	case oddball_message_you_have_the_ball:
		format = user_interface_global_string_get(_string_you_have_the_ball);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case oddball_message_ally_has_the_ball:
		format = user_interface_global_string_get(_string_an_ally_has_the_ball);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case oddball_message_enemy_has_the_ball:
	{
		player_datum *message_player = player_get(message_data);

		format = user_interface_global_string_get(_string_name_has_the_ball);
		usnzprintf(buffer, buffer_size, format, message_player->name);
		break;
	}
	case oddball_message_enemy_has_the_ball_tick:
	case oddball_message_ally_has_the_ball_tick:
	case oddball_message_you_have_the_ball_tick:
	{
		player_datum *message_player = player_get(message_data);
		long seconds = oddball_globals.team_score[message_player->team_index];

		seconds /= TICKS_PER_SECOND;

		if (message == oddball_message_you_have_the_ball_tick)
		{
			wchar_t *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			format = user_interface_global_string_get(_string_place_score_seconds);
			usnzprintf(buffer, buffer_size, format, place_name, seconds);
		}
		else if (message == oddball_message_ally_has_the_ball_tick)
		{
			format = user_interface_global_string_get(_string_ally_name_has_the_ball_score_seconds);
			usnzprintf(buffer, buffer_size, format, message_player->name, seconds);
		}
		else if (message == oddball_message_enemy_has_the_ball_tick)
		{
			format = user_interface_global_string_get(_string_enemy_name_has_the_ball_score_seconds);
			usnzprintf(buffer, buffer_size, format, message_player->name, seconds);
		}
		break;
	}
	default:
		handled = false;
		break;
	}

	return handled;
}

static void oddball_engine_prespawn_player_update(long player_index)
{
}

static bool oddball_weapon_pickup(long weapon_index, long player_index)
{
	bool allow_pick_up = true;
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 926, weapon_is_flag(weapon_index));

	if (oddball_ball_transfer_by_killing())
	{
		game_show_score_you_ally_enemy(player_index, oddball_message_you_have_the_ball, oddball_message_ally_has_the_ball, oddball_message_enemy_has_the_ball, player_index);
	}
	else
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			allow_pick_up = !unit_has_weapon_with_flag(player->unit_index, _object_mask_unit);

			if (allow_pick_up)
			{
				SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag, true);
			}
		}
	}

	return allow_pick_up;
}

static void oddball_weapon_drop(long weapon_index)
{
	match_assert(THIS_FILE, 952, weapon_is_flag(weapon_index));
}

static long oddball_get_score(long player_index, get_score_type get_score_type)
{
	long score;
	player_datum *player = player_get(player_index);

	if (get_score_type == _get_score_team)
	{
		score = oddball_globals.team_score[player->team_index];
	}
	else
	{
		score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];
	}

	return score;
}

static bool oddball_ball_transfer_by_killing(void)
{
	bool result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_magic:
	case _oddball_terminator:
		result = true;
		break;
	default:
		result = false;
		break;
	}

	return result;
}

static bool accumulate_score_by_time(void)
{
	bool result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_terminator:
		result = false;
		break;
	default:
		result = true;
		break;
	}

	return result;
}

static bool terminator_scoring_rules(void)
{
	bool result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_terminator:
		result = true;
		break;
	default:
		result = false;
		break;
	}

	return result;
}

static bool oddball_test_flag(long flag)
{
	bool result = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		result = terminator_scoring_rules();
		break;
	}

	return result;
}

static bool oddball_test_trait(long player_index, long trait)
{
	bool result = false;

	if (trait != _game_trait_none)
	{
		if (player_has_ball(player_index))
		{
			result = trait == game_engine_get_variant()->game_engine_variant.oddball.trait_with_ball;
		}
		else
		{
			result = trait == game_engine_get_variant()->game_engine_variant.oddball.trait_without_ball;
		}
	}

	return result;
}

static wchar_t *oddball_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	long score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];

	if (terminator_scoring_rules())
	{
		usnzprintf(text_buffer, buffer_size, L"%d", score);
	}
	else
	{
		ticks_to_unicode_time_string(score, buffer_size, text_buffer);
	}

	return text_buffer;
}

static wchar_t *oddball_get_score_header_string(long buffer_size, wchar_t *text_buffer)
{
	long string_index;
	wchar_t const *string;

	if (terminator_scoring_rules())
	{
		string_index = _string_score;
	}
	else
	{
		string_index = _string_time;
	}

	string = user_interface_global_string_get((word)string_index);

	ustrnzcpy(text_buffer, string, buffer_size);

	return text_buffer;
}

static wchar_t *oddball_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer)
{
	long score = oddball_globals.team_score[team_index];

	if (terminator_scoring_rules())
	{
		usnzprintf(text_buffer, buffer_size, L"%d", score);
	}
	else
	{
		ticks_to_unicode_time_string(score, buffer_size, text_buffer);
	}

	return text_buffer;
}
