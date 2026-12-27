/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_slayer.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface_utilities.h"
#include "math/random_math.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine_slayer.cpp"

#define KILL_PENALTY_RECOVERY_PER_TICK (1.0f / (5 * TICKS_PER_MINUTE))
#define DEATH_BONUS_RECOVERY_PER_TICK (1.0f / (50 * TICKS_PER_MINUTE))

enum
{
	slayer_message_new_target = 30
};

/* ---------- types */

struct slayer_globals_type
{
	long team_score[MAXIMUM_MULTIPLAYER_PLAYERS];
	long individual_score[MAXIMUM_MULTIPLAYER_PLAYERS];
};

/* ---------- prototypes */

static bool slayer_engine_initialize_for_new_map(void);
static void slayer_engine_dispose_from_old_map(void);
static void slayer_engine_player_added(long player_index);
static void slayer_engine_game_ending(void);
static void slayer_engine_game_starting(void);
static void slayer_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void slayer_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void slayer_engine_pregame_post_rasterize(void);
static void slayer_engine_post_rasterize(void);
static void slayer_engine_update(void);
static bool slayer_engine_allow_pick_up(long unit_index, long item_index);
static void slayer_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void slayer_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
static void find_next_target(long my_index);
static bool target_is_valid(long my_index, long old_target_index, long new_target_index);
static void slayer_engine_adjust_score(long player_index, long adjustment);
static bool slayer_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_length);
static void slayer_engine_prespawn_player_update(long player_index);
static void slayer_player_update(long player_index);
static long slayer_get_score(long player_index, get_score_type get_score_type);
static bool slayer_test_flag(long flag);
static wchar_t *slayer_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
static wchar_t *slayer_get_score_header_string(long buffer_size, wchar_t *text_buffer);
static wchar_t *slayer_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer);

/* ---------- globals */

game_engine slayer_engine =
{
	"slayer",
	_game_engine_slayer,
	slayer_engine_initialize_for_new_map,
	slayer_engine_dispose_from_old_map,
	slayer_engine_player_added,
	slayer_engine_game_ending,
	slayer_engine_game_starting,
	NULL,                                            /* statistics_append */
	slayer_engine_handle_client_message,
	slayer_engine_handle_server_message,
	slayer_engine_pregame_post_rasterize,
	slayer_engine_post_rasterize,
	slayer_player_update,
	NULL,                                            /* weapon_update */
	NULL,                                            /* weapon_pickup */
	NULL,                                            /* weapon_drop */
	slayer_engine_update,
	slayer_get_score,
	slayer_get_score_string,
	slayer_get_score_header_string,
	slayer_get_team_score_string,
	slayer_engine_allow_pick_up,
	slayer_engine_player_damaged_player,
	slayer_engine_player_killed_player,
	slayer_engine_display_score,
	NULL,                                            /* starting_location_rating */
	slayer_engine_prespawn_player_update,
	NULL,                                            /* postspawn_player_update */
	NULL,                                            /* game_engine_player_get_team_index */
	NULL,                                            /* goal_matches_player */
	slayer_test_flag,
	NULL,                                            /* game_engine_test_trait */
	NULL                                             /* game_engine_did_player_win */
};

static slayer_globals_type slayer_globals;

/* ---------- code */

static bool slayer_engine_initialize_for_new_map(void)
{
	csmemset(slayer_globals.team_score, 0, sizeof(slayer_globals.team_score));
	csmemset(slayer_globals.individual_score, 0, sizeof(slayer_globals.individual_score));

	return true;
}

static void slayer_engine_dispose_from_old_map(void)
{
}

static void slayer_engine_player_added(long player_index)
{
	player_datum *player = player_get(player_index);

	player->multiplayer.special = NONE;
}

static void slayer_engine_game_ending(void)
{
}

static void slayer_engine_game_starting(void)
{
	game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_slayer : _multiplayer_sound_slayer);
}

static void slayer_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void slayer_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void slayer_engine_pregame_post_rasterize(void)
{
}

static void slayer_engine_post_rasterize(void)
{
}

static void slayer_engine_update(void)
{
}

static bool slayer_engine_allow_pick_up(long unit_index, long item_index)
{
	return true;
}

static void slayer_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

void update_speed_for_score(long dead_player_index, long killing_player_index)
{
	real kill_speed_change = 0.02f;
	real fast_kill_speed_change = 0.15f;
	real min_multiplier = 0.9f;
	real death_speed_change = 0.1f;
	real slow_death_speed_change = 0.1f;
	real max_multiplier = 1.5f;
	player_datum *killing_player = player_get(killing_player_index);
	player_datum *dead_player = player_get(dead_player_index);

	if (!game_engine_get_variant()->game_engine_variant.slayer.no_kill_penalty)
	{
		killing_player->multiplayer.speed_multiplier -= kill_speed_change;

		if (killing_player->multiplayer.speed_multiplier >= 1.0f)
		{
			killing_player->multiplayer.speed_multiplier -= fast_kill_speed_change;
			killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, 1.0f);
		}

		killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, min_multiplier);
	}

	if (!game_engine_get_variant()->game_engine_variant.slayer.no_death_bonus)
	{
		dead_player->multiplayer.speed_multiplier += death_speed_change;

		if (dead_player->multiplayer.speed_multiplier <= 1.0f)
		{
			dead_player->multiplayer.speed_multiplier += slow_death_speed_change;
			dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, 1.0f);
		}

		dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, max_multiplier);
	}
}

static void slayer_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
	player_datum *dead_player = player_get(dead_player_index);

	if (dead_player->quit_out_of_game)
	{
		return;
	}

	if (killing_player_index != NONE)
	{
		player_datum *killing_player = player_get(killing_player_index);

		if (!friendly_fire)
		{
			update_speed_for_score(dead_player_index, killing_player_index);

			if (game_engine_get_variant()->game_engine_variant.slayer.kill_in_order)
			{
				if (killing_player->multiplayer.special == dead_player_index)
				{
					find_next_target(killing_player_index);
					slayer_engine_adjust_score(killing_player_index, 1);
				}
			}
			else
			{
				slayer_engine_adjust_score(killing_player_index, 1);
			}
		}
		else
		{
			slayer_engine_adjust_score(killing_player_index, -1);
		}
	}
}

static void find_next_target(long my_index)
{
	player_datum *me = player_get(my_index);
	long old_target_index = me->multiplayer.special;
	long next_target = NONE;
	c_data_iterator<player_datum> player_iterator;
	player_datum *player;
	long count = 0;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player = player_iterator.get_datum();

		if (target_is_valid(my_index, old_target_index, player_iterator.get_index()))
		{
			count++;
		}
	}

	if (count > 0)
	{
		count = _random_range(get_global_random_seed_address(), THIS_FILE, 174, 0, (short)count);
		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player = player_iterator.get_datum();

			if (target_is_valid(my_index, old_target_index, player_iterator.get_index()))
			{
				if (count == 0)
				{
					next_target = player_iterator.get_index();
					break;
				}

				count--;
			}
		}

		match_assert(THIS_FILE, 195, next_target != NONE);
	}

	me->multiplayer.special = next_target;

	if (me->multiplayer.special != NONE)
	{
		game_show_score_extended(my_index, slayer_message_new_target, me->multiplayer.special);
	}
}

static bool target_is_valid(long my_index, long old_target_index, long new_target_index)
{
	bool valid = false;
	player_datum *my_player = player_get(my_index);
	player_datum *new_target = player_get(new_target_index);

	if (new_target_index != my_index &&
		new_target_index != old_target_index &&
		new_target->team_index != my_player->team_index &&
		new_target->unit_index != NONE)
	{
		valid = true;
	}

	return valid;
}

static void slayer_engine_adjust_score(long player_index, long adjustment)
{
	player_datum *player = player_get(player_index);

	slayer_globals.team_score[player->team_index] += adjustment;
	slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] += adjustment;
}

static bool slayer_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_length)
{
	bool handled = true;
	player_datum *target = NULL;
	wchar_t const *format;

	switch (message)
	{
	case slayer_message_new_target:
	{
		wchar_t score_string[128];

		if (game_engine_get_variant()->universal_variant.teams)
		{
			format = user_interface_global_string_get(_string_n_team_n);
			usnzprintf(score_string, NUMBEROF(score_string), format, slayer_get_score(player_index, _get_score_individual), slayer_get_score(player_index, _get_score_team));
		}
		else
		{
			usnzprintf(score_string, NUMBEROF(score_string), L"%d", slayer_get_score(player_index, _get_score_individual));
		}

		target = player_get(message_data);
		break;
	}
	}

	switch (message)
	{
	case slayer_message_new_target:
		format = user_interface_global_string_get(_string_new_target_name);
		usnzprintf(buffer, buffer_length, format, target->name);
		break;
	case game_engine_message_show_score:
		if (game_engine_get_variant()->universal_variant.teams)
		{
			wchar_t *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			format = user_interface_global_string_get(_string_name_kills_score_n_team_score_of_max);
			usnzprintf(buffer, buffer_length, format, place_name, slayer_get_score(player_index, _get_score_individual), slayer_get_score(player_index, _get_score_team), game_engine_get_variant()->universal_variant.score_to_win);
		}
		else
		{
			wchar_t *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			format = user_interface_global_string_get(_string_name_kills_score_of_max);
			usnzprintf(buffer, buffer_length, format, place_name, slayer_get_score(player_index, _get_score_team), game_engine_get_variant()->universal_variant.score_to_win);
		}
		break;
	default:
		handled = false;
		break;
	}

	return handled;
}

static void slayer_engine_prespawn_player_update(long player_index)
{
}

static void slayer_player_update(long player_index)
{
	player_datum *player = player_get(player_index);

	if (game_engine_get_variant()->game_engine_variant.slayer.no_kill_penalty && player->multiplayer.speed_multiplier > 1.0f)
	{
		player->multiplayer.speed_multiplier -= KILL_PENALTY_RECOVERY_PER_TICK;
		player->multiplayer.speed_multiplier = MAX(player->multiplayer.speed_multiplier, 1.0f);
	}

	if (game_engine_get_variant()->game_engine_variant.slayer.no_death_bonus && player->multiplayer.speed_multiplier < 1.0f)
	{
		player->multiplayer.speed_multiplier += DEATH_BONUS_RECOVERY_PER_TICK;
		player->multiplayer.speed_multiplier = MIN(player->multiplayer.speed_multiplier, 1.0f);
	}

	if (game_engine_get_variant()->game_engine_variant.slayer.kill_in_order)
	{
		short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		match_assert(THIS_FILE, 500, (index >= 0) && (index < MAXIMUM_MULTIPLAYER_PLAYERS));

		game_engine_clear_goal_position(index);

		if (player->multiplayer.special != NONE)
		{
			player_datum *target_player = player_get(player->multiplayer.special);

			if (target_player->unit_index != NONE)
			{
				unit_datum *target_unit = unit_get(target_player->unit_index);
				real vertical_offset = 0.0f;

				game_engine_set_goal_position(index, &target_unit->object.bounding_sphere_center, vertical_offset, "target_blue", player_index, NONE, NONE);
			}
		}

		if (player->unit_index != NONE && player->multiplayer.special == NONE)
		{
			find_next_target(player_index);
		}

		if (player->multiplayer.special != NONE && game_engine_man_out(player->multiplayer.special))
		{
			find_next_target(player_index);
		}
	}

	if (slayer_get_score(player_index, _get_score_team) >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		game_engine_end_game();
	}
}

static long slayer_get_score(long player_index, get_score_type get_score_type)
{
	player_datum *player = player_get(player_index);
	long score;

	if (get_score_type == _get_score_team)
	{
		score = slayer_globals.team_score[player->team_index];
	}
	else
	{
		score = slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];
	}

	return score;
}

static bool slayer_test_flag(long flag)
{
	bool result = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		result = true;
		break;
	}

	return result;
}

static wchar_t *slayer_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	usnzprintf(text_buffer, buffer_size, L"%d", slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)]);

	return text_buffer;
}

static wchar_t *slayer_get_score_header_string(long buffer_size, wchar_t *text_buffer)
{
	wchar_t const *string = user_interface_global_string_get(_string_score);

	ustrnzcpy(text_buffer, string, buffer_size);

	return text_buffer;
}

static wchar_t *slayer_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer)
{
	usnzprintf(text_buffer, buffer_size, L"%d", slayer_globals.team_score[team_index]);

	return text_buffer;
}
