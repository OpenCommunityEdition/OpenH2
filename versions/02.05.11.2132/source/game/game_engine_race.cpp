/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_race.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface_utilities.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine_race.cpp"

enum
{
	MAXIMUM_RACE_FLAGS = 32,
	MAXIMUM_SPAWNED_RACE_VEHICLES = 8,
	MAXIMUM_DELETED_RACE_VEHICLES = 32
};

enum
{
	race_message_you_completed_a_lap = 30,
	race_message_ally_completed_a_lap,
	race_message_enemy_completed_a_lap,
	race_message_you_touched_a_flag_rally,
	race_message_ally_touched_a_flag_rally,
	race_message_enemy_touched_a_flag_rally,
	race_message_new_best_lap_time
};

/* ---------- types */

struct race_globals_type
{
	unsigned long lap_completed_value;
	long first_flag[MAXIMUM_MULTIPLAYER_PLAYERS];
	unsigned long lap_bit_vector[MAXIMUM_MULTIPLAYER_PLAYERS];
	long rally_flag;
	long team_laps[MAXIMUM_MULTIPLAYER_PLAYERS];
	long vehicle_sound_timeout;
	bool vehicles_have_been_added;
};

/* ---------- prototypes */

static bool race_engine_initialize_for_new_map(void);
static void race_engine_dispose_from_old_map(void);
static void race_engine_player_added(long player_index);
static void race_engine_game_ending(void);
static void race_engine_game_starting(void);
static void race_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics);
static void race_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void race_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void race_engine_pregame_post_rasterize(void);
static void race_engine_post_rasterize(void);
static long new_rally_flag(long old_flag);
static void race_engine_player_update(long player_index);
static void race_touch_flag(long player_index, long netgame_flag_index);
static void race_complete_lap(long player_index);
static bool can_touch_team(long player_index, long team_index);
static void race_engine_weapon_update(long weapon_index, weapon_datum *weapon);
static void race_engine_update(void);
static void delete_all_vehicles(void);
static void create_race_vehicles(void);
static long find_closest_vehicle(real_point3d const *point, long *ignore_these, long ignore_these_count);
static long race_get_vehicle_to_spawn(long vehicle_number);
static bool race_team_can_win_game(long team_index);
static void build_player_speeds(void);
static void race_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void race_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
static bool race_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static void race_engine_prespawn_player_update(long player_index);
static bool race_goal_matches_player(long player_index, long goal_index);
static long count_bits_32(long value);
static long race_engine_get_score(long player_index, get_score_type get_score_type);
static wchar_t *race_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
static wchar_t *race_get_score_header_string(long buffer_size, wchar_t *text_buffer);
static wchar_t *race_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer);
static long race_engine_did_player_win(long player_index);
static real race_engine_starting_location_rating(long player_index, scenario_player *starting_location);

/* ---------- globals */

game_engine race_engine =
{
	"race",
	_game_engine_race,
	race_engine_initialize_for_new_map,
	race_engine_dispose_from_old_map,
	race_engine_player_added,
	race_engine_game_ending,
	race_engine_game_starting,
	race_engine_statistics_append,
	race_engine_handle_client_message,
	race_engine_handle_server_message,
	race_engine_pregame_post_rasterize,
	race_engine_post_rasterize,
	race_engine_player_update,
	race_engine_weapon_update,
	NULL,                                            /* weapon_pickup */
	NULL,                                            /* weapon_drop */
	race_engine_update,
	race_engine_get_score,
	race_get_score_string,
	race_get_score_header_string,
	race_get_team_score_string,
	NULL,                                            /* allow_pick_up */
	race_engine_player_damaged_player,
	race_engine_player_killed_player,
	race_engine_display_score,
	race_engine_starting_location_rating,
	race_engine_prespawn_player_update,
	NULL,                                            /* postspawn_player_update */
	NULL,                                            /* game_engine_player_get_team_index */
	race_goal_matches_player,
	NULL,                                            /* game_engine_test_flag */
	NULL,                                            /* game_engine_test_trait */
	race_engine_did_player_win
};

static race_globals_type race_globals;

/* ---------- code */

void race_flags_make_unique(void)
{
	scenario *scenario = global_scenario_get();
	unsigned long used_flags = 0;
	short netgame_flag_index;

	match_assert(THIS_FILE, 338, MAXIMUM_RACE_FLAGS <= 32);

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track && flag->team_index >= 0 && flag->team_index < MAXIMUM_RACE_FLAGS)
		{
			if (TEST_FLAG(used_flags, flag->team_index))
			{
				long itr;

				for (itr = 0; itr < MAXIMUM_RACE_FLAGS; itr++)
				{
					if (!TEST_FLAG(used_flags, itr))
					{
						SET_FLAG(used_flags, flag->team_index, true);
						break;
					}
				}

				flag->team_index = (short)itr;
			}
			else
			{
				SET_FLAG(used_flags, flag->team_index, true);
			}
		}
	}
}

static bool race_engine_initialize_for_new_map(void)
{
	long first_flag = MAXIMUM_RACE_FLAGS;
	scenario *scenario = global_scenario_get();
	long flag_index;

	race_flags_make_unique();
	race_globals.vehicles_have_been_added = false;
	csmemset(&race_globals, 0, sizeof(race_globals));
	timeout_for_endgame_sound = TICKS_PER_SECOND;

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track)
		{
			if (flag->team_index >= MAXIMUM_RACE_FLAGS)
			{
				error(_error_silent, "one of the netgameflags that defines the track was out of the legal range 0..%d", MAXIMUM_RACE_FLAGS);
			}
			else
			{
				first_flag = MIN(first_flag, flag->team_index);
				SET_FLAG(race_globals.lap_completed_value, flag->team_index, true);
			}
		}
	}

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		race_globals.rally_flag = new_rally_flag(NONE);
	}
	else
	{
		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_normal)
		{
			for (long player_index = 0; player_index < MAXIMUM_MULTIPLAYER_PLAYERS; player_index++)
			{
				race_globals.first_flag[player_index] = first_flag;
			}
		}
		else
		{
			for (long player_index = 0; player_index < MAXIMUM_MULTIPLAYER_PLAYERS; player_index++)
			{
				race_globals.first_flag[player_index] = NONE;
			}
		}
	}

	return true;
}

static void race_engine_dispose_from_old_map(void)
{
}

static void race_engine_player_added(long player_index)
{
	player_datum *player = player_get(player_index);

	player->multiplayer.special = 0;
}

static void race_engine_game_ending(void)
{
}

static void race_engine_game_starting(void)
{
	scenario *scenario = global_scenario_get();

	for (long flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track && flag->team_index >= 0 && flag->team_index < MAXIMUM_RACE_FLAGS)
		{
			real vertical_offset = 0.0f;

			game_engine_set_goal_position(flag->team_index, &flag->position, vertical_offset, "flag_blue", NONE, NONE, NONE);
		}
	}
}

static void race_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics)
{
}

static void race_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void race_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void race_engine_pregame_post_rasterize(void)
{
}

static void race_engine_post_rasterize(void)
{
}

static long new_rally_flag(long old_flag)
{
	long new_flag = NONE;
	long netgame_flag_index;
	scenario *scenario = global_scenario_get();
	long count = count_bits_32(race_globals.lap_completed_value);

	if (old_flag != NONE)
	{
		count--;
	}

	match_assert(THIS_FILE, 688, count > 0);
	count = _random_range(get_global_random_seed_address(), THIS_FILE, 689, 0, (short)count);

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track && flag->team_index != old_flag)
		{
			if (count == 0)
			{
				new_flag = flag->team_index;
				break;
			}

			count--;
		}
	}

	match_assert(THIS_FILE, 709, new_flag != NONE);

	return new_flag;
}

static void race_engine_player_update(long player_index)
{
	player_datum *player = player_get(player_index);

	game_engine_state_message(player_index, game_engine_message_show_score, player_index);

	if (player->unit_index != NONE && game_engine_can_score())
	{
		unit_datum *unit = unit_get(player->unit_index);
		long flag_index;

		if (unit->object.parent_object_index != NONE)
		{
			unit_datum *vehicle = unit_get(unit->object.parent_object_index);
			real distance = 2.5f;

			flag_index = find_netgame_flag(&vehicle->object.bounding_sphere_center, distance, 0.0f, _netgame_flag_race_track, NONE);
		}
		else
		{
			real distance = 1.5f;
			real height_delta = 0.6f;

			flag_index = find_netgame_flag(&unit->object.bounding_sphere_center, distance, height_delta, _netgame_flag_race_track, NONE);
		}

		if (flag_index != NONE)
		{
			race_touch_flag(player_index, flag_index);
		}
	}
}

static void race_touch_flag(long player_index, long netgame_flag_index)
{
	scenario *scenario = global_scenario_get();
	scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);
	long team_index = netgame_flag->team_index;

	if (can_touch_team(player_index, team_index))
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer);

		if (race_globals.first_flag[absolute_player_index] == NONE)
		{
			match_assert(THIS_FILE, 732, _race_type_normal != game_engine_get_variant()->game_engine_variant.race.race_type);
			race_globals.first_flag[absolute_player_index] = netgame_flag->team_index;
		}

		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			race_complete_lap(player_index);
			race_globals.rally_flag = new_rally_flag(race_globals.rally_flag);
		}
		else
		{
			unsigned long *lap_bit_vector = &race_globals.lap_bit_vector[absolute_player_index];

			if (*lap_bit_vector == race_globals.lap_completed_value)
			{
				race_complete_lap(player_index);
			}
			else
			{
				match_assert(THIS_FILE, 754, !TEST_FLAG(*lap_bit_vector, team_index));
				SET_FLAG(*lap_bit_vector, team_index, true);
				match_assert(THIS_FILE, 758, !(*lap_bit_vector & ~race_globals.lap_completed_value));
			}
		}
	}
}

static void race_complete_lap(long player_index)
{
	player_datum *player = player_get(player_index);
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	long current_lap_time = game_time_get() - player->multiplayer.special;
	c_data_iterator<player_datum> iterator;
	long team_laps;

	race_globals.lap_bit_vector[player_absolute_index] = 0;
	game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
	player->statistics.multiplayer_statistics.race_statistics.last_lap_time = (short)current_lap_time;

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		game_show_score_you_ally_enemy(player_index, race_message_you_touched_a_flag_rally, race_message_ally_touched_a_flag_rally, race_message_enemy_completed_a_lap, player_index);
	}
	else
	{
		game_show_score_you_ally_enemy(player_index, race_message_you_completed_a_lap, race_message_ally_completed_a_lap, race_message_enemy_completed_a_lap, player_index);
	}

	if (player->statistics.multiplayer_statistics.race_statistics.laps == 0)
	{
		player->statistics.multiplayer_statistics.race_statistics.best_lap_time = (short)current_lap_time;
	}
	else if (current_lap_time < player->statistics.multiplayer_statistics.race_statistics.best_lap_time)
	{
		player->statistics.multiplayer_statistics.race_statistics.best_lap_time = (short)current_lap_time;
		if (game_engine_get_variant()->game_engine_variant.race.race_type != _race_type_flag_rally)
		{
			game_show_score_extended(player_index, race_message_new_best_lap_time, player_index);
		}
	}

	player->statistics.multiplayer_statistics.race_statistics.laps += 1;
	player->multiplayer.special = game_time_get();
	team_laps = player->statistics.multiplayer_statistics.race_statistics.laps;

	if (game_engine_get_variant()->game_engine_variant.race.team_scoring == _race_team_scoring_accumulate)
	{
		team_laps = 0;
	}

	iterator.begin(player_data);

	while (iterator.next())
	{
		player_datum *other_player = iterator.get_datum();

		if (player->team_index == other_player->team_index)
		{
			long laps = other_player->statistics.multiplayer_statistics.race_statistics.laps;

			switch (game_engine_get_variant()->game_engine_variant.race.team_scoring)
			{
			case _race_team_scoring_min:
				team_laps = MIN(team_laps, laps);
				break;
			case _race_team_scoring_max:
				team_laps = MAX(team_laps, laps);
				break;
			case _race_team_scoring_accumulate:
				team_laps += laps;
				break;
			default:
				match_unreachable(THIS_FILE, 592);
				break;
			}
		}
	}

	if (team_laps > race_globals.team_laps[player->team_index])
	{
		race_globals.team_laps[player->team_index] = team_laps;
	}

	if (race_globals.team_laps[player->team_index] >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		game_engine_end_game();
	}
}

static bool can_touch_team(long player_index, long team_index)
{
	player_datum *player = player_get(player_index);
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool result = true;
	unsigned long flags_remaining = race_globals.lap_completed_value & ~race_globals.lap_bit_vector[absolute_player_index];

	if (team_index >= MAXIMUM_RACE_FLAGS)
	{
		result = false;
	}
	else if (player->statistics.multiplayer_statistics.race_statistics.laps >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		result = false;
	}
	else if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		result = race_globals.rally_flag == team_index;
	}
	else if (race_globals.lap_bit_vector[absolute_player_index] == race_globals.lap_completed_value)
	{
		result = team_index == race_globals.first_flag[absolute_player_index];
	}
	else if (!TEST_FLAG(flags_remaining, team_index))
	{
		result = false;
	}
	else if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_normal)
	{
		long itr;

		for (itr = 0; itr < MAXIMUM_RACE_FLAGS; itr++)
		{
			if (itr == team_index)
			{
				result = true;
				break;
			}

			if (TEST_FLAG(flags_remaining, itr))
			{
				result = false;
				break;
			}
		}

		match_assert(THIS_FILE, 658, itr < MAXIMUM_RACE_FLAGS);
	}
	else
	{
		result = true;
	}

	return result;
}

static void race_engine_weapon_update(long weapon_index, weapon_datum *weapon)
{
}

static void race_engine_update(void)
{
	if (game_time_get() == 2)
	{
		delete_all_vehicles();
		create_race_vehicles();
		game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_race : _multiplayer_sound_race);

		if (race_globals.vehicles_have_been_added)
		{
			switch (game_engine_get_variant()->universal_variant.vehicle_set)
			{
			case _game_engine_vehicles_default:
				game_engine_play_multiplayer_sound(_multiplayer_sound_warthog);
				game_engine_play_multiplayer_sound(_multiplayer_sound_ghost);
				game_engine_play_multiplayer_sound(_multiplayer_sound_scorpion);
				break;
			case _game_engine_vehicles_warthog:
				game_engine_play_multiplayer_sound(_multiplayer_sound_warthog);
				break;
			case _game_engine_vehicles_ghost:
				game_engine_play_multiplayer_sound(_multiplayer_sound_ghost);
				break;
			case _game_engine_vehicles_tank:
				game_engine_play_multiplayer_sound(_multiplayer_sound_scorpion);
				break;
			}
		}
	}

	if (game_engine_has_teams())
	{
		if (!race_team_can_win_game(0))
		{
			game_engine_end_game();
		}

		if (!race_team_can_win_game(1))
		{
			game_engine_end_game();
		}
	}

	build_player_speeds();
}

static void delete_all_vehicles(void)
{
	c_object_iterator<object_datum> iterator;
	long object_indices[MAXIMUM_DELETED_RACE_VEHICLES];
	long vehicle_count = 0;

	iterator.begin(_object_mask_vehicle, 0);

	while (iterator.next())
	{
		if (vehicle_count < MAXIMUM_DELETED_RACE_VEHICLES)
		{
			object_indices[vehicle_count] = iterator.get_index();
			vehicle_count++;
		}
	}

	for (long vehicle_index = 0; vehicle_index < vehicle_count; vehicle_index++)
	{
		object_delete(object_indices[vehicle_index]);
	}
}

static void create_race_vehicles(void)
{
	scenario *scenario = global_scenario_get();
	long vehicles[MAXIMUM_SPAWNED_RACE_VEHICLES] = { NONE };
	c_data_iterator<player_datum> iterator;
	long flag_count = 0;
	long vehicle_number;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		unit_datum *unit = player->unit_index != NONE ? unit_get(player->unit_index) : NULL;
		long flag_index;

		if (flag_count == NUMBEROF(vehicles))
		{
			break;
		}

		if (unit)
		{
			flag_index = find_closest_vehicle(&unit->object.position, vehicles, flag_count);
		}
		else
		{
			flag_index = find_closest_vehicle(NULL, vehicles, flag_count);
		}

		if (flag_index == NONE)
		{
			break;
		}

		vehicles[flag_count++] = flag_index;
	}

	for (vehicle_number = 0; vehicle_number < flag_count; vehicle_number++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, vehicles[vehicle_number], scenario_netgame_flag);
		long definition_index = race_get_vehicle_to_spawn(vehicle_number);
		object_placement_data placement_data;
		long vehicle_index;

		if (definition_index != NONE)
		{
			object_placement_data_new(&placement_data, definition_index, NONE);
			placement_data.position = netgame_flag->position;
			vector3d_from_angle(&placement_data.forward, netgame_flag->facing);
			vehicle_index = object_new(&placement_data);
			race_globals.vehicles_have_been_added = true;
		}
	}
}

static long find_closest_vehicle(real_point3d const *point, long *ignore_these, long ignore_these_count)
{
	real closest_dist = 1000000.0f;
	long closest_vehicle = NONE;
	long ignore_index;
	scenario *scenario = global_scenario_get();
	long netgame_flag_index;

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);

		if (netgame_flag->type == _netgame_flag_race_vehicle)
		{
			bool ignore = false;
			real dist;

			for (ignore_index = 0; ignore_index < ignore_these_count; ignore_index++)
			{
				if (netgame_flag_index == ignore_these[ignore_index])
				{
					ignore = true;
					break;
				}
			}

			if (ignore)
			{
				continue;
			}

			if (!point)
			{
				return netgame_flag_index;
			}

			dist = distance_squared3d(point, &netgame_flag->position);
			if (dist < closest_dist)
			{
				closest_dist = dist;
				closest_vehicle = netgame_flag_index;
			}
		}
	}

	return closest_vehicle;
}

static long race_get_vehicle_to_spawn(long vehicle_number)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_multiplayer_information *multiplayer_information = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information);
	tag_reference *warthog = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_warthog, tag_reference);
	tag_reference *ghost = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_ghost, tag_reference);
	tag_reference *tank = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_scorpion, tag_reference);
	long vehicle_definition_index = NONE;

	switch (game_engine_get_variant()->universal_variant.vehicle_set)
	{
	case _game_engine_vehicles_default:
		if (vehicle_number == 0)
		{
			vehicle_definition_index = warthog->index;
		}
		else if (vehicle_number == 1)
		{
			vehicle_definition_index = tank->index;
		}
		else if (vehicle_number < 6)
		{
			vehicle_definition_index = ghost->index;
		}
		break;
	case _game_engine_vehicles_warthog:
		vehicle_definition_index = vehicle_number < 4 ? warthog->index : NONE;
		break;
	case _game_engine_vehicles_ghost:
		vehicle_definition_index = vehicle_number < 8 ? ghost->index : NONE;
		break;
	case _game_engine_vehicles_tank:
		vehicle_definition_index = vehicle_number < 4 ? tank->index : NONE;
		break;
	}

	return vehicle_definition_index;
}

static bool race_team_can_win_game(long team_index)
{
	bool can_win = true;

	if (game_engine_get_variant()->game_engine_variant.race.team_scoring == _race_team_scoring_min)
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			if (player->team_index == team_index &&
				player->statistics.multiplayer_statistics.race_statistics.laps < game_engine_get_variant()->universal_variant.score_to_win &&
				(game_engine_player_is_out_of_lives(iterator.get_index()) || player->quit_out_of_game))
			{
				can_win = false;
			}
		}
	}

	return can_win;
}

static void build_player_speeds(void)
{
	c_data_iterator<player_datum> player_iterator;
	player_datum *player;
	long maximum_laps = 0;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player = player_iterator.get_datum();

		maximum_laps = MAX(maximum_laps, player->statistics.multiplayer_statistics.race_statistics.laps);
	}

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player = player_iterator.get_datum();

		real speed_multiplier = 1.0f;
		long laps_behind = maximum_laps - player->statistics.multiplayer_statistics.race_statistics.laps;

		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			laps_behind /= 3;
		}

		if (laps_behind >= 2)
		{
			speed_multiplier = 1.2f;
		}
		else if (laps_behind >= 1)
		{
			speed_multiplier = 1.1f;
		}

		player->multiplayer.speed_multiplier = speed_multiplier;
	}
}

static void race_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

static void race_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
}

static bool race_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	player_datum *player = NULL;
	bool handled = true;
	wchar_t const *format;

	switch (message)
	{
	case game_engine_message_show_score:
	case race_message_you_completed_a_lap:
	case race_message_ally_completed_a_lap:
	case race_message_enemy_completed_a_lap:
	case race_message_ally_touched_a_flag_rally:
	case race_message_enemy_touched_a_flag_rally:
	case race_message_new_best_lap_time:
		player = player_get(message_data);
		break;
	}

	switch (message)
	{
	case race_message_you_touched_a_flag_rally:
		format = user_interface_global_string_get(_string_you_scored_a_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case race_message_ally_touched_a_flag_rally:
		format = user_interface_global_string_get(_string_ally_name_scored_a_flag);
		usnzprintf(buffer, buffer_size, format, player->name);
		break;
	case race_message_enemy_touched_a_flag_rally:
		format = user_interface_global_string_get(_string_enemy_name_scored_a_flag);
		usnzprintf(buffer, buffer_size, format, player->name);
		break;
	case race_message_you_completed_a_lap:
	{
		long last_lap_time = player_get(message_data)->statistics.multiplayer_statistics.race_statistics.last_lap_time;
		real last_lap_time_seconds = (real)last_lap_time / TICKS_PER_SECOND;

		format = user_interface_global_string_get(_string_you_completed_lap_n_in_x_seconds);
		usnzprintf(buffer, buffer_size, format, player->statistics.multiplayer_statistics.race_statistics.laps + 1, last_lap_time_seconds);
		break;
	}
	case race_message_ally_completed_a_lap:
		format = user_interface_global_string_get(_string_ally_name_completed_a_lap_n);
		usnzprintf(buffer, buffer_size, format, player->name, player->statistics.multiplayer_statistics.race_statistics.laps + 1);
		break;
	case race_message_enemy_completed_a_lap:
		format = user_interface_global_string_get(_string_enemy_name_completed_a_lap);
		usnzprintf(buffer, buffer_size, format, player->name, player->statistics.multiplayer_statistics.race_statistics.laps);
		break;
	case race_message_new_best_lap_time:
	{
		long best_lap_time = player_get(message_data)->statistics.multiplayer_statistics.race_statistics.best_lap_time;
		real best_lap_time_seconds = (real)best_lap_time / TICKS_PER_SECOND;

		format = user_interface_global_string_get(_string_new_best_lap_time_x);
		usnzprintf(buffer, buffer_size, format, best_lap_time_seconds);
		break;
	}
	case game_engine_message_show_score:
		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			if (player->statistics.multiplayer_statistics.race_statistics.laps == 1)
			{
				format = user_interface_global_string_get(_string_name_1_flag);
				usnzprintf(buffer, buffer_size, format, get_place_name(game_engine_get_place(player_index, _get_score_team)));
			}
			else
			{
				format = user_interface_global_string_get(_string_name_n_flags);
				usnzprintf(buffer, buffer_size, format, get_place_name(game_engine_get_place(player_index, _get_score_team)), player->statistics.multiplayer_statistics.race_statistics.laps);
			}
		}
		else
		{
			if (player->statistics.multiplayer_statistics.race_statistics.laps + 1 > game_engine_get_variant()->universal_variant.score_to_win)
			{
				format = user_interface_global_string_get(_string_name_all_laps_complete);
				usnzprintf(buffer, buffer_size, format, get_place_name(game_engine_get_place(player_index, _get_score_team)));
			}
			else
			{
				format = user_interface_global_string_get(_string_name_lap_n_of_total);
				usnzprintf(buffer, buffer_size, format, get_place_name(game_engine_get_place(player_index, _get_score_team)), player->statistics.multiplayer_statistics.race_statistics.laps + 1, game_engine_get_variant()->universal_variant.score_to_win);
			}
		}
		break;
	default:
		handled = false;
		break;
	}

	return handled;
}

static void race_engine_prespawn_player_update(long player_index)
{
}

static bool race_goal_matches_player(long player_index, long goal_index)
{
	bool result = false;

	if (!TEST_FLAG(race_globals.lap_completed_value, goal_index))
	{
		match_assert(THIS_FILE, 1094, !"race goal matches player called on an invalid goal");
	}
	else
	{
		result = can_touch_team(player_index, goal_index);
	}

	return result;
}

static long count_bits_32(long value)
{
	long bit_count = 0;
	long i;

	for (i = 0; i < 32; i++)
	{
		if (TEST_FLAG(value, i))
		{
			bit_count++;
		}
	}

	return bit_count;
}

static long race_engine_get_score(long player_index, get_score_type get_score_type)
{
	player_datum *player = player_get(player_index);
	long score;

	if (get_score_type == _get_score_team)
	{
		score = race_globals.team_laps[player->team_index];
	}
	else
	{
		long team_index = player->team_index;
		long laps_completed = player->statistics.multiplayer_statistics.race_statistics.laps;
		long flag_count = count_bits_32(race_globals.lap_bit_vector[team_index]);

		score = laps_completed * (MAXIMUM_RACE_FLAGS + 1) + flag_count;
	}

	return score;
}

static wchar_t *race_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	player_datum *player = player_get(player_index);

	usnzprintf(text_buffer, buffer_size, L"%d", player->statistics.multiplayer_statistics.race_statistics.laps);

	return text_buffer;
}

static wchar_t *race_get_score_header_string(long buffer_size, wchar_t *text_buffer)
{
	long string_index;
	wchar_t const *string;

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		string_index = _string_flags;
	}
	else
	{
		string_index = _string_laps;
	}

	string = user_interface_global_string_get((word)string_index);
	ustrnzcpy(text_buffer, string, buffer_size);

	return text_buffer;
}

static wchar_t *race_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer)
{
	usnzprintf(text_buffer, buffer_size, L"%d", race_globals.team_laps[team_index]);

	return text_buffer;
}

static long race_engine_did_player_win(long player_index)
{
	long result;

	if (game_engine_has_teams())
	{
		player_datum *player = player_get(player_index);
		bool can_team_win[2];

		can_team_win[0] = race_team_can_win_game(0);
		can_team_win[1] = race_team_can_win_game(1);

		if (can_team_win[0] != can_team_win[1])
		{
			if (can_team_win[player->team_index])
			{
				result = true;
			}
			else
			{
				result = false;
			}
		}
		else if (!can_team_win[0])
		{
			match_assert(THIS_FILE, 1204, !can_team_win[1]);
			result = NONE;
		}
		else
		{
			result = game_engine_did_player_win_default(player_index);
		}
	}
	else
	{
		result = game_engine_did_player_win_default(player_index);
	}

	return result;
}

static real race_engine_starting_location_rating(long player_index, scenario_player *starting_location)
{
	scenario *scenario = global_scenario_get();
	real rating = 1.0f;

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_normal)
	{
		player_datum *player = player_get(player_index);

		if (player->statistics.deaths == 0)
		{
			real radius = 15.0f;
			long flag_index = find_netgame_flag(&starting_location->position, radius, 0.0f, _netgame_flag_race_track, 0);

			if (flag_index == NONE)
			{
				rating = 1.0f;
			}
			else
			{
				scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, scenario_netgame_flag);
				real distance = distance_squared3d(&netgame_flag->position, &starting_location->position);

				distance = PIN(distance, 1.0f, radius);
				rating = radius * radius / distance;
				match_assert(THIS_FILE, 1248, rating >= 1.f);
				rating *= rating;
				rating *= rating;
			}
		}
	}

	return rating;
}
