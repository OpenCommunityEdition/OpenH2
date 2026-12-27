/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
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
#include "units/unit_action_system.h"
#include "units/units.h"

#include "cseries/cseries_platform.h"
#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine_ctf.cpp"

enum
{
	NUMBER_OF_CTF_TEAMS = 2
};

enum
{
	ctf_message_score = 30,
	ctf_message_you_scored,
	ctf_message_enemy_scored,
	ctf_message_good_guys_scored,
	ctf_message_you_have_the_flag,
	ctf_message_you_returned_the_flag,
	ctf_message_enemy_has_the_flag,
	ctf_message_enemy_has_the_flag_tick,
	ctf_message_enemy_returned_the_flag,
	ctf_message_good_guys_have_the_flag,
	ctf_message_good_guys_returned_the_flag,
	ctf_message_your_flag_was_returned,
	ctf_message_enemy_flag_was_returned,
	ctf_message_time_expired,
	ctf_message_you_are_on_attack,
	ctf_message_you_are_on_defense
};

/* ---------- macros */

#define OTHER_TEAM(team_index) (((team_index) + 1) % NUMBER_OF_CTF_TEAMS)

/* ---------- types */

struct ctf_globals_type
{
	scenario_netgame_flag *flags[NUMBER_OF_CTF_TEAMS];
	long weapon_index[NUMBER_OF_CTF_TEAMS];
	long score[NUMBER_OF_CTF_TEAMS];
	long score_to_win;
	bool flag_warning[NUMBER_OF_CTF_TEAMS];
	long flag_warning_time_in_ticks[NUMBER_OF_CTF_TEAMS];
	long flag_swap_timer;
	long non_deterministic_next_flag_failure_time;
};

/* ---------- prototypes */

static bool ctf_engine_initialize_for_new_map(void);
static void ctf_engine_dispose_from_old_map(void);
static void ctf_engine_player_added(long player_index);
static void ctf_engine_game_ending(void);
static void ctf_engine_game_starting(void);
static void create_the_flag(long team_index);
static long create_the_flag_at_position(real_point3d *position);
static void ctf_single_flag_what_is_up_message(long flag_team_index);
static void ctf_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics);
static void ctf_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void ctf_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void ctf_engine_pregame_post_rasterize(void);
static void ctf_engine_post_rasterize(void);
static void ctf_engine_player_update(long player_index);
static void player_reset_flag(long player_index, long weapon_index);
static void weapon_reset_flag(long weapon_index);
static void player_score(long player_index, long team_index);
static bool in_scoring_range(real_point3d *location, real distance, long team_index);
static void ctf_flag_failure_sound(long player_index);
static void ctf_engine_weapon_update(long weapon_index, weapon_datum *weapon);
static long get_player_with_this_flag(long weapon_index);
static void ctf_engine_update(void);
static bool ctf_engine_allow_pick_up(long unit_index, long item_index);
static void ctf_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void ctf_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
static bool ctf_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static void ctf_engine_prespawn_player_update(long player_index);
static void ctf_state_message_update_warning(long team_index);
static void ctf_sound_update_warning(long team_index);
static void ctf_set_flag_warning(long team_index, bool warning);
static bool ctf_weapon_pickup(long weapon_index, long player_index);
static void ctf_weapon_drop(long weapon_index);
static long ctf_get_score(long player_index, get_score_type get_score_type);
static bool ctf_test_flag(long flag);
static wchar_t *ctf_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
static wchar_t *ctf_get_score_header_string(long buffer_size, wchar_t *text_buffer);
static wchar_t *ctf_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer);
static real ctf_engine_starting_location_rating(long player_index, scenario_player *starting_location);

/* ---------- globals */

game_engine ctf_engine =
{
	"ctf",
	_game_engine_ctf,
	ctf_engine_initialize_for_new_map,
	ctf_engine_dispose_from_old_map,
	ctf_engine_player_added,
	ctf_engine_game_ending,
	ctf_engine_game_starting,
	ctf_engine_statistics_append,
	ctf_engine_handle_client_message,
	ctf_engine_handle_server_message,
	ctf_engine_pregame_post_rasterize,
	ctf_engine_post_rasterize,
	ctf_engine_player_update,
	ctf_engine_weapon_update,
	ctf_weapon_pickup,
	ctf_weapon_drop,
	ctf_engine_update,
	ctf_get_score,
	ctf_get_score_string,
	ctf_get_score_header_string,
	ctf_get_team_score_string,
	ctf_engine_allow_pick_up,
	ctf_engine_player_damaged_player,
	ctf_engine_player_killed_player,
	ctf_engine_display_score,
	ctf_engine_starting_location_rating,
	ctf_engine_prespawn_player_update,
	NULL,                                            /* postspawn_player_update */
	NULL,                                            /* game_engine_player_get_team_index */
	NULL,                                            /* goal_matches_player */
	ctf_test_flag,
	NULL,                                            /* game_engine_test_trait */
	NULL                                             /* game_engine_did_player_win */
};

static ctf_globals_type ctf_globals;

/* ---------- code */

void stefans_soccer_hack(long object_index, damage_data *damage)
{
}

static bool ctf_engine_initialize_for_new_map(void)
{
	scenario *scenario;
	long team_index;

	if (!game_engine_get_variant()->universal_variant.teams)
	{
		error(_error_silent, "ctf started up without teams");
	}

	csmemset(&ctf_globals, 0, sizeof(ctf_globals));
	ctf_globals.weapon_index[0] = NONE;
	ctf_globals.weapon_index[1] = NONE;
	timeout_for_endgame_sound = 2 * TICKS_PER_SECOND;
	ctf_globals.score_to_win = game_engine_get_variant()->universal_variant.score_to_win;
	scenario = global_scenario_get();

	for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
	{
		long flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_ctf_flag, (short)team_index);
		long flag_team_index;

		ctf_globals.score[team_index] = 0;
		flag_team_index = team_index;

		if (game_engine_get_variant()->game_engine_variant.ctf.assault)
		{
			flag_team_index = OTHER_TEAM(flag_team_index);
		}

		ctf_globals.flags[flag_team_index] = NULL;

		if (flag_index != NONE)
		{
			ctf_globals.flags[flag_team_index] = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, scenario_netgame_flag);
		}

		if (!ctf_globals.flags[flag_team_index])
		{
			error(_error_silent, "failed to find one of the ctf flags");
		}
	}

	{
		struct scenario *scenario = global_scenario_get();
		short starting_location_index;

		for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
		{
			scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, scenario_player);

			if (starting_location->team_index != _multiplayer_team_red && starting_location->team_index != _multiplayer_team_blue)
			{
				error(_error_silent, "NETGAME_FLAG_WARNING starting location %d bad team index %d", starting_location_index, starting_location->team_index);
				continue;
			}

			match_assert(THIS_FILE, 349, 4 == (sizeof(starting_location->game_type) / sizeof(starting_location->game_type[0])));

			if (match_game_type(_game_engine_ctf, 4, starting_location->game_type))
			{
				bool assault = game_engine_get_variant()->game_engine_variant.ctf.assault;
				bool too_close = false;
				long location_team_index = starting_location->team_index % NUMBER_OF_CTF_TEAMS;
				long other_team_index = OTHER_TEAM(location_team_index);
				real distance_to_own_flag = distance_squared3d(&ctf_globals.flags[location_team_index]->position, &starting_location->position);
				real distance_to_enemy_flag = distance_squared3d(&ctf_globals.flags[other_team_index]->position, &starting_location->position);

				if (assault)
				{
					too_close = distance_to_own_flag < distance_to_enemy_flag;
				}
				else
				{
					too_close = distance_to_own_flag > distance_to_enemy_flag;
				}

				if (too_close)
				{
					error(_error_silent, "NETGAME_FLAG_WARNING starting location %d team %d, too close to enemy flag", starting_location_index, starting_location->team_index);
					starting_location->team_index = NUMBER_OF_CTF_TEAMS + 1;
				}
			}
		}
	}

	return true;
}

static void ctf_engine_dispose_from_old_map(void)
{
}

static void ctf_engine_player_added(long player_index)
{
}

static void ctf_engine_game_ending(void)
{
}

static void ctf_engine_game_starting(void)
{
	if (game_engine_get_variant()->game_engine_variant.ctf.single_flag_time > 0)
	{
		long flag_to_create = _random_range(get_global_random_seed_address(), THIS_FILE, 409, 0, NUMBER_OF_CTF_TEAMS);

		match_assert(THIS_FILE, 411, (flag_to_create >= 0) && (flag_to_create <= 1));
		create_the_flag(flag_to_create);
		ctf_single_flag_what_is_up_message(flag_to_create);
		ctf_globals.flag_swap_timer = game_engine_get_variant()->game_engine_variant.ctf.single_flag_time;
	}
	else
	{
		long team_index;

		for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
		{
			create_the_flag(team_index);
		}
	}

	game_engine_play_multiplayer_sound(_multiplayer_sound_ctf);
}

static void create_the_flag(long team_index)
{
	if (ctf_globals.flags[team_index])
	{
		weapon_datum *weapon;
		long weapon_index = create_the_flag_at_position(&ctf_globals.flags[team_index]->position);

		match_assert(THIS_FILE, 254, NONE != weapon_index);

		if (weapon_index == NONE)
		{
			error(_error_silent, "failed to create the flag");
		}
		else
		{
			weapon = weapon_get(weapon_index);
			weapon->object.owner_team_index = (short)team_index;
			ctf_globals.weapon_index[team_index] = weapon_index;
		}
	}
}

static long create_the_flag_at_position(real_point3d *position)
{
	object_placement_data placement_data;
	long definition_index = get_flag_definition_index();
	long object_index = NONE;

	object_placement_data_new(&placement_data, definition_index, NONE);
	placement_data.position = *position;
	object_index = object_new(&placement_data);
	object_set_automatic_deactivation(object_index, false);
	OutputDebugString("created a flag");

	return object_index;
}

static void ctf_single_flag_what_is_up_message(long flag_team_index)
{
	game_show_score_team(flag_team_index % NUMBER_OF_CTF_TEAMS, ctf_message_you_are_on_defense);
	game_show_score_team(OTHER_TEAM(flag_team_index), ctf_message_you_are_on_attack);
}

static void ctf_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics)
{
}

static void ctf_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void ctf_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void ctf_engine_pregame_post_rasterize(void)
{
}

static void ctf_engine_post_rasterize(void)
{
}

static void ctf_engine_player_update(long player_index)
{
	player_datum *player = player_get(player_index);
	long unit_index;
	unit_datum *unit;
	long weapon_index;
	weapon_datum *weapon;

	if (game_engine_player_has_flag(player_index))
	{
		game_engine_player_depower_active_camo(player_index);
	}

	unit_index = player->unit_index;

	if (unit_index == NONE)
	{
		return;
	}

	unit = unit_get(unit_index);

	if (unit->unit.current_weapon_index == NONE)
	{
		return;
	}

	weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];

	if (weapon_index == NONE)
	{
		return;
	}

	weapon = weapon_get(weapon_index);

	if (game_engine_can_score() && weapon_is_flag(weapon_index))
	{
		real scoring_distance = 1.0f;

		match_assert(THIS_FILE, 609, weapon->object.owner_team_index != player->team_index);

		if (in_scoring_range(&unit->object.position, scoring_distance, player->team_index))
		{
			bool can_score = true;

			if (game_engine_get_variant()->game_engine_variant.ctf.flag_at_home_to_score)
			{
				if (game_engine_get_variant()->game_engine_variant.ctf.single_flag_time)
				{
					can_score = true;
				}
				else
				{
					weapon_datum *flag = weapon_get(ctf_globals.weapon_index[player->team_index]);

					can_score = !TEST_FLAG(flag->weapon.flags, _weapon_multiplayer_flag);
				}
			}

			if (can_score)
			{
				player_score(player_index, player->team_index);
				player_reset_flag(player_index, weapon_index);

				if (game_engine_get_variant()->game_engine_variant.ctf.reset_on_capture)
				{
				}
			}
			else
			{
				ctf_flag_failure_sound(player_index);
			}
		}
	}
}

static void player_reset_flag(long player_index, long weapon_index)
{
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;

	match_assert(THIS_FILE, 494, NONE != unit_index);
	unit_action_submit(unit_index, _unit_action_weapon_drop);
	weapon_reset_flag(weapon_index);
}

static void weapon_reset_flag(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	ctf_set_flag_warning(weapon->object.owner_team_index, false);

	if (ctf_globals.flags[weapon->object.owner_team_index])
	{
		game_engine_flag_reset(weapon_index, &ctf_globals.flags[weapon->object.owner_team_index]->position);
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag, false);
	}
}

static void player_score(long player_index, long team_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 510, game_engine_can_score());
	match_assert(THIS_FILE, 511, NONE != player_index);
	match_assert(THIS_FILE, 512, NONE != team_index);

	ctf_globals.score[team_index]++;
	player->statistics.multiplayer_statistics.ctf_statistics.flag_scores++;
	game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_captured_flag : _multiplayer_sound_ctf_red_captured_flag);
	game_show_score_you_ally_enemy(player_index, ctf_message_you_scored, ctf_message_good_guys_scored, ctf_message_enemy_scored, player_index);
}

static bool in_scoring_range(real_point3d *location, real distance, long team_index)
{
	bool result = false;

	if (location && ctf_globals.flags[team_index])
	{
		if (distance_squared3d(location, &ctf_globals.flags[team_index]->position) < distance * distance)
		{
			result = true;
		}
	}

	return result;
}

static void ctf_flag_failure_sound(long player_index)
{
	long const flag_failure_sound_delay = 4 * TICKS_PER_SECOND;

	if (game_time_get() > ctf_globals.non_deterministic_next_flag_failure_time && player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_flag_failure);
			ctf_globals.non_deterministic_next_flag_failure_time = game_time_get() + flag_failure_sound_delay;
		}
	}
}

static void ctf_engine_weapon_update(long weapon_index, weapon_datum *weapon)
{
	long flag_reset_delay = 17 * TICKS_PER_SECOND;

	match_assert(THIS_FILE, 686, weapon_is_flag(weapon_index));

	if (game_engine_get_variant()->game_engine_variant.ctf.single_flag_time > 0)
	{
		if (ctf_globals.flag_swap_timer > 0)
		{
			ctf_globals.flag_swap_timer--;
		}

		if (ctf_globals.flag_swap_timer == 0 && !TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit))
		{
			game_show_score(NONE, ctf_message_time_expired);
			ctf_set_flag_warning(0, false);
			ctf_set_flag_warning(1, false);
			ctf_globals.weapon_index[weapon->object.owner_team_index] = NONE;
			game_engine_clear_goal_position(0);
			game_engine_clear_goal_position(1);
			weapon->object.owner_team_index = OTHER_TEAM(weapon->object.owner_team_index);
			game_engine_play_multiplayer_sound(weapon->object.owner_team_index ? _multiplayer_sound_red_team_ctf : _multiplayer_sound_blue_team_ctf);
			weapon_reset_flag(weapon_index);
			game_engine_clear_goal_position(2);
			game_engine_clear_goal_position(3);
			ctf_globals.flag_swap_timer = game_engine_get_variant()->game_engine_variant.ctf.single_flag_time;
			ctf_single_flag_what_is_up_message(weapon->object.owner_team_index);
		}
	}

	if ((unsigned long)(game_time_get() - weapon->item.last_owned_time) > flag_reset_delay && weapon_is_flag(weapon_index))
	{
		bool connected = TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit);
		bool attached = weapon->object.parent_object_index != NONE;

		if (connected && !attached)
		{
			long flag_team_index = weapon->object.owner_team_index;
			long enemy_team_index = OTHER_TEAM(weapon->object.owner_team_index);

			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag))
			{
				game_engine_play_multiplayer_sound(flag_team_index ? _multiplayer_sound_ctf_blue_returned_flag : _multiplayer_sound_ctf_red_returned_flag);
				ctf_set_flag_warning(weapon->object.owner_team_index, false);
				game_show_score_team(flag_team_index, ctf_message_your_flag_was_returned);
				game_show_score_team(enemy_team_index, ctf_message_enemy_flag_was_returned);
			}

			weapon_reset_flag(weapon_index);
		}
	}

	{
		long player_with_flag_index = get_player_with_this_flag(weapon_index);
		long team_index = weapon->object.owner_team_index;
		long flag_enemy_team = OTHER_TEAM(team_index);
		real vertical_offset = 0.0f;
		real_point3d position;

		item_get_position_even_if_in_inventory(weapon_index, &position);
		game_engine_set_goal_position((short)team_index, &position, vertical_offset, "flag_blue", NONE, (short)flag_enemy_team, player_with_flag_index);

		if (player_with_flag_index != NONE)
		{
			position = ctf_globals.flags[flag_enemy_team]->position;
			position.y += 0.5f;
			game_engine_set_goal_position((short)(team_index + 2), &position, vertical_offset, "default", player_with_flag_index, NONE, NONE);
		}
		else
		{
			game_engine_clear_goal_position((short)(team_index + 2));
		}
	}
}

static long get_player_with_this_flag(long weapon_index)
{
	c_data_iterator<player_datum> player_iterator;
	long player_index = NONE;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		long unit_index = player->unit_index;

		if (unit_index != NONE && unit_has_weapon(unit_index, weapon_index))
		{
			player_index = player_iterator.get_index();
			break;
		}
	}

	return player_index;
}

static void ctf_engine_update(void)
{
	long team_index;
	bool game_over = false;

	for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
	{
		if (ctf_globals.score[team_index] >= ctf_globals.score_to_win)
		{
			game_over = true;
		}
	}

	if (game_over)
	{
		game_engine_end_game();
	}

	ctf_state_message_update_warning(0);
	ctf_state_message_update_warning(1);
	ctf_sound_update_warning(0);
	ctf_sound_update_warning(1);
}

static bool ctf_engine_allow_pick_up(long unit_index, long item_index)
{
	bool result = true;
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE && item_index != NONE)
	{
		player_datum *player = player_get(player_index);
		weapon_datum *weapon = weapon_try_and_get(item_index);

		if (weapon && weapon_is_flag(item_index) && !TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag) && weapon->object.owner_team_index == player->team_index)
		{
			result = false;
		}
	}

	return result;
}

static void ctf_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

static void ctf_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
}

static bool ctf_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	player_datum *player = player_get(player_index);
	long team_index = player->team_index;
	long other_team_index = OTHER_TEAM(player->team_index);
	bool handled = true;
	wchar_t const *format;

	switch (message)
	{
	case ctf_message_score:
		format = user_interface_global_string_get(_string_red_team_score_blue_team_score);
		usnzprintf(buffer, buffer_size, format, ctf_globals.score[_multiplayer_team_red], ctf_globals.score[_multiplayer_team_blue]);
		break;
	case ctf_message_you_scored:
		format = user_interface_global_string_get(_string_you_scored_score_to_score);
		usnzprintf(buffer, buffer_size, format, ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_enemy_scored:
		format = user_interface_global_string_get(_string_enemy_scored_score_to_score);
		usnzprintf(buffer, buffer_size, format, ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_good_guys_scored:
		format = user_interface_global_string_get(_string_your_ally_scored_score_to_score);
		usnzprintf(buffer, buffer_size, format, ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_you_have_the_flag:
		usnzprintf(buffer, buffer_size, L"");
		break;
	case ctf_message_you_returned_the_flag:
		format = user_interface_global_string_get(_string_you_returned_the_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_enemy_has_the_flag:
	case ctf_message_enemy_has_the_flag_tick:
		format = user_interface_global_string_get(_string_the_enemy_has_your_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_enemy_returned_the_flag:
		format = user_interface_global_string_get(_string_the_enemy_returned_the_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_good_guys_have_the_flag:
		format = user_interface_global_string_get(_string_your_ally_has_the_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_good_guys_returned_the_flag:
		format = user_interface_global_string_get(_string_your_ally_returned_the_flag);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_your_flag_was_returned:
		format = user_interface_global_string_get(_string_your_flag_was_returned);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_enemy_flag_was_returned:
		format = user_interface_global_string_get(_string_the_enemys_flag_was_returned);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_time_expired:
		format = user_interface_global_string_get(_string_time_expired);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_you_are_on_attack:
		format = user_interface_global_string_get(_string_you_are_on_offense);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	case ctf_message_you_are_on_defense:
		format = user_interface_global_string_get(_string_you_are_on_defense);
		ustrnzcpy(buffer, format, buffer_size);
		break;
	default:
		handled = false;
		break;
	}

	return handled;
}

static void ctf_engine_prespawn_player_update(long player_index)
{
}

static void ctf_state_message_update_warning(long team_index)
{
}

static void ctf_sound_update_warning(long team_index)
{
	if (ctf_globals.flag_warning[team_index])
	{
		long flag_warning_delay = 20 * TICKS_PER_SECOND;

		if (ctf_globals.flag_warning_time_in_ticks[team_index] > flag_warning_delay)
		{
			game_engine_play_multiplayer_sound(team_index ? _multiplayer_sound_ctf_red_took_flag : _multiplayer_sound_ctf_blue_took_flag);
			ctf_globals.flag_warning_time_in_ticks[team_index] = 0;
		}

		ctf_globals.flag_warning_time_in_ticks[team_index]++;
	}
}

static void ctf_set_flag_warning(long team_index, bool warning)
{
	ctf_globals.flag_warning[team_index] = warning;
	ctf_globals.flag_warning_time_in_ticks[team_index] = 0;
	ctf_state_message_update_warning(team_index);
}

static bool ctf_weapon_pickup(long weapon_index, long player_index)
{
	bool allow_pick_up = true;
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 1067, weapon_is_flag(weapon_index));

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (weapon->object.owner_team_index == player->team_index)
		{
			if (!game_engine_get_variant()->game_engine_variant.ctf.flag_must_reset)
			{
				if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag) && game_engine_can_score())
				{
					ctf_set_flag_warning(weapon->object.owner_team_index, false);
					player->statistics.multiplayer_statistics.ctf_statistics.flag_returns++;
					game_show_score_you_ally_enemy(player_index, ctf_message_you_returned_the_flag, ctf_message_good_guys_returned_the_flag, ctf_message_enemy_returned_the_flag, player_index);
					game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_returned_flag : _multiplayer_sound_ctf_red_returned_flag);
				}

				weapon_reset_flag(weapon_index);
			}
			else if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag))
			{
				ctf_flag_failure_sound(player_index);
			}

			allow_pick_up = false;
		}
		else
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag))
			{
			}
			else if (game_engine_can_score())
			{
				player->statistics.multiplayer_statistics.ctf_statistics.flag_grabs++;

				if (game_engine_get_variant()->game_engine_variant.ctf.assault)
				{
				}
				else
				{
					game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_took_flag : _multiplayer_sound_ctf_red_took_flag);
					ctf_set_flag_warning(weapon->object.owner_team_index, true);
					game_show_score_you_ally_enemy(player_index, NONE, ctf_message_good_guys_have_the_flag, ctf_message_enemy_has_the_flag, player_index);
				}
			}

			SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag, true);
		}
	}

	return allow_pick_up;
}

static void ctf_weapon_drop(long weapon_index)
{
	match_assert(THIS_FILE, 1152, weapon_is_flag(weapon_index));
}

static long ctf_get_score(long player_index, get_score_type get_score_type)
{
	long score;
	player_datum *player = player_get(player_index);

	if (get_score_type == _get_score_individual)
	{
		score = player->statistics.multiplayer_statistics.ctf_statistics.flag_scores;
	}
	else
	{
		score = ctf_globals.score[player->team_index];
	}

	return score;
}

static bool ctf_test_flag(long flag)
{
	bool result = false;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		result = true;
		break;
	}

	return result;
}

static wchar_t *ctf_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	player_datum *player = player_get(player_index);

	usnzprintf(text_buffer, buffer_size, L"%d", player->statistics.multiplayer_statistics.ctf_statistics.flag_scores);

	return text_buffer;
}

static wchar_t *ctf_get_score_header_string(long buffer_size, wchar_t *text_buffer)
{
	wchar_t const *string = user_interface_global_string_get(_string_score);

	ustrnzcpy(text_buffer, string, buffer_size);

	return text_buffer;
}

static wchar_t *ctf_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer)
{
	usnzprintf(text_buffer, buffer_size, L"%d", ctf_globals.score[team_index]);

	return text_buffer;
}

static real ctf_engine_starting_location_rating(long player_index, scenario_player *starting_location)
{
	real rating = 1.0f;

	if (game_engine_get_variant()->game_engine_variant.ctf.assault)
	{
		player_datum *player = player_get(player_index);
		long team_index = player->team_index;
		long enemy_team_index = OTHER_TEAM(team_index);
		real distance = distance_squared3d(&starting_location->position, &ctf_globals.flags[enemy_team_index]->position);

		distance = PIN(distance, 0.5f, 10.0f);
		rating = 1.0f / distance;

		if (game_time_get() > TICKS_PER_SECOND)
		{
			if (distance > 1.0f)
			{
				rating = pow(rating, 0.33f);
			}

			rating = PIN(rating, 0.5f, 2.0f);
		}
	}

	return rating;
}
