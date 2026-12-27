/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_king.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface_utilities.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine_king.cpp"

enum
{
	MAXIMUM_HILL_POINTS = 12,
	MAXIMUM_KING_HILLS = 64
};

enum
{
	king_message_enemy_on_the_hill = 30,
	king_message_ally_on_the_hill,
	king_message_you_are_on_the_hill
};

/* king_globals_type.hill_state */
enum
{
	king_hill_uncontrolled = 0,
	king_hill_controlled,
	king_hill_controlled_red,
	king_hill_controlled_blue,
	king_hill_contested
};

/* ---------- types */

struct king_globals_type
{
	long score[MAXIMUM_MULTIPLAYER_PLAYERS];
	long score_tick[MAXIMUM_MULTIPLAYER_PLAYERS];
	bool on_the_hill[MAXIMUM_MULTIPLAYER_PLAYERS];
	long hill_point_count;
	real_point3d hill_points[MAXIMUM_HILL_POINTS];
	real_point2d convex_hull[MAXIMUM_HILL_POINTS];
	real_point3d hill_center;
	long hill_state;
	long hill_controlled_count;
	long hill_previous_controller;
	real hill_top;
	real hill_bottom;
	long hill_id;
	long hill_timer;
};

/* ---------- prototypes */

static bool king_engine_initialize_for_new_map(void);
static void find_hill(void);
static void point3d_to_point2d(long count, real_point3d *src, real_point2d *dst);
static void king_engine_dispose_from_old_map(void);
static void king_engine_player_added(long player_index);
static void king_engine_game_ending(void);
static void king_engine_game_starting(void);
static void king_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics);
static void king_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void king_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void king_engine_pregame_post_rasterize(void);
static void king_engine_post_rasterize(void);
static void king_engine_player_update(long player_index);
static bool player_inside_hill(long player_index);
static void king_engine_update(void);
static long find_next_hill(long hill_id);
static void king_calculate_hill_state(void);
static void king_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void king_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
static bool king_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static void king_engine_prespawn_player_update(long player_index);
static long king_get_score(long player_index, get_score_type get_score_type);
static wchar_t *king_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
static wchar_t *king_get_score_header_string(long buffer_size, wchar_t *text_buffer);
static wchar_t *king_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer);
static bool king_engine_goal_matches_player(long player_index, long goal_index);

/* ---------- globals */

game_engine king_engine =
{
	"king",
	_game_engine_king,
	king_engine_initialize_for_new_map,
	king_engine_dispose_from_old_map,
	king_engine_player_added,
	king_engine_game_ending,
	king_engine_game_starting,
	king_engine_statistics_append,
	king_engine_handle_client_message,
	king_engine_handle_server_message,
	king_engine_pregame_post_rasterize,
	king_engine_post_rasterize,
	king_engine_player_update,
	NULL,                                            /* weapon_update */
	NULL,                                            /* weapon_pickup */
	NULL,                                            /* weapon_drop */
	king_engine_update,
	king_get_score,
	king_get_score_string,
	king_get_score_header_string,
	king_get_team_score_string,
	NULL,                                            /* allow_pick_up */
	king_engine_player_damaged_player,
	king_engine_player_killed_player,
	king_engine_display_score,
	NULL,                                            /* starting_location_rating */
	king_engine_prespawn_player_update,
	NULL,                                            /* postspawn_player_update */
	NULL,                                            /* game_engine_player_get_team_index */
	king_engine_goal_matches_player,
	NULL,                                            /* game_engine_test_flag */
	NULL,                                            /* game_engine_test_trait */
	NULL                                             /* game_engine_did_player_win */
};

real_rgb_color global_default_animation_colors[4];
real global_default_animation_values[4];

static real king_hill_color1_delta[4] = { 0.0f, 0.0075f, 0.005f, 0.01f };
static real king_hill_color0_delta[4] = { 0.0f, 0.01f, 0.005f, 0.0075f };
static real_argb_color king_hill_color0 = { 1.0f, 0.0f, 1.0f, 0.0f };
static real_argb_color king_hill_color1 = { 1.0f, 0.0f, 0.0f, 1.0f };
static king_globals_type king_globals;
static short king_engine_num_hills;
static short king_engine_hills[MAXIMUM_KING_HILLS];

/* ---------- code */

static bool king_engine_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_get();
	short netgame_flag_index;

	csmemset(&king_globals, 0, sizeof(king_globals));
	king_engine_num_hills = 0;

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);
		short index;
		bool already_found = false;

		if (netgame_flag->type != _netgame_flag_hill)
		{
			continue;
		}

		for (index = 0; index < king_engine_num_hills; index++)
		{
			if (king_engine_hills[index] == netgame_flag->team_index)
			{
				already_found = true;
				break;
			}
		}

		if (already_found)
		{
			continue;
		}

		king_engine_hills[king_engine_num_hills] = netgame_flag->team_index;
		king_engine_num_hills++;
	}

	king_globals.hill_id = 0;
	king_globals.hill_timer = TICKS_PER_MINUTE;
	king_globals.hill_previous_controller = NONE;
	king_globals.hill_state = king_hill_uncontrolled;
	find_hill();
	match_assert(THIS_FILE, 335, king_globals.hill_point_count != 0);

	render_dynamic_quad_initialize();

	return true;
}

static void find_hill(void)
{
	scenario *scenario = global_scenario_get();
	long hill_flag_indicies[MAXIMUM_HILL_POINTS];
	real_point2d hill_points_2d[MAXIMUM_HILL_POINTS];
	real_point3d hill_points_3d[MAXIMUM_HILL_POINTS];
	short hull_indices[MAXIMUM_HILL_POINTS];
	long itr;
	long hull_count;
	long count;

	king_globals.hill_point_count = count = find_netgame_flags(NULL, 0.0f, 0.0f, _netgame_flag_hill, (short)king_globals.hill_id, MAXIMUM_HILL_POINTS, hill_flag_indicies);

	if (count == 0)
	{
	}
	else
	{
		for (itr = 0; itr < count; itr++)
		{
			scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, hill_flag_indicies[itr], scenario_netgame_flag);

			match_assert(THIS_FILE, 217, NULL != flag);

			hill_points_3d[itr] = flag->position;
		}

		if (count == 1)
		{
			hill_points_3d[3] = hill_points_3d[2] = hill_points_3d[1] = hill_points_3d[0];
			hill_points_3d[0].x += -1.0f;
			hill_points_3d[0].y += -1.0f;
			hill_points_3d[1].x += 1.0f;
			hill_points_3d[1].y += -1.0f;
			hill_points_3d[2].x += -1.0f;
			hill_points_3d[2].y += 1.0f;
			hill_points_3d[3].x += 1.0f;
			hill_points_3d[3].y += 1.0f;
			count = 4;
		}

		point3d_to_point2d(count, hill_points_3d, hill_points_2d);
		hull_count = convex_hull2d((short)count, hill_points_2d, hull_indices);

		for (itr = 0; itr < hull_count; itr++)
		{
			short hull_index = hull_indices[itr];

			king_globals.hill_points[itr] = hill_points_3d[hull_index];
			king_globals.convex_hull[itr] = hill_points_2d[hull_index];
		}

		king_globals.hill_point_count = hull_count;
		{
			real_point3d min_point;
			real_point3d max_point;

			min_point = king_globals.hill_points[0];
			max_point = king_globals.hill_points[0];

			for (itr = 0; itr < king_globals.hill_point_count; itr++)
			{
				min_point.x = MIN(min_point.x, king_globals.hill_points[itr].x);
				min_point.y = MIN(min_point.y, king_globals.hill_points[itr].y);
				min_point.z = MIN(min_point.z, king_globals.hill_points[itr].z);
				max_point.x = MAX(max_point.x, king_globals.hill_points[itr].x);
				max_point.y = MAX(max_point.y, king_globals.hill_points[itr].y);
				max_point.z = MAX(max_point.z, king_globals.hill_points[itr].z);
			}

			king_globals.hill_bottom = min_point.z - 0.1f;
			king_globals.hill_top = max_point.z + 0.8f;
			king_globals.hill_center.x = (min_point.x + max_point.x) / 2.0f;
			king_globals.hill_center.y = (min_point.y + max_point.y) / 2.0f;
			king_globals.hill_center.z = (min_point.z + max_point.z) / 2.0f;
		}
	}
}

static void point3d_to_point2d(long count, real_point3d *src, real_point2d *dst)
{
	long index;

	for (index = 0; index < count; index++)
	{
		dst[index].x = src[index].x;
		dst[index].y = src[index].y;
	}
}

static void king_engine_dispose_from_old_map(void)
{
}

static void king_engine_player_added(long player_index)
{
}

static void king_engine_game_ending(void)
{
}

static void king_engine_game_starting(void)
{
	game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_king : _multiplayer_sound_king);
}

static void king_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics)
{
}

static void king_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void king_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void king_engine_pregame_post_rasterize(void)
{
}

static void king_engine_post_rasterize(void)
{
	real_point3d *hill_points = king_globals.hill_points;
	long point_count = king_globals.hill_point_count;
	long point_index;

	for (point_index = 0; point_index < point_count; point_index++)
	{
		long next_point_index = point_index + 1 == point_count ? 0 : point_index + 1;
		real_point3d render_points[4];

		render_points[0] = render_points[1] = hill_points[point_index];
		render_points[2] = render_points[3] = hill_points[next_point_index];
		render_points[1].z += 0.8f;
		render_points[2].z += 0.8f;

		rasterizer_debug_line_shaded(&render_points[0], &render_points[1], &king_hill_color0, &king_hill_color1);
		rasterizer_debug_line_shaded(&render_points[1], &render_points[2], &king_hill_color0, &king_hill_color1);
		rasterizer_debug_line_shaded(&render_points[2], &render_points[3], &king_hill_color0, &king_hill_color1);
		rasterizer_debug_line_shaded(&render_points[3], &render_points[0], &king_hill_color0, &king_hill_color1);

		for (next_point_index = 0; next_point_index < NUMBEROF(king_hill_color0.n); next_point_index++)
		{
			king_hill_color0.n[next_point_index] += king_hill_color0_delta[next_point_index];
			king_hill_color1.n[next_point_index] += king_hill_color1_delta[next_point_index];

			if (king_hill_color0.n[next_point_index] > 1.0f)
			{
				king_hill_color0.n[next_point_index] = 1.0f;
				king_hill_color0_delta[next_point_index] *= -1.0f;
			}
			else if (king_hill_color0.n[next_point_index] < 0.0f)
			{
				king_hill_color0.n[next_point_index] = 0.0f;
				king_hill_color0_delta[next_point_index] *= -1.0f;
			}

			if (king_hill_color1.n[next_point_index] > 1.0f)
			{
				king_hill_color1.n[next_point_index] = 1.0f;
				king_hill_color1_delta[next_point_index] *= -1.0f;
			}
			else if (king_hill_color1.n[next_point_index] < 0.0f)
			{
				king_hill_color1.n[next_point_index] = 0.0f;
				king_hill_color1_delta[next_point_index] *= -1.0f;
			}
		}
	}
}

static void king_engine_player_update(long player_index)
{
	player_datum *player = player_get(player_index);
	long unit_index;
	unit_datum *unit;

	game_engine_state_message(player_index, NONE, NONE);
	king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = false;

	unit_index = player->unit_index;
	if (unit_index == NONE)
	{
		return;
	}

	unit = unit_get(unit_index);
	if (game_engine_can_score() && player_inside_hill(player_index))
	{
		king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = true;
		player->statistics.multiplayer_statistics.king_statistics.time_on_hill++;

		if (king_globals.score_tick[player->team_index] < game_time_get())
		{
			long maximum_score;
			long current_score;

			king_globals.score[player->team_index]++;
			king_globals.score_tick[player->team_index] = game_time_get();
			maximum_score = game_engine_get_variant()->universal_variant.score_to_win * SECONDS_PER_MINUTE * TICKS_PER_SECOND;
			current_score = king_globals.score[player->team_index];

			if (maximum_score - current_score == 30 * TICKS_PER_SECOND)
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

			if (maximum_score - current_score == 60 * TICKS_PER_SECOND)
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

			{
				long ticks = king_globals.score[player->team_index];
				long interval = 5 * TICKS_PER_SECOND;

				if (ticks > 0 && ticks % interval == 0 && ticks < maximum_score)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
				}
			}

			if (current_score >= maximum_score)
			{
				game_engine_end_game();
			}
		}

		game_engine_state_message(player_index, king_message_you_are_on_the_hill, player_index);
	}
}

static bool player_inside_hill(long player_index)
{
	bool inside = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			real_point3d *position = &unit->object.bounding_sphere_center;

			if (position->z >= king_globals.hill_bottom && position->z <= king_globals.hill_top)
			{
				real_point2d point2d;

				point2d.x = position->x;
				point2d.y = position->y;
				inside = convex_hull2d_test_point((short)king_globals.hill_point_count, king_globals.convex_hull, &point2d, 0.0f);
			}
		}
	}

	return inside;
}

static void king_engine_update(void)
{
	if (game_engine_can_score() && game_engine_get_variant()->game_engine_variant.king.moving_hill && --king_globals.hill_timer == 0)
	{
		king_globals.hill_timer = TICKS_PER_MINUTE;

		while (true)
		{
			king_globals.hill_id = find_next_hill(king_globals.hill_id);
			find_hill();
			game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);

			if (king_globals.hill_point_count)
			{
				break;
			}

			error(_error_silent, "failed to find hill #%d most likely bad point placement", king_globals.hill_id);

			if (king_globals.hill_id == 0)
			{
				break;
			}
		}
	}

	if (king_globals.hill_point_count > 0)
	{
		real_point3d position = king_globals.hill_center;
		real vertical_offset = 0.0f;

		game_engine_set_goal_position(0, &position, vertical_offset, "crown_blue", NONE, NONE, NONE);
	}
	else
	{
		error(_error_silent, "FAILED TO FIND HILL");
	}

	king_calculate_hill_state();
}

static long find_next_hill(long hill_id)
{
	short start = _random_range(get_global_random_seed_address(), THIS_FILE, 179, 0, king_engine_num_hills);
	long next_hill;
	short hills_checked;

	for (hills_checked = 0; hills_checked < king_engine_num_hills; hills_checked++)
	{
		short hill_index = (hills_checked + start) % king_engine_num_hills;

		if (hill_id != king_engine_hills[hill_index])
		{
			next_hill = king_engine_hills[hill_index];
			break;
		}
	}

	return next_hill;
}

static void king_calculate_hill_state(void)
{
	if (game_engine_has_teams())
	{
		long red_count = 0;
		long blue_count = 0;
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index())])
			{
				player->team_index ? blue_count++ : red_count++;
			}
		}

		if (blue_count && red_count)
		{
			king_globals.hill_state = king_hill_contested;

			if (king_globals.hill_controlled_count > 10 * TICKS_PER_SECOND)
			{
				game_engine_play_multiplayer_sound(_multiplayer_sound_hill_contested);
			}

			king_globals.hill_controlled_count = 0;
		}
		else if (blue_count)
		{
			if (king_globals.hill_state == king_hill_controlled_blue)
			{
				king_globals.hill_controlled_count++;
			}
			else
			{
				king_globals.hill_controlled_count = 0;
			}

			king_globals.hill_state = king_hill_controlled_blue;
		}
		else if (red_count)
		{
			if (king_globals.hill_state == king_hill_controlled_red)
			{
				king_globals.hill_controlled_count++;
			}
			else
			{
				king_globals.hill_controlled_count = 0;
			}

			king_globals.hill_state = king_hill_controlled_red;
		}
		else
		{
			king_globals.hill_state = king_hill_uncontrolled;
			king_globals.hill_controlled_count = 0;
		}

		if (king_globals.hill_controlled_count == 10 * TICKS_PER_SECOND)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_hill_controlled);
		}
	}
	else
	{
		long number_of_players = 0;
		long controller;
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			if (king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index())])
			{
				controller = player_iterator.get_index();
				number_of_players++;
			}
		}

		if (number_of_players > 1)
		{
			king_globals.hill_state = king_hill_contested;

			if (king_globals.hill_controlled_count > 10 * TICKS_PER_SECOND)
			{
				game_engine_play_multiplayer_sound(_multiplayer_sound_hill_contested);
			}

			king_globals.hill_controlled_count = 0;
			king_globals.hill_previous_controller = NONE;
		}
		else if (number_of_players)
		{
			if (king_globals.hill_state == king_hill_controlled && controller == king_globals.hill_previous_controller)
			{
				king_globals.hill_controlled_count++;
			}
			else
			{
				king_globals.hill_controlled_count = 0;
				king_globals.hill_previous_controller = controller;
			}

			king_globals.hill_state = king_hill_controlled;
		}
		else
		{
			king_globals.hill_state = king_hill_uncontrolled;
			king_globals.hill_controlled_count = 0;
			king_globals.hill_previous_controller = NONE;
		}

		if (king_globals.hill_controlled_count == 10 * TICKS_PER_SECOND)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_hill_controlled);
		}
	}
}

static void king_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

static void king_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
}

static bool king_engine_display_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	bool handled = true;

	switch (message)
	{
	case king_message_enemy_on_the_hill:
	case king_message_ally_on_the_hill:
	case king_message_you_are_on_the_hill:
	{
		player_datum *message_player = player_get(message_data);
		wchar_t const *format;
		long seconds = king_globals.score[message_player->team_index];

		seconds /= TICKS_PER_SECOND;

		if (message == king_message_you_are_on_the_hill)
		{
			wchar_t *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			format = user_interface_global_string_get(_string_place_score_seconds);
			usnzprintf(buffer, buffer_size, format, place_name, seconds);
		}
		else if (message == king_message_ally_on_the_hill)
		{
			format = user_interface_global_string_get(_string_ally_name_is_on_the_hill_score_seconds);
			usnzprintf(buffer, buffer_size, format, message_player->name, seconds);
		}
		else if (message == king_message_enemy_on_the_hill)
		{
			format = user_interface_global_string_get(_string_enemy_name_is_on_the_hill_score_seconds);
			usnzprintf(buffer, buffer_size, format, message_player->name, seconds);
		}
		else
		{
			match_unreachable(THIS_FILE, 947);
		}
		break;
	}
	default:
		handled = false;
		break;
	}

	return handled;
}

static void king_engine_prespawn_player_update(long player_index)
{
}

static long king_get_score(long player_index, get_score_type get_score_type)
{
	player_datum *player = player_get(player_index);
	long result;

	if (get_score_type == _get_score_individual)
	{
		result = player->statistics.multiplayer_statistics.king_statistics.time_on_hill;
	}
	else
	{
		result = king_globals.score[player->team_index];
	}

	return result;
}

void render_dynamic_quad_initialize(void)
{
	long index;

	for (index = 0; index < (long)NUMBEROF(global_default_animation_colors); index++)
	{
		global_default_animation_colors[index] = *global_real_rgb_white;
	}

	for (index = 0; index < (long)NUMBEROF(global_default_animation_values); index++)
	{
		global_default_animation_values[index] = 0.0f;
	}
}

void render_dynamic_quad(model_vertex_uncompressed *verts, long shader_index, render_lighting const *lighting, render_animation const *animation, real u_scale, real v_scale)
{
}

static wchar_t *king_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	player_datum *player = player_get(player_index);
	long score = player->statistics.multiplayer_statistics.king_statistics.time_on_hill;

	ticks_to_unicode_time_string(score, buffer_size, text_buffer);

	return text_buffer;
}

static wchar_t *king_get_score_header_string(long buffer_size, wchar_t *text_buffer)
{
	wchar_t const *string = user_interface_global_string_get(_string_time);

	ustrnzcpy(text_buffer, string, buffer_size);

	return text_buffer;
}

static wchar_t *king_get_team_score_string(long team_index, long buffer_size, wchar_t *text_buffer)
{
	long score = king_globals.score[team_index];

	ticks_to_unicode_time_string(score, buffer_size, text_buffer);

	return text_buffer;
}

static bool king_engine_goal_matches_player(long player_index, long goal_index)
{
	bool result = !king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];

	return result;
}
