/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "effects/player_effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/hud_messaging.h"
#include "interface/hud_nav_points.h"
#include "interface/user_interface_utilities.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_features.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_engine.cpp"

/* statistic_buffer.place */
#define STATISTIC_BUFFER_PLACE_TIED_FLAG 0x80000000

enum
{
	MAXIMUM_TITLE_STRING_LENGTH = 80,

	TELEPORTER_COLLISION_TEST_FLAGS =
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_bipeds_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_skip_passthrough_bipeds_bit)
};

/* ---------- types */

struct s_builtin_variant
{
	char const *name;
	game_variant *(*build_variant)(game_variant *result);
};

/* ---------- prototypes */

static void initialize_player_multiplayer_data(long player_index);
static void game_engine_build_lighting(void);
static long adjust_score_for_ranking(long player_index, long score);
static void get_selected_color(real_argb_color *selected_color);
static void game_engine_post_rasterize_in_game(void);
static void internal_rasterize_target_name(long player_index);
static void game_engine_update_purge(void);
static bool can_delete_item(long item_index);
static void game_engine_update_weapons(void);
static void update_weapon_inventory(long weapon_index);
static void game_engine_update_item_spawn(void);
static long random_item(long item_collection_index);
static long item_collection_get_total(item_collection_definition *item_collection);
static long game_engine_get_type(void);
static void game_engine_update_player_no_shield(long player_index);
static void game_show_score_one_player(long player_index, long message, long message_data);
static void multiplayer_message(long player_index, long message, long message_data);
static bool multiplayer_message_internal(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static bool internal_rasterize_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size);
static bool game_engine_player_is_odd_man_out(long player_index);
static void handle_custom_starting_equipment(long unit_index, long *frag_count, long *plasma_count);
static void game_engine_update_teleporter(long player_index);
static real default_starting_location_rate_function(long player_index, scenario_player *starting_location);
static real game_engine_get_friendly_bonus(long player_index, scenario_player *starting_location);
static bool nearby_vehicle(long player_index, scenario_player *starting_location);
static bool goal_matches_player(player_datum *player, long player_index, long goal_index);
static bool game_engine_infinite_grenades_internal(void);
static bool is_place_tied(statistic_buffer *buffer);
static long place_get_position(statistic_buffer *buffer);
static statistic_buffer game_engine_get_player_place(long player_index);
static void game_engine_verify_current_map(void);
static void netgame_flag_verify_team_exists(short type, short team, char *string);
static void netgame_flag_verify_no_team_duplicates(short type, char *string);
static void netgame_flag_verify_team_range(short type, short min, short max, char *string);
static void netgame_verify_spawn_points(short game_type, short team, short count, char *string);
static void netgame_verify_equipment(short game_type, char *string);
static void game_engine_rasterize_in_game_score(long player_index, real alpha);
static void game_engine_generate_title_string(long player_index, wchar_t *const title_string);
static void rasterize_in_game_score_draw_line(wchar_t const *text, bool hilite, real_argb_color *color, int line);
static bool test_any_gamepad_button(long button_index);
static void game_engine_predict_resources(void);

/* ---------- globals */

_game_engine_globals game_engine_globals;
long timeout_for_endgame_sound;
netgame_goal global_goal[MAXIMUM_NETGAME_GOALS];

short debug_player_color = NONE;

s_builtin_variant g_builtin_variants[] =
{
	{ "slayer", build_game_variant_slayer },
	{ "slayer_pro", build_game_variant_slayer_pro },
	{ "elimination", build_game_variant_elimination },
	{ "phantoms", build_game_variant_phantoms },
	{ "endurance", build_game_variant_endurance },
	{ "rockets", build_game_variant_rockets },
	{ "snipers", build_game_variant_snipers },
	{ "team_slayer", build_game_variant_team_slayer },
	{ "oddball", build_game_variant_oddball },
	{ "team_oddball", build_game_variant_team_oddball },
	{ "reverse_tag", build_game_variant_reverse_tag },
	{ "accumulation", build_game_variant_accumulation },
	{ "juggernaut", build_game_variant_juggernaut },
	{ "stalker", build_game_variant_stalker },
	{ "king", build_game_variant_king },
	{ "king_pro", build_game_variant_king_pro },
	{ "crazy_king", build_game_variant_crazy_king },
	{ "team_king", build_game_variant_team_king },
	{ "ctf", build_game_variant_ctf },
	{ "ctf_pro", build_game_variant_ctf_pro },
	{ "invasion", build_game_variant_invasion },
	{ "iron_ctf", build_game_variant_iron_ctf },
	{ "race", build_game_variant_race },
	{ "rally", build_game_variant_rally },
	{ "team_race", build_game_variant_team_race },
	{ "team_rally", build_game_variant_team_rally }
};

/* ---------- code */

void game_engine_initialize(void)
{
	csmemset(&game_engine_globals, 0, sizeof(game_engine_globals));
}

void game_engine_dispose(void)
{
}

void game_engine_initialize_for_new_map(void)
{
	csmemset(&game_engine_globals, 0, sizeof(game_engine_globals));
	game_engine_globals.mode = game_engine_mode_active;
	game_engine_globals.variant = &game_options_get()->game_variant;
	match_assert(THIS_FILE, 0xD5, game_engine_globals.variant->game_engine_index>=0 && game_engine_globals.variant->game_engine_index<NUMBER_OF_GAME_ENGINES);
	game_engine_globals.engine = game_engines[game_engine_globals.variant->game_engine_index];

	if (game_engine_globals.engine)
	{
		game_engine_verify_current_map();
		game_engine_intialize_queued_sounds();
		csmemset(global_goal, 0, sizeof(global_goal));
		game_engine_globals.current_team_to_add = 0;
		timeout_for_endgame_sound = 0;

		if (game_engine_globals.engine->initialize && !game_engine_globals.engine->initialize())
		{
			error(_error_silent, "failed to initialize custom game engine for new map, reverting to default game engine");
			game_engine_globals.engine = NULL;
		}

		game_engine_predict_resources();
	}

	game_statistics_start();
}

void game_engine_dispose_from_old_map(void)
{
	if (game_engine_globals.engine)
	{
		if (game_engine_globals.engine->dispose_from_old_map)
		{
			game_engine_globals.engine->dispose_from_old_map();
		}

		game_engine_globals.engine = NULL;
	}
}

void game_engine_player_added(long player_index)
{
	initialize_player_multiplayer_data(player_index);

	if (game_engine_globals.engine)
	{
		player_datum *player = player_get(player_index);

		if (game_engine_globals.variant->universal_variant.teams)
		{
			if (!global_network_game_client_get())
			{
				player->team_index = (short)game_engine_globals.current_team_to_add;
				game_engine_globals.current_team_to_add = (game_engine_globals.current_team_to_add + 1) % 2;
			}
		}
		else
		{
			player->team_index = (short)game_engine_globals.current_team_to_add;
			game_engine_globals.current_team_to_add++;
		}

		game_show_score(player_index, game_engine_message_welcome);

		if (game_engine_globals.engine->player_added)
		{
			game_engine_globals.engine->player_added(player_index);
		}
	}
}

void game_engine_game_ending(void)
{
	if (game_engine_globals.engine && game_engine_globals.engine->game_ending)
	{
		game_engine_globals.engine->game_ending();
	}
}

void game_engine_game_starting(void)
{
	if (game_engine_globals.engine)
	{
		if (game_engine_globals.engine->game_starting)
		{
			game_engine_globals.engine->game_starting();
		}

		game_engine_build_lighting();
	}
}

long game_engine_get_team_score(long team_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->team_index == team_index)
		{
			return game_engine_globals.engine->get_score(player_iterator.get_index(), _get_score_team);
		}
	}

	return 0;
}

real linear_to_non_linear_alpha(real linear_alpha)
{
	real non_linear_alpha = pow(linear_alpha, 1.9f);

	return non_linear_alpha;
}

static void initialize_player_multiplayer_data(long player_index)
{
	player_datum *player = player_get(player_index);

	player->multiplayer.state_message = NONE;
	player->multiplayer.state_message_data = NONE;
	player->multiplayer.speed_multiplier = 1.0f;
	player->multiplayer.teleporter_index = NONE;
	player->multiplayer.player_display_index = NONE;
	csmemset(&player->statistics.multiplayer_statistics, 0, sizeof(long));
}

long players_in_game(void)
{
	long player_count = 0;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_count++;
	}

	return player_count;
}

bool multiple_teams_alive(void)
{
	bool result = false;

	if (players_in_game() <= 1)
	{
		return true;
	}
	else
	{
		long team_index = NONE;
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			long player_index = player_iterator.get_index();
			bool player_active;

			if (player->quit_out_of_game)
			{
				player_active = false;
			}
			else
			{
				player_active = player->unit_index != NONE || (!game_engine_player_is_odd_man_out(player_index) && !game_engine_player_is_out_of_lives(player_index));
			}

			if (player_active)
			{
				match_assert(THIS_FILE, 0x193, player->team_index != NONE);

				if (player->team_index != team_index)
				{
					if (team_index == NONE)
					{
						team_index = player->team_index;
					}
					else
					{
						result = true;
						break;
					}
				}
			}
		}
	}

	return result;
}

bool team_has_players(long team_index)
{
	bool result = false;

	if (players_in_game() <= 1)
	{
		result = true;
	}
	else
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			bool player_active;

			if (player->quit_out_of_game)
			{
				player_active = false;
			}
			else
			{
				player_active = player->unit_index != NONE || (!game_engine_player_is_odd_man_out(player_iterator.get_index()) && !game_engine_player_is_out_of_lives(player_iterator.get_index()));
			}

			if (player_active)
			{
				match_assert(THIS_FILE, 0x1CA, player->team_index != NONE);

				if (player->team_index == team_index)
				{
					result = true;
				}

				break;
			}
		}
	}

	return result;
}

bool game_engine_should_end_game(void)
{
	bool result = false;

	if (game_engine_globals.engine && !multiple_teams_alive())
	{
		result = true;
	}

	return result;
}

void game_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics)
{
	if (game_engine_globals.engine && game_engine_globals.engine->statistics_append)
	{
		game_engine_globals.engine->statistics_append(permanent_statistics, game_statistics);
	}
}

void game_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
	if (game_engine_globals.engine && game_engine_globals.engine->handle_client_message)
	{
		game_engine_globals.engine->handle_client_message(player_index, encoded_message, encoded_message_size);
	}
}

void game_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
	if (game_engine_globals.engine && game_engine_globals.engine->handle_server_message)
	{
		game_engine_globals.engine->handle_server_message(encoded_message, encoded_message_size);
	}
}

static void game_engine_build_lighting(void)
{
	long player_count = 0;
	long vehicle_count = 0;

	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_count++;
		}
	}

	if (game_engine_globals.variant->universal_variant.vehicle_set != _game_engine_vehicles_none)
	{
		if (game_engine_globals.variant->game_engine_index == _game_engine_race)
		{
			scenario *scenario = global_scenario_get();
			short netgame_flag_index;

			for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
			{
				scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);

				if (netgame_flag->type == _netgame_flag_race_vehicle)
				{
					vehicle_count++;
				}
			}

			vehicle_count = MIN(vehicle_count, player_count);
		}
		else
		{
			c_object_iterator<vehicle_datum> vehicle_iterator;

			vehicle_iterator.begin(_object_mask_vehicle, 0);

			while (vehicle_iterator.next())
			{
				vehicle_count++;
			}
		}
	}

	if (player_count > 8 && vehicle_count >= 2)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit, true);
	}
	else if (player_count >= 13)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit, true);
	}

	if (false)
	{
		if (player_count > 4 || vehicle_count >= 4 || TEST_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit))
		{
			SET_FLAG(game_engine_globals.flags, _game_engine_disable_integrated_lights_bit, true);
		}
	}

	if (player_count >= 5)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit, true);
	}

	if (player_count >= 9)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit, true);
	}
}

int __cdecl sort_statistic_buffer(void const *element_1, void const *element_2)
{
	statistic_buffer const *buffer_1 = (statistic_buffer const *)element_1;
	statistic_buffer const *buffer_2 = (statistic_buffer const *)element_2;
	int result = 0;

	if (buffer_1->score > buffer_2->score)
	{
		result = -1;
	}
	else if (buffer_2->score > buffer_1->score)
	{
		result = 1;
	}

	return result;
}

int __cdecl sort_statistic_buffer_ranking(void const *element_1, void const *element_2)
{
	statistic_buffer const *buffer_1 = (statistic_buffer const *)element_1;
	statistic_buffer const *buffer_2 = (statistic_buffer const *)element_2;
	int result = 0;

	if (buffer_1->custom > buffer_2->custom)
	{
		result = -1;
	}
	else if (buffer_2->custom > buffer_1->custom)
	{
		result = 1;
	}
	else if (buffer_1->kills > buffer_2->kills)
	{
		result = -1;
	}
	else if (buffer_2->kills > buffer_1->kills)
	{
		result = 1;
	}
	else if (buffer_1->deaths > buffer_2->deaths)
	{
		result = 1;
	}
	else if (buffer_2->deaths > buffer_1->deaths)
	{
		result = -1;
	}
	else if (buffer_1->assists > buffer_2->assists)
	{
		result = -1;
	}
	else if (buffer_2->assists > buffer_1->assists)
	{
		result = 1;
	}

	return result;
}

long populate_statistic_buffer(statistic_buffer *statistic_buffer, postgame_statistic statistic, bool inverse)
{
	long player_count = 0;
	bool invert_rating = statistic == _postgame_statistic_deaths ? !inverse : inverse;
	c_data_iterator<player_datum> iterator;
	long buffer_index;

	iterator.begin(player_data);

	while (iterator.next())
	{
		match_assert(THIS_FILE, 0x2DE, player_count < MAXIMUM_MULTIPLAYER_PLAYERS);

		if (player_count < MAXIMUM_MULTIPLAYER_PLAYERS)
		{
			statistic_buffer[player_count].player_index = iterator.get_index();
			player_count++;
		}
	}

	for (buffer_index = 0; buffer_index < player_count; buffer_index++)
	{
		long player_index = statistic_buffer[buffer_index].player_index;
		player_datum *player = player_get(player_index);

		switch (statistic)
		{
		case _postgame_statistic_ranking:
			statistic_buffer[buffer_index].custom = 0;

			if (game_engine_globals.engine->get_score)
			{
				statistic_buffer[buffer_index].custom = adjust_score_for_ranking(player_index, game_engine_globals.engine->get_score(player_index, _get_score_individual));
			}

			statistic_buffer[buffer_index].kills = player->statistics.kills[0];
			statistic_buffer[buffer_index].assists = player->statistics.assists[0];
			statistic_buffer[buffer_index].deaths = player->statistics.deaths;
			break;

		case _postgame_statistic_custom:
			statistic_buffer[buffer_index].score = 0;

			if (game_engine_globals.engine->get_score)
			{
				statistic_buffer[buffer_index].score = adjust_score_for_ranking(player_index, game_engine_globals.engine->get_score(player_index, _get_score_individual));
			}

			break;

		case _postgame_statistic_kills:
			statistic_buffer[buffer_index].score = player->statistics.kills[0];
			break;

		case _postgame_statistic_assists:
			statistic_buffer[buffer_index].score = player->statistics.assists[0];
			break;

		case _postgame_statistic_deaths:
			statistic_buffer[buffer_index].score = player->statistics.deaths;
			break;

		default:
			match_unreachable(THIS_FILE, 0x313);
			break;
		}

		if (invert_rating)
		{
			statistic_buffer[buffer_index].score = -statistic_buffer[buffer_index].score;
		}
	}

	if (statistic == _postgame_statistic_ranking)
	{
		qsort(statistic_buffer, player_count, sizeof(*statistic_buffer), sort_statistic_buffer_ranking);
	}
	else
	{
		qsort(statistic_buffer, player_count, sizeof(*statistic_buffer), sort_statistic_buffer);
	}

	{
		unsigned long tied_flag = STATISTIC_BUFFER_PLACE_TIED_FLAG;
		long place;

		for (place = 0; place < player_count; place++)
		{
			if (place && !sort_statistic_buffer_ranking(&statistic_buffer[place - 1], &statistic_buffer[place]))
			{
				statistic_buffer[place - 1].place |= tied_flag;
				statistic_buffer[place].place = statistic_buffer[place - 1].place;
			}
			else
			{
				statistic_buffer[place].place = place;
			}
		}
	}

	return player_count;
}

static long adjust_score_for_ranking(long player_index, long score)
{
	player_datum *player;
	long flags = 0;

	match_assert(THIS_FILE, 0x2B5, player_index!=NONE);
	player = player_get(player_index);

	if (score < -1000)
	{
		score = -1000;
	}

	score += 1000;

	{
		long alive_flag = FLAG(30);
		long in_game_flag = FLAG(29);

		if (player->statistics.deaths < game_engine_get_variant()->universal_variant.lives)
		{
			flags |= alive_flag;
		}

		if (!player->quit_out_of_game)
		{
			flags |= in_game_flag;
		}
	}

	return score | flags;
}

wchar_t *game_engine_get_place_string(statistic_buffer *buffer)
{
	long place = PIN(buffer->place & MASK(7), 0, MAXIMUM_MULTIPLAYER_PLAYERS - 1);
	wchar_t *result = (wchar_t *)user_interface_global_string_get(place + _string_1st);

	return result;
}

void game_engine_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer)
{
	match_assert(THIS_FILE, 0x367, player_index!=NONE);
	match_assert(THIS_FILE, 0x368, buffer_size>0);
	match_assert(THIS_FILE, 0x369, text_buffer!=NULL);
	match_assert(THIS_FILE, 0x36B, game_engine_globals.engine->get_score_string!=NULL);
	game_engine_globals.engine->get_score_string(player_index, buffer_size, text_buffer);
}

long postgame_statistic_get_rating(long player_index, postgame_statistic statistic, bool inverse)
{
	statistic_buffer statistic_buffer[MAXIMUM_MULTIPLAYER_PLAYERS];
	long player_count = 0;
	long rating;

	player_count = populate_statistic_buffer(statistic_buffer, statistic, inverse);
	rating = 0;

	if (statistic_buffer[0].player_index != player_index)
	{
		long place;

		for (place = 1; place < player_count; place++)
		{
			if (statistic_buffer[place - 1].score != statistic_buffer[place].score)
			{
				rating++;
			}

			if (statistic_buffer[place].player_index == player_index)
			{
				break;
			}
		}
	}

	return rating;
}

long game_engine_stats_select_players_to_display(statistic_buffer *out_statistic_buffer, postgame_statistic postgame_statistic, long maximum_count)
{
	statistic_buffer statistic_buffer[MAXIMUM_MULTIPLAYER_PLAYERS];
	bool inverse = false;
	long player_count = populate_statistic_buffer(statistic_buffer, postgame_statistic, inverse);

	if (player_count > maximum_count)
	{
		::statistic_buffer outside_range[4];
		long outside_local_player_count = 0;
		long index;

		for (index = maximum_count; index < player_count; index++)
		{
			player_datum *player = player_get(statistic_buffer[index].player_index);

			if (player && player->user_index != NONE && outside_local_player_count < NUMBEROF(outside_range))
			{
				outside_range[outside_local_player_count] = statistic_buffer[index];
				outside_local_player_count++;
			}
		}

		{
			long outside_index;

			for (outside_index = 0; outside_index < outside_local_player_count; outside_index++)
			{
				long buffer_index;

				for (buffer_index = maximum_count - 1; buffer_index >= 0; buffer_index--)
				{
					player_datum *player = player_get(statistic_buffer[buffer_index].player_index);

					if (player->user_index == NONE)
					{
						::statistic_buffer *destination = &statistic_buffer[buffer_index];
						::statistic_buffer *source = &statistic_buffer[buffer_index] + 1;
						long size = (maximum_count - buffer_index - 1) * sizeof(*statistic_buffer);

						csmemmove(destination, source, size);
						statistic_buffer[maximum_count - 1] = outside_range[outside_index];
						break;
					}
				}
			}
		}
	}

	csmemcpy(out_statistic_buffer, statistic_buffer, sizeof(*statistic_buffer) * MIN(maximum_count, player_count));

	return MIN(maximum_count, player_count);
}

void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner)
{
	normal->red = 117.0f / 255.0f;
	normal->green = 186.0f / 255.0f;
	normal->blue = 1.0f;
	normal->alpha = 1.0f;
	column_hilite->red = 1.0f;
	column_hilite->green = 1.0f;
	column_hilite->blue = 0.0f;
	column_hilite->alpha = 1.0f;
	get_selected_color(winner);
}

static void get_selected_color(real_argb_color *selected_color)
{
	selected_color->red = 0.98f;
	selected_color->green = 0.96f;
	selected_color->blue = 0.96f;
	selected_color->alpha = 1.0f;
}

void game_engine_post_rasterize_post_game(void)
{
}

void game_engine_post_rasterize_objects(void)
{
	if (game_engine_globals.engine && game_engine_globals.engine->post_rasterize)
	{
		game_engine_globals.engine->post_rasterize();
	}
}

void game_engine_post_rasterize(void)
{
	if (game_engine_globals.engine)
	{
		switch (game_engine_globals.mode)
		{
		case game_engine_mode_active:
		case game_engine_mode_postgame_delay:
			game_engine_post_rasterize_in_game();
			break;

		case game_engine_mode_postgame_rasterize_delay:
		case game_engine_mode_postgame_rasterize:
			game_engine_post_rasterize_post_game();
			break;

		default:
			match_unreachable(THIS_FILE, 0x775);
			break;
		}
	}
}

static void game_engine_post_rasterize_in_game(void)
{
	long user_index = render.user_index;
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	char controller_index = player->controller_index;

	match_assert(THIS_FILE, 0x71F, NULL != game_engine_globals.engine);
	match_assert(THIS_FILE, 0x720, controller_index>=0 && controller_index<k_number_of_controllers);

	if (game_engine_globals.engine && player)
	{
		internal_rasterize_target_name(player_index);
	}

	{
		real fade_time_in_seconds = 0.5f;
		real alpha_delta = 1.0f / (fade_time_in_seconds * TICKS_PER_SECOND);
		gamepad_state const *gamepad = input_get_gamepad_state(controller_index);
		real alpha = game_engine_globals.score_alpha[user_index];
		bool back_button_pressed = gamepad && gamepad->button_frames[_gamepad_binary_button_back];
		bool postgame_delay = game_engine_globals.mode == game_engine_mode_postgame_delay;
		bool player_dead = false;

		if (player->unit_index == NONE)
		{
			player_dead = true;
		}
		else
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->object.body_vitality < 0.0f)
			{
				player_dead = true;
			}
		}

		if (back_button_pressed || postgame_delay || player_dead)
		{
			alpha += alpha_delta;
		}
		else
		{
			alpha -= alpha_delta;
		}

		alpha = PIN(alpha, 0.0f, 1.0f);

		if (alpha > 0.0f)
		{
			real non_linear_alpha = linear_to_non_linear_alpha(alpha);

			game_engine_rasterize_in_game_score(player_index, non_linear_alpha);
		}

		game_engine_globals.score_alpha[user_index] = alpha;
	}
}

static void internal_rasterize_target_name(long player_index)
{
	player_datum *player = player_get(player_index);
	long new_player_index = NONE;
	long maximum_display_count = 15;
	long display_fade_count = 10;

	if (player->user_index != NONE)
	{
		long target_object_index = NONE;

		if (player_control_get_autoaim_level(player->user_index) > 0.0f)
		{
			target_object_index = player_control_get_target_object_index(player->user_index);
		}

		if (target_object_index == NONE)
		{
			target_object_index = player_aim_assist_find_targeted_player(player->user_index);
		}

		if (target_object_index != NONE && player_index_from_unit_index(target_object_index) != player_index)
		{
			new_player_index = player_index_from_unit_index(target_object_index);
		}
	}

	if (player->multiplayer.player_display_index != new_player_index)
	{
		if (player->multiplayer.player_display_count > 0)
		{
			player->multiplayer.player_display_count--;
		}

		if (!player->multiplayer.player_display_count)
		{
			player->multiplayer.player_display_index = new_player_index;
		}
	}
	else if (player->multiplayer.player_display_count < maximum_display_count)
	{
		player->multiplayer.player_display_count++;
	}

	if (player->multiplayer.player_display_index != NONE)
	{
		player_datum *target_player = player_get(player->multiplayer.player_display_index);
		wchar_t buffer[MAXIMUM_PLAYER_NAME_LENGTH] = L"";
		real display_count = MIN(display_fade_count, player->multiplayer.player_display_count);
		real fade = display_count / display_fade_count;
		real alpha = linear_to_non_linear_alpha(fade);

		alpha *= 0.5f;
		ustrnzcpy(buffer, target_player->name, NUMBEROF(buffer));
		game_engine_rasterize_message(buffer, alpha);
	}
}

bool match_game_type(long game_engine_type, long count, short const *game_type)
{
	bool result;
	long game_type_index;

	if (game_engine_running())
	{
		result = false;

		for (game_type_index = 0; game_type_index < count; game_type_index++)
		{
			result |= game_type[game_type_index] == game_engine_type;

			if (game_type[game_type_index] == _game_engine_all)
			{
				result |= true;
			}
			else if (game_type[game_type_index] == _game_engine_all_non_team)
			{
				result |= game_engine_type != _game_engine_ctf;
			}
			else if (game_type[game_type_index] == _game_engine_all_normal)
			{
				result |= game_engine_type != _game_engine_ctf && game_engine_type != _game_engine_race;
			}
		}
	}
	else
	{
		result = true;

		for (game_type_index = 0; game_type_index < count; game_type_index++)
		{
			result &= game_type[game_type_index] == _game_engine_none;
		}
	}

	return result;
}

void game_engine_update_player_always_invis(long player_index)
{
	if (game_engine_running())
	{
		if (TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _always_invisible_bit) || game_engine_test_trait(player_index, _game_trait_invisible))
		{
			player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				player_handle_powerup_minor(player_index, _player_powerup_active_camouflage, 15);
			}
		}
	}
}

void game_engine_end_game(void)
{
	if (game_engine_globals.mode == game_engine_mode_active)
	{
		game_engine_globals.mode = game_engine_mode_postgame_delay;
		game_engine_globals.game_ending_timer = 7.0f;
		game_engine_play_multiplayer_sound(_multiplayer_sound_game_over);
	}
}

void game_engine_update_non_deterministic(real seconds_elapsed)
{
	if (game_engine_globals.engine)
	{
		switch (game_engine_globals.mode)
		{
		case game_engine_mode_postgame_rasterize_delay:
			rumble_clear_all_now();
			game_engine_globals.game_ending_timer -= seconds_elapsed;

			if (game_engine_globals.game_ending_timer <= 0.0f)
			{
				game_engine_globals.mode = game_engine_mode_postgame_rasterize;
				user_interface_load_postgame_stats();
			}

			break;

		case game_engine_mode_postgame_rasterize:
			rumble_clear_all_now();
			game_engine_globals.post_game_options_fade += 1.0f * seconds_elapsed;

			if (game_engine_globals.post_game_options_fade > 1.0f)
			{
				game_engine_globals.post_game_options_fade = 1.0f;
			}

			if (test_any_gamepad_button(_gamepad_analog_button_a) || test_any_gamepad_button(_gamepad_binary_button_start))
			{
				if (global_network_game_server_get())
				{
					network_game_server_reset_to_pregame(global_network_game_server_get());
				}
			}
			else if (test_any_gamepad_button(_gamepad_analog_button_b) || test_any_gamepad_button(_gamepad_binary_button_back))
			{
				network_game_abort();
			}

			break;
		}
	}
}

void game_engine_update(void)
{
	if (game_engine_globals.engine)
	{
		game_engine_update_multiplayer_sound();
		game_engine_update_purge();
		game_engine_update_weapons();
		game_engine_update_item_spawn();

		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);

			while (player_iterator.next())
			{
				game_engine_update_player_no_shield(player_iterator.get_index());
				game_engine_update_player_always_invis(player_iterator.get_index());
				game_engine_update_teleporter(player_iterator.get_index());

				if (game_engine_globals.engine->player_update)
				{
					game_engine_globals.engine->player_update(player_iterator.get_index());
				}
			}
		}

		if (game_engine_globals.engine->update)
		{
			game_engine_globals.engine->update();
		}

		switch (game_engine_globals.mode)
		{
		case game_engine_mode_active:
			if (game_engine_should_end_game())
			{
				game_engine_end_game();
			}

			break;

		case game_engine_mode_postgame_delay:
			if (game_engine_globals.game_ending_timer <= 2.0f && !TEST_FLAG(game_engine_globals.flags, _game_engine_game_over_sound_disabled_bit))
			{
				sound_class_set_gain("", 0.0f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_nature", 0.2f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_machinery", 0.2f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_computers", 0.2f, TICKS_PER_SECOND);
				SET_FLAG(game_engine_globals.flags, _game_engine_game_over_sound_disabled_bit, true);
			}

			game_engine_globals.game_ending_timer -= 1.0f / TICKS_PER_SECOND;

			if (game_engine_globals.game_ending_timer <= 0.0f)
			{
				game_engine_globals.post_game_options_fade = 0.0f;
				game_engine_globals.mode = game_engine_mode_postgame_rasterize_delay;
				game_engine_globals.game_ending_timer = 5.0f;

				{
					c_data_iterator<player_datum> player_iterator;

					player_iterator.begin(player_data);

					while (player_iterator.next())
					{
						player_datum *player = player_iterator.get_datum();

						if (player->unit_index != NONE)
						{
							unit_kill(player->unit_index);
						}

						if (player->user_index != NONE)
						{
							rumble_player_clear(player->user_index);
						}
					}
				}

				{
					c_object_iterator<vehicle_datum> vehicle_iterator;

					vehicle_iterator.begin(_object_mask_vehicle, 0);

					while (vehicle_iterator.next())
					{
						object_delete(vehicle_iterator.get_index());
					}
				}

				if (global_network_game_server_get())
				{
					network_game_server_switch_to_postgame(global_network_game_server_get());
				}
			}

			break;

		case game_engine_mode_postgame_rasterize_delay:
		case game_engine_mode_postgame_rasterize:
			break;

		default:
			match_unreachable(THIS_FILE, 0x994);
			break;
		}
	}
}

static void game_engine_update_purge(void)
{
	long death_age = game_time_get() - 30 * TICKS_PER_SECOND;

	{
		c_object_iterator<item_datum> item_iterator;

		item_iterator.begin(_object_mask_item, 0);

		while (item_iterator.next())
		{
			item_datum *item = item_iterator.get_datum();

			if (item->item.last_owned_time >= death_age)
			{
				continue;
			}

			if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
			{
				continue;
			}

			if (!can_delete_item(item_iterator.get_index()))
			{
				continue;
			}

			object_delete(item_iterator.get_index());
		}
	}

	{
		c_object_iterator<biped_datum> biped_iterator;

		biped_iterator.begin(_object_mask_biped, 0);

		while (biped_iterator.next())
		{
			biped_datum *biped = biped_iterator.get_datum();

			if (biped->object.idle_ticks > 30 * TICKS_PER_SECOND && TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				object_delete(biped_iterator.get_index());
			}
		}
	}
}

static bool can_delete_item(long item_index)
{
	weapon_datum *weapon = weapon_try_and_get(item_index);
	bool can_delete = true;

	if (weapon && weapon_is_flag(item_index))
	{
		can_delete = false;
	}

	return can_delete;
}

static void game_engine_update_weapons(void)
{
	c_object_iterator<item_datum> item_iterator;

	match_assert(THIS_FILE, 0x7E6, NULL != game_engine_globals.engine);

	item_iterator.begin(_object_mask_item, 0);

	while (item_iterator.next())
	{
		item_datum *item = item_iterator.get_datum();

		if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
		{
			item->object.scale = 1.0f;
		}
		else
		{
			item_definition *definition = item_definition_get(item->definition_index);

			item->object.scale = definition->item.scale != 0.0f ? definition->item.scale : 1.0f;
			match_assert(THIS_FILE, 0x7FC, (item->object.scale >= 0.5f) && (item->object.scale <= 3.f));
		}

		if (game_engine_globals.engine->weapon_update)
		{
			weapon_datum *weapon = weapon_try_and_get(item_iterator.get_index());

			if (weapon && weapon_is_flag(item_iterator.get_index()))
			{
				update_weapon_inventory(item_iterator.get_index());
				game_engine_globals.engine->weapon_update(item_iterator.get_index(), weapon);
			}
		}
	}
}

static void update_weapon_inventory(long weapon_index)
{
	weapon_datum *weapon;
	bool is_attached;
	bool in_inventory;

	match_assert(THIS_FILE, 0x7C8, weapon_index != NONE);
	match_assert(THIS_FILE, 0x7C9, weapon_is_flag(weapon_index));

	weapon = weapon_get(weapon_index);
	is_attached = weapon->object.parent_object_index != NONE;
	in_inventory = TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit);

	if (!is_attached && !in_inventory && TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag))
	{
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag, false);

		if (game_engine_globals.engine->weapon_drop)
		{
			game_engine_globals.engine->weapon_drop(weapon_index);
		}
	}
}

static void game_engine_update_item_spawn(void)
{
	scenario *scenario = global_scenario_get();
	short netgame_equipment_index;

	for (netgame_equipment_index = 0; netgame_equipment_index < scenario->netgame_equipment.count; netgame_equipment_index++)
	{
		scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_equipment, netgame_equipment_index, scenario_netgame_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(equipment->game_type), equipment->game_type))
		{
			long spawn_ticks = 30 * TICKS_PER_SECOND;
			long spawn_phase = 0;

			if (equipment->spawn_time)
			{
				spawn_ticks = equipment->spawn_time * TICKS_PER_SECOND;
			}
			else if (equipment->item_collection.index != NONE)
			{
				item_collection_definition *item_collection = item_collection_definition_get(equipment->item_collection.index);

				if (item_collection->spawn_time)
				{
					spawn_ticks = item_collection->spawn_time * TICKS_PER_SECOND;
				}
			}

			if (spawn_phase == game_time_get() % spawn_ticks)
			{
				long item_definition_index = random_item(equipment->item_collection.index);
				object_placement_data placement_data;
				long item_index;

				object_placement_data_new(&placement_data, item_definition_index, NONE);
				placement_data.position = equipment->position;
				item_index = object_new(&placement_data);

				if (item_index != NONE)
				{
					item_datum *item = item_get(item_index);

					object_set_garbage(item_index, false);

					if (TEST_FLAG(equipment->flags, _netgame_equipment_flag_float_bit))
					{
						SET_FLAG(item->object.flags, _object_at_rest_bit, true);
					}

					item->item.last_owned_time += spawn_ticks - 30 * TICKS_PER_SECOND;
				}
			}
		}
	}
}

static long random_item(long item_collection_index)
{
	item_collection_definition *collection_definition = item_collection_definition_get(item_collection_index);
	long item_count = collection_definition->permutations.count;
	long item_index = NONE;
	long random_weight = _random_range(get_global_random_seed_address(), THIS_FILE, 0x827, 0, (short)item_collection_get_total(collection_definition));
	long remaining = random_weight;
	item_permutation_definition *item_permutations = (item_permutation_definition *)collection_definition->permutations.address;
	long index;

	for (index = 0; index < item_count; index++)
	{
		remaining -= item_permutations[index].weight;

		if (remaining < 0)
		{
			item_index = item_permutations[index].item.index;
			break;
		}
	}

	return item_index;
}

static long item_collection_get_total(item_collection_definition *item_collection)
{
	long item_count = item_collection->permutations.count;
	item_permutation_definition *item_permutations = (item_permutation_definition *)item_collection->permutations.address;
	long total = 0;
	long index;

	for (index = 0; index < item_count; index++)
	{
		total += item_permutations[index].weight;
	}

	return total;
}

static long game_engine_get_type(void)
{
	long type = NONE;

	if (game_engine_running())
	{
		type = game_engine_globals.engine->type;
	}

	return type;
}

static void game_engine_update_player_no_shield(long player_index)
{
	if (!game_engine_has_shield(player_index))
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			unit->object.shield_vitality = 0.0f;
			unit->object.maximum_shield_vitality = 0.0f;
		}
	}
}

bool game_engine_allow_pick_up(long unit_index, long item_index)
{
	bool result = true;

	if (game_engine_globals.engine && game_engine_globals.engine->allow_pick_up)
	{
		result = game_engine_globals.engine->allow_pick_up(unit_index, item_index);
	}

	return result;
}

void game_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
	match_assert(THIS_FILE, 0x9B1, dead_player_index != NONE);

	if (game_engine_globals.engine && game_engine_globals.engine->player_damaged_player)
	{
		game_engine_globals.engine->player_damaged_player(killing_player_index, dead_player_index, friendly_fire);
	}
}

void game_engine_player_killed(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
	player_datum *dead_player = player_get(dead_player_index);
	bool suicide;
	bool valid_players;
	bool legitimate_kill;

	match_assert(THIS_FILE, 0x9C2, dead_player_index != NONE);

	if (!game_engine_globals.engine)
	{
		return;
	}

	dead_player->multiplayer.time_of_death = game_time_get();

	if (game_engine_globals.engine->player_killed_player)
	{
		game_engine_globals.engine->player_killed_player(killing_player_index, killing_object_index, dead_player_index, friendly_fire);
	}

	suicide = killing_player_index == dead_player_index;
	valid_players = killing_player_index != NONE && dead_player_index != NONE;
	legitimate_kill = !friendly_fire && valid_players && !suicide;
	dead_player->respawn_timer = dead_player->respawn_penalty + game_engine_globals.variant->universal_variant.respawn_time;

	if (game_engine_globals.variant->universal_variant.respawn_time_growth > 0)
	{
		dead_player->respawn_penalty += game_engine_globals.variant->universal_variant.respawn_time_growth;
		dead_player->respawn_penalty = MIN(dead_player->respawn_penalty, 5 * game_engine_globals.variant->universal_variant.respawn_time_growth);

		if (legitimate_kill && killing_player_index != NONE)
		{
			player_datum *killing_player = player_get(killing_player_index);

			killing_player->respawn_penalty -= game_engine_globals.variant->universal_variant.respawn_time_growth;
			killing_player->respawn_penalty = MAX(killing_player->respawn_penalty, 0);
		}
	}

	if (!legitimate_kill)
	{
		dead_player->respawn_timer += game_engine_globals.variant->universal_variant.suicide_penalty;
	}

	dead_player->respawn_timer = MAX(dead_player->respawn_timer, 3 * TICKS_PER_SECOND);

	{
		player_datum *player = player_get(dead_player_index);
		long message;

		if (player->quit_out_of_game)
		{
			message = game_engine_message_quit;
		}
		else if (killing_player_index == NONE)
		{
			if (killing_object_index == NONE)
			{
				message = game_engine_message_killed_by_unknown;
			}
			else
			{
				object_datum *killing_object = object_get(killing_object_index);

				switch (killing_object->object.type)
				{
				case _object_type_biped:
					message = game_engine_message_killed_by_biped;
					break;

				case _object_type_vehicle:
					message = game_engine_message_killed_by_vehicle;
					break;

				default:
					message = game_engine_message_killed_by_unknown;
					break;
				}
			}
		}
		else if (killing_player_index == dead_player_index)
		{
			message = game_engine_message_killed_by_self;
		}
		else if (friendly_fire)
		{
			message = game_engine_message_killed_by_friendly_fire;
		}
		else
		{
			message = game_engine_message_killed_by_player;
		}

		if (message != game_engine_message_quit)
		{
			game_show_score_extended(dead_player_index, message, killing_player_index);
		}

		if (message == game_engine_message_quit)
		{
			game_show_score_extended(NONE, message, dead_player_index);
		}
		else if (message == game_engine_message_killed_by_friendly_fire)
		{
			game_show_score_extended(killing_player_index, game_engine_message_killed_friendly, dead_player_index);
		}
		else if (message == game_engine_message_killed_by_player)
		{
			player_datum *killing_player = player_get(killing_player_index);
			long killing_message;

			if (killing_player->statistics.multiple_kills >= 4)
			{
				killing_message = game_engine_message_multi_kill;
			}
			else if (killing_player->statistics.multiple_kills == 3)
			{
				killing_message = game_engine_message_triple_kill;
			}
			else if (killing_player->statistics.multiple_kills == 2)
			{
				killing_message = game_engine_message_double_kill;
			}
			else if (killing_player->statistics.kills_in_a_row == 5)
			{
				killing_message = game_engine_message_five_kills_in_row;
			}
			else if (killing_player->statistics.kills_in_a_row % 5 == 0)
			{
				killing_message = game_engine_message_ten_kills_in_a_row;
			}
			else
			{
				killing_message = game_engine_message_killed_enemy;
			}

			game_show_score_extended(killing_player_index, killing_message, dead_player_index);
		}
	}
}

void game_show_score_team(long team_index, long message)
{
	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);

	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player->team_index == team_index)
		{
			game_show_score_one_player(iterator.get_index(), message, NONE);
		}
	}
}

static void game_show_score_one_player(long player_index, long message, long message_data)
{
	if (NONE != message)
	{
		multiplayer_message(player_index, message, message_data);
	}
}

static void multiplayer_message(long player_index, long message, long message_data)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		wchar_t buffer[1024];
		long buffer_length = NUMBEROF(buffer);
		bool success = false;

		success = multiplayer_message_internal(player_index, message, message_data, buffer, buffer_length);

		if (success)
		{
			buffer[buffer_length - 1] = *L"\0";
			hud_print_message(player->user_index, buffer);
		}
	}
}

static bool multiplayer_message_internal(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	bool result = false;

	if (game_engine_globals.engine->rasterize_score)
	{
		result = game_engine_globals.engine->rasterize_score(player_index, message, message_data, buffer, buffer_size);
	}

	if (!result)
	{
		result = internal_rasterize_score(player_index, message, message_data, buffer, buffer_size);
	}

	return result;
}

static bool internal_rasterize_score(long player_index, long message, long message_data, wchar_t *buffer, long buffer_size)
{
	bool result = true;
	wchar_t const *string;
	player_datum *player = player_get(player_index);
	long score = 0;
	player_datum *message_player;

	if (game_engine_test_flag(_game_engine_show_kills_with_score_bit))
	{
		switch (message)
		{
		case game_engine_message_multi_kill:
			message = game_engine_message_multi_kill_with_score;
			break;

		case game_engine_message_triple_kill:
			message = game_engine_message_triple_kill_with_score;
			break;

		case game_engine_message_double_kill:
			message = game_engine_message_double_kill_with_score;
			break;

		case game_engine_message_ten_kills_in_a_row:
			message = game_engine_message_ten_kills_in_a_row_with_score;
			break;

		case game_engine_message_five_kills_in_row:
			message = game_engine_message_five_kills_in_row_with_score;
			break;

		case game_engine_message_killed_enemy:
			message = game_engine_message_killed_enemy_with_score;
			break;
		}

		switch (message)
		{
		case game_engine_message_multi_kill_with_score:
		case game_engine_message_triple_kill_with_score:
		case game_engine_message_double_kill_with_score:
		case game_engine_message_ten_kills_in_a_row_with_score:
		case game_engine_message_five_kills_in_row_with_score:
		case game_engine_message_killed_enemy_with_score:
			score = game_engine_globals.engine->get_score(player_index, _get_score_team);
			break;
		}
	}

	switch (message)
	{
	case game_engine_message_welcome:
		string = user_interface_global_string_get(_string_welcome_player_name);
		usnzprintf(buffer, buffer_size, string, player->name);
		break;

	case game_engine_message_killed_by_unknown:
		string = user_interface_global_string_get(_string_player_name_died);
		usnzprintf(buffer, buffer_size, string, player->name);
		break;

	case game_engine_message_killed_by_biped:
		string = user_interface_global_string_get(_string_player_name_was_killed_by_the_guardians);
		usnzprintf(buffer, buffer_size, string, player->name);
		break;

	case game_engine_message_killed_by_vehicle:
		string = user_interface_global_string_get(_string_player_name_was_killed_by_a_vehicle);
		usnzprintf(buffer, buffer_size, string, player->name);
		break;

	case game_engine_message_killed_by_player:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_player_name_was_killed_by_player_name);
		usnzprintf(buffer, buffer_size, string, player->name, message_player->name);
		break;

	case game_engine_message_killed_by_friendly_fire:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_player_name_was_betrayed_by_player_name);
		usnzprintf(buffer, buffer_size, string, player->name, message_player->name);
		break;

	case game_engine_message_quit:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_player_name_quit);
		usnzprintf(buffer, buffer_size, string, message_player->name);
		break;

	case game_engine_message_killed_by_self:
		string = user_interface_global_string_get(_string_player_name_committed_suicide);
		usnzprintf(buffer, buffer_size, string, player->name);
		break;

	case game_engine_message_killed_friendly:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_you_betrayed_player_name);
		usnzprintf(buffer, buffer_size, string, message_player->name);
		break;

	case game_engine_message_multi_kill:
		string = user_interface_global_string_get(_string_killtacular);
		ustrnzcpy(buffer, string, buffer_size);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killtacular_kill);
		break;

	case game_engine_message_triple_kill:
		string = user_interface_global_string_get(_string_triple_kill);
		ustrnzcpy(buffer, string, buffer_size);
		game_engine_play_multiplayer_sound(_multiplayer_sound_triple_kill);
		break;

	case game_engine_message_double_kill:
		string = user_interface_global_string_get(_string_double_kill);
		ustrnzcpy(buffer, string, buffer_size);
		game_engine_play_multiplayer_sound(_multiplayer_sound_double_kill);
		break;

	case game_engine_message_ten_kills_in_a_row:
		string = user_interface_global_string_get(_string_running_riot);
		ustrnzcpy(buffer, string, buffer_size);
		game_engine_play_multiplayer_sound(_multiplayer_sound_running_riot);
		break;

	case game_engine_message_five_kills_in_row:
		string = user_interface_global_string_get(_string_you_are_on_a_killing_spree);
		ustrnzcpy(buffer, string, buffer_size);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killing_spree);
		break;

	case game_engine_message_killed_enemy:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_you_killed_player_name);
		usnzprintf(buffer, buffer_size, string, message_player->name);
		break;

	case game_engine_message_multi_kill_with_score:
		string = user_interface_global_string_get(_string_killtacular_score);
		usnzprintf(buffer, buffer_size, string, score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killtacular_kill);
		break;

	case game_engine_message_triple_kill_with_score:
		string = user_interface_global_string_get(_string_triple_kill_score);
		usnzprintf(buffer, buffer_size, string, score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_triple_kill);
		break;

	case game_engine_message_double_kill_with_score:
		string = user_interface_global_string_get(_string_double_kill_score);
		usnzprintf(buffer, buffer_size, string, score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_double_kill);
		break;

	case game_engine_message_ten_kills_in_a_row_with_score:
		string = user_interface_global_string_get(_string_running_riot_score);
		usnzprintf(buffer, buffer_size, string, score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_running_riot);
		break;

	case game_engine_message_five_kills_in_row_with_score:
		string = user_interface_global_string_get(_string_you_are_on_a_killing_spree_score);
		usnzprintf(buffer, buffer_size, string, score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killing_spree);
		break;

	case game_engine_message_killed_enemy_with_score:
		message_player = player_get(message_data);
		string = user_interface_global_string_get(_string_you_killed_player_name_score);
		usnzprintf(buffer, buffer_size, string, message_player->name, score);
		break;

	case game_engine_message_odd_man_out:
		string = user_interface_global_string_get(_string_you_are_the_odd_man_out);
		ustrnzcpy(buffer, string, buffer_size);
		break;

	case game_engine_message_out_of_lives:
		string = user_interface_global_string_get(_string_you_are_out_of_lives);
		ustrnzcpy(buffer, string, buffer_size);
		break;

	case game_engine_message_respawn_timer:
		string = user_interface_global_string_get(_string_rejoin_in_seconds);
		usnzprintf(buffer, buffer_size, string, message_data);
		break;

	case game_engine_message_waiting_for_space_to_clear:
		string = user_interface_global_string_get(_string_waiting_for_space_to_clear);
		ustrnzcpy(buffer, string, buffer_size);
		break;

	case game_engine_message_player_quit_self:
		string = user_interface_global_string_get(_string_you_quit_out_of_game);
		ustrnzcpy(buffer, string, buffer_size);
		break;

	case game_engine_message_press_back_for_score:
		string = user_interface_global_string_get(_string_hold_back_for_score);
		ustrnzcpy(buffer, string, buffer_size);
		break;

	default:
		result = false;
		break;
	}

	return result;
}

void game_show_score_you_ally_enemy(long player_index, long message_you, long message_ally, long message_enemy, long message_data)
{
	player_datum *player = player_get(player_index);
	c_data_iterator<player_datum> iterator;

	match_assert(THIS_FILE, 0xAA5, NONE != player_index);

	iterator.begin(player_data);

	while (iterator.next())
	{
		player_datum *other_player = iterator.get_datum();

		if (iterator.get_index() == player_index)
		{
			game_show_score_one_player(iterator.get_index(), message_you, message_data);
		}
		else if (game_team_is_enemy(player->team_index, other_player->team_index))
		{
			game_show_score_one_player(iterator.get_index(), message_enemy, message_data);
		}
		else
		{
			game_show_score_one_player(iterator.get_index(), message_ally, message_data);
		}
	}
}

void game_show_score_extended(long player_index, long message, long message_data)
{
	if (NONE != player_index)
	{
		game_show_score_one_player(player_index, message, message_data);
	}
	else
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);

		while (iterator.next())
		{
			game_show_score_one_player(iterator.get_index(), message, message_data);
		}
	}
}

void game_show_score(long player_index, long message)
{
	game_show_score_extended(player_index, message, NONE);
}

static bool game_engine_player_is_odd_man_out(long player_index)
{
	player_datum *player = player_get(player_index);
	bool result = false;

	if (game_engine_globals.variant->universal_variant.odd_man_out && player->unit_index == NONE)
	{
		c_data_iterator<player_datum> player_iterator;

		result = true;
		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *other_player = player_iterator.get_datum();

			if (other_player->unit_index == NONE && other_player != player)
			{
				if (other_player->multiplayer.time_of_death > player->multiplayer.time_of_death ||
					(other_player->multiplayer.time_of_death == player->multiplayer.time_of_death && DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) < DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index())))
				{
					result = false;
				}
			}
		}
	}

	return result;
}

bool game_engine_player_is_out_of_lives(long player_index)
{
	bool result = false;

	if (game_engine_globals.variant->universal_variant.lives > 0)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index == NONE && player->statistics.deaths >= game_engine_globals.variant->universal_variant.lives)
		{
			result = true;
		}
	}

	return result;
}

bool game_engine_should_spawn_player(long player_index)
{
	bool result = false;

	if (game_engine_globals.engine)
	{
		player_datum *player = player_get(player_index);

		if (player->quit_out_of_game == true)
		{
			result = false;
		}
		else if (player->statistics.deaths == 0)
		{
			result = true;
		}
		else if (game_engine_player_is_out_of_lives(player_index))
		{
			result = false;
		}
		else if (game_engine_player_is_odd_man_out(player_index))
		{
			result = false;
		}
		else if (game_engine_globals.mode == game_engine_mode_postgame_rasterize || game_engine_globals.mode == game_engine_mode_postgame_rasterize_delay)
		{
			result = false;
		}
		else if (player->respawn_timer > 0)
		{
			if (player->user_index != NONE)
			{
				if (player->respawn_timer == 3 * TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == 2 * TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == 1 * TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == 1)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_respawn);
				}
			}

			player->respawn_timer--;
			result = player->respawn_timer == 0;
		}
		else
		{
			result = true;
		}

		if (result && game_time_get() > 3 && game_time_get() % 32 != DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) % 32)
		{
			result = false;
		}
	}

	return result;
}

long find_netgame_flags(real_point3d *location, real distance, real height_delta, short type, short team, long max, long *flags)
{
	long count = 0;
	real max_distance_squared = distance * distance;
	scenario *scenario = global_scenario_get();
	real closest_distance_squared = 0.0f;
	short netgame_flag_index;

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);
		real distance_squared;

		if (type != NONE && type != netgame_flag->type)
		{
			continue;
		}

		if (team != NONE && team != netgame_flag->team_index)
		{
			continue;
		}

		distance_squared = 0.0f;

		if (location)
		{
			distance_squared = distance_squared3d(&netgame_flag->position, location);
		}

		if (location && distance >= 0.0f && distance_squared > max_distance_squared)
		{
			continue;
		}

		if (location && height_delta > 0.0f && fabs(netgame_flag->position.z - location->z) > height_delta)
		{
			continue;
		}

		if (count < max)
		{
			flags[count] = netgame_flag_index;
			count++;
		}
		else if (count == 1 && distance_squared < closest_distance_squared)
		{
			flags[0] = netgame_flag_index;
			closest_distance_squared = distance_squared;
		}
	}

	return count;
}

long find_netgame_flag(real_point3d *location, real distance, real height_delta, short type, short team)
{
	long result = NONE;

	find_netgame_flags(location, distance, height_delta, type, team, 1, &result);

	return result;
}

long game_engine_player_get_team_index(long player_index)
{
	long team_index = 1;

	match_assert(THIS_FILE, 0xBA9, game_engine_globals.engine);

	if (game_engine_globals.engine->game_engine_player_get_team_index)
	{
	}
	else
	{
		player_datum *player = player_get(player_index);

		team_index = player->user_index % 2;
	}

	return team_index;
}

void game_engine_prespawn_player_update(long player_index)
{
	if (game_engine_globals.engine)
	{
		if (game_engine_globals.engine->prespawn_player_update)
		{
			game_engine_globals.engine->prespawn_player_update(player_index);
		}
		else
		{
			player_datum *player = player_get(player_index);

			player->team_index = player->user_index % 2;
		}
	}
}

void game_engine_postspawn_player_update(long player_index)
{
	if (game_engine_globals.engine)
	{
		if (game_engine_globals.engine->postspawn_player_update)
		{
			game_engine_globals.engine->postspawn_player_update(player_index);
		}
		else
		{
			player_datum *player = player_get(player_index);
			long unit_index = player->unit_index;
			long frag_count;
			long plasma_count;
			long frag_grenade_maximum_count;
			long plasma_grenade_maximum_count;

			{
				s_game_globals_grenade *frag_grenade = scenario_get_game_globals()->grenades.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, _unit_grenade_human_fragmentation, s_game_globals_grenade) : NULL;
				s_game_globals_grenade *plasma_grenade = scenario_get_game_globals()->grenades.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, _unit_grenade_covenant_plasma, s_game_globals_grenade) : NULL;

				frag_grenade_maximum_count = !frag_grenade ? 0 : frag_grenade->maximum_count;
				plasma_grenade_maximum_count = !plasma_grenade ? 0 : plasma_grenade->maximum_count;
			}

			if (TEST_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit))
			{
				frag_grenade_maximum_count = 1;
				plasma_grenade_maximum_count = 1;
			}
			else if (TEST_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit))
			{
				frag_grenade_maximum_count = 2;
				plasma_grenade_maximum_count = 2;
			}

			frag_count = frag_grenade_maximum_count;
			plasma_count = 0;

			if (!TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _generic_starting_equipment_bit))
			{
				handle_custom_starting_equipment(unit_index, &frag_count, &plasma_count);
			}

			if (game_engine_infinite_grenades_internal())
			{
				frag_count = frag_grenade_maximum_count;
				plasma_count = plasma_grenade_maximum_count;
			}

			if (unit_index != NONE)
			{
				unit_datum *unit = unit_get(unit_index);

				switch (game_engine_globals.variant->universal_variant.weapon_set)
				{
				case _game_engine_weapons_no_grenades:
					if (!game_engine_infinite_grenades_internal())
					{
						frag_count = 0;
						plasma_count = 0;
					}

					break;

				case _game_engine_weapons_plasma_weapons:
					plasma_count += frag_count;
					frag_count = 0;
					break;

				case _game_engine_weapons_human:
					frag_count += plasma_count;
					plasma_count = 0;
					break;
				}

				frag_count = MIN(frag_count, frag_grenade_maximum_count);
				plasma_count = MIN(plasma_count, plasma_grenade_maximum_count);
				unit->unit.grenade_counts[_unit_grenade_human_fragmentation] = (char)frag_count;
				unit->unit.grenade_counts[_unit_grenade_covenant_plasma] = (char)plasma_count;
			}
		}
	}
}

static void handle_custom_starting_equipment(long unit_index, long *frag_count, long *plasma_count)
{
	scenario *scenario = global_scenario_get();
	long starting_equipment_index;

	for (starting_equipment_index = 0; starting_equipment_index < scenario->starting_equipment.count; starting_equipment_index++)
	{
		scenario_starting_equipment *starting_equipment = TAG_BLOCK_GET_ELEMENT(&scenario->starting_equipment, starting_equipment_index, scenario_starting_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(starting_equipment->game_type), starting_equipment->game_type))
		{
			bool first = true;
			long itr;

			for (itr = 0; itr < MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS; itr++)
			{
				if (starting_equipment->item_collection[itr].index != NONE)
				{
					long definition_index = random_item(starting_equipment->item_collection[itr].index);
					object_placement_data placement_data;
					long object_index;

					object_placement_data_new(&placement_data, definition_index, NONE);
					object_index = object_new(&placement_data);

					if (object_index != NONE)
					{
						item_datum *item = item_get(object_index);

						if (first || !unit_has_weapon_definition_index(unit_index, item->definition_index))
						{
							unit_add_weapon_to_inventory(unit_index, object_index, first ? _unit_add_weapon_as_only_weapon : _unit_add_weapon_normally);
							first = false;
						}
						else
						{
							object_delete(object_index);
						}
					}
				}
			}

			if (TEST_FLAG(starting_equipment->flags, _netgame_starting_equipment_flag_no_grenades_bit))
			{
				*frag_count = 0;
				*plasma_count = 0;
			}

			if (TEST_FLAG(starting_equipment->flags, _netgame_starting_equipment_flag_plasma_grenades_bit))
			{
				*plasma_count += *frag_count;
				*frag_count = 0;
			}

			break;
		}
	}
}

bool game_engine_running(void)
{
	bool running = game_engine_globals.engine != NULL;

	return running;
}

real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index)
{
	real multiplier = 1.0f;

	if (game_engine_globals.engine)
	{
		multiplier = 1.0f / PIN(game_engine_globals.variant->universal_variant.health, 0.25f, 4.0f);
	}

	if (attacker_player_index != NONE && defender_player_index != NONE && game_engine_globals.engine)
	{
		if (game_engine_test_trait(attacker_player_index, _game_trait_extra_damage))
		{
			multiplier *= 1.5f;
		}

		if (game_engine_test_trait(defender_player_index, _game_trait_damage_resistant))
		{
			multiplier *= 0.5f;
		}
	}

	return multiplier;
}

bool game_engine_can_score(void)
{
	bool result = true;

	if (game_engine_globals.engine)
	{
		result = game_engine_globals.mode == game_engine_mode_active;
	}

	return result;
}

bool game_engine_in_postgame(void)
{
	bool result = false;

	if (game_engine_globals.engine)
	{
		switch (game_engine_globals.mode)
		{
		case game_engine_mode_postgame_rasterize_delay:
		case game_engine_mode_postgame_rasterize:
			result = true;
			break;
		}
	}

	return result;
}

static void game_engine_update_teleporter(long player_index)
{
	static long blocked_message_delay = 0;
	static short fade_function = 0;
	static short screen_flash_type = _screen_flash_type_tint;
	static real duration = 1.0f;
	static real max_intensity = 1.0f;
	static real alpha = 0.5f;
	static real red = 0.35f;
	static real green = 1.0f;
	static real blue = 0.35f;

	scenario *scenario = global_scenario_get();
	player_datum *player = player_get(player_index);
	real teleport_radius = 0.5f;
	real reset_radius = 1.0f;
	unit_datum *unit;
	long src_flag_index;

	if (player->unit_index == NONE)
	{
		return;
	}

	unit = unit_get(player->unit_index);

	if (player->multiplayer.teleporter_index != NONE)
	{
		scenario_netgame_flag *teleporter_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, player->multiplayer.teleporter_index, scenario_netgame_flag);
		real distance = distance_squared3d(&teleporter_flag->position, &unit->object.position);

		if (distance > reset_radius * reset_radius)
		{
			player->multiplayer.teleporter_index = NONE;
		}
	}

	src_flag_index = find_netgame_flag(&unit->object.position, teleport_radius, 0.0f, _netgame_flag_teleporter_source, NONE);

	if (src_flag_index != NONE && src_flag_index != player->multiplayer.teleporter_index)
	{
		scenario_netgame_flag *src_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, src_flag_index, scenario_netgame_flag);
		long dst_flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_teleporter_target, src_flag->team_index);

		if (dst_flag_index != NONE)
		{
			scenario_netgame_flag *dst_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, dst_flag_index, scenario_netgame_flag);
			unit_datum *unit = unit_get(player->unit_index);
			real_vector3d forward = unit->object.forward;
			real angle;

			{
				player_datum *player = player_get(player_index);
				real our_width;
				real our_height;
				real_point3d our_pos;
				collision_feature_list features;

				biped_get_physics_pill(player->unit_index, &our_pos, &our_height, &our_width);
				our_pos = dst_flag->position;

				if (collision_get_features_in_sphere(TELEPORTER_COLLISION_TEST_FLAGS, &our_pos, 2.0f * our_width + our_height, our_height, our_width, NONE, &features))
				{
					collision_plane coll_plane;

					if (collision_features_test_point(&features, &our_pos, &coll_plane))
					{
						if (coll_plane.object_index != NONE)
						{
							object_datum *object = object_get(coll_plane.object_index);

							if (TEST_FLAG(_object_mask_unit, object->object.type))
							{
								unit_datum *blocking_unit = unit_get(coll_plane.object_index);

								if (blocking_unit->unit.player_index != NONE)
								{
									player_datum *blocking_player = player_get(blocking_unit->unit.player_index);

									blocking_player->is_blocking_teleporter = true;
									blocking_player->telefrag_timeout++;
								}
							}
						}

						if (blocked_message_delay > 0)
						{
							blocked_message_delay--;
						}
						else
						{
							wchar_t const *string;

							blocked_message_delay = 4 * TICKS_PER_SECOND;
							string = user_interface_global_string_get(_string_teleporter_is_blocked);
							hud_print_message(player->user_index, string);
						}

						return;
					}
				}
			}

			if (player->user_index != NONE)
			{
				game_engine_play_multiplayer_sound(_multiplayer_sound_teleporter_activate);
			}

			if (player->user_index != NONE)
			{
				screen_flash_definition screen_flash = { 0 };

				screen_flash.fade_function = fade_function;
				screen_flash.type = screen_flash_type;
				screen_flash.priority = _screen_flash_high_priority;
				screen_flash.duration = duration;
				screen_flash.max_intensity = max_intensity;
				screen_flash.zero_scale_factor = 0.0f;
				screen_flash.screen_flash_color.alpha = alpha;
				screen_flash.screen_flash_color.red = red;
				screen_flash.screen_flash_color.green = green;
				screen_flash.screen_flash_color.blue = blue;
				player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
			}

			angle = arctangent(forward.j, forward.i) + dst_flag->facing - src_flag->facing;
			forward.i = cosine(angle);
			forward.j = sine(angle);
			normalize3d(&forward);
			object_set_position(player->unit_index, &dst_flag->position, &forward, NULL);

			if (player->user_index != NONE)
			{
				player_control_set_facing(player->user_index, &forward);
			}

			player->multiplayer.teleporter_index = find_netgame_flag(&unit->object.position, reset_radius, 0.0f, _netgame_flag_teleporter_source, NONE);
		}
		else
		{
			error(_error_silent, "failed to teleport %d", src_flag->team_index);
		}
	}
}

real get_blink_alpha(void)
{
	long blink_period = 2700;
	long time = system_milliseconds() % blink_period;
	real phase = time * 3.14159265358979 * (1.0f / blink_period);
	real alpha = sin(phase);

	return alpha;
}

void game_engine_nonplayer_post_rasterize(void)
{
	if (game_engine_globals.engine)
	{
		switch (game_engine_globals.mode)
		{
		case game_engine_mode_active:
		case game_engine_mode_postgame_delay:
			break;

		case game_engine_mode_postgame_rasterize_delay:
		case game_engine_mode_postgame_rasterize:
		{
			rectangle2d window;
			long user_index;

			game_engine_post_rasterize_post_game();
			window.x0 = 0;
			window.x1 = 640;
			window.y0 = 0;
			window.y1 = 480;

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				rumble_player_clear(user_index);
			}

			break;
		}

		default:
			match_unreachable(THIS_FILE, 0xDA3);
			break;
		}
	}
}

real game_engine_get_distance_rating_for_spawn(long player_index, scenario_player *starting_location)
{
	player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;
	real minimum_distance = 0.25f;
	real near_distance = 1.0f;
	real enemy_min_distance = 2.0f;
	real enemy_maximum_distance = 5.0f;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			real_point3d player_position;
			real distance;

			object_get_origin(player->unit_index, &player_position);
			distance = distance3d(&player_position, &starting_location->position);

			if (game_engine_has_teams() && player->team_index == player_to_spawn->team_index && distance > minimum_distance)
			{
				continue;
			}

			if (distance < minimum_distance)
			{
				rating = 0.0f;
			}
			else if (distance < near_distance)
			{
				rating *= 0.1f;
			}

			if (player->team_index != player_to_spawn->team_index)
			{
				if (distance < enemy_min_distance)
				{
					rating = 0.0f;
				}
				else if (distance > enemy_maximum_distance)
				{
					rating *= 1.0f;
				}
				else
				{
					rating *= (distance - enemy_min_distance) / (enemy_maximum_distance - enemy_min_distance);
				}
			}
		}
	}

	return rating;
}

real game_engine_get_starting_location_rating(long player_index, scenario_player *starting_location)
{
	real rating;
	bool game_type_matches = match_game_type(game_engine_get_type(), NUMBEROF(starting_location->game_type), starting_location->game_type);

	if (!game_type_matches)
	{
		rating = 0.0f;
	}
	else if (nearby_vehicle(player_index, starting_location))
	{
		rating = 0.0f;
	}
	else
	{
		rating = default_starting_location_rate_function(player_index, starting_location);
	}

	return rating;
}

static real default_starting_location_rate_function(long player_index, scenario_player *starting_location)
{
	player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;

	if (game_engine_running() && game_engine_test_flag(_game_engine_spawn_point_obeys_teams_bit) && player_to_spawn->team_index != starting_location->team_index)
	{
		rating = 0.0f;
	}

	if (rating > 0.0f)
	{
		rating *= game_engine_get_distance_rating_for_spawn(player_index, starting_location);
	}

	if (game_engine_running() && rating > 0.0f && game_engine_has_teams())
	{
		rating *= game_engine_get_friendly_bonus(player_index, starting_location);
	}

	if (game_engine_running() && game_engine_globals.engine->starting_location_rating)
	{
		rating *= game_engine_globals.engine->starting_location_rating(player_index, starting_location);
	}

	return rating;
}

static real game_engine_get_friendly_bonus(long player_index, scenario_player *starting_location)
{
	player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;
	real friendly_count = 0.0f;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *other_player = player_iterator.get_datum();

		if (player_to_spawn->team_index == other_player->team_index && other_player->unit_index != NONE)
		{
			real min_distance = 1.0f;
			real max_distance = 6.0f;
			real_point3d player_position;
			real distance;

			object_get_origin(other_player->unit_index, &player_position);
			distance = distance3d(&player_position, &starting_location->position);

			if (distance >= min_distance && distance <= max_distance)
			{
				real bonus = 1.0f - (distance - min_distance) / (max_distance - min_distance);

				bonus = pow(bonus, 0.6f);
				friendly_count += bonus;
			}
		}
	}

	friendly_count = MIN(friendly_count, 3.0f);
	friendly_count *= 3.0f;
	friendly_count += 1.0f;
	rating *= friendly_count;

	return rating;
}

static bool nearby_vehicle(long player_index, scenario_player *starting_location)
{
	unsigned long type_flags = _object_mask_unit | _object_mask_item | _object_mask_control;
	long object_indices[16];
	location loc;
	short object_count;
	short object_index;

	scenario_location_from_point(&loc, &starting_location->position);
	object_count = objects_in_sphere(0, type_flags, &loc, &starting_location->position, 0.1f, object_indices, NUMBEROF(object_indices));

	for (object_index = 0; object_index < object_count; object_index++)
	{
		object_datum *object = object_get(object_indices[object_index]);
		vehicle_datum *vehicle;

		match_assert(THIS_FILE, 0xE50, object);

		if (object->object.type == _object_type_vehicle)
		{
			vehicle = vehicle_get(object_indices[object_index]);

			match_assert(THIS_FILE, 0xE55, vehicle);

			if (vehicle)
			{
				return true;
			}

			break;
		}
	}

	return false;
}

void game_engine_rasterize_message(wchar_t const *string, real alpha)
{
	font_id font = render_globals.player_window_count > 1 ? _split_screen_hud_message_font : _large_body_text_font;
	rectangle2d bounds = render.camera.window_bounds;
	real_argb_color color;
	real_argb_color shadow_color;

	color.red = 117.0f / 255.0f;
	color.green = 186.0f / 255.0f;
	color.blue = 1.0f;
	color.alpha = alpha;
	shadow_color.rgb = *global_real_rgb_black;
	shadow_color.alpha = alpha;
	offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
	bounds.y1 = (bounds.y1 + 5 * bounds.y0) / 6 + 9;
	bounds.y0 = bounds.y1 - 15;
	draw_string_set_draw_mode(font, NONE, 2, 0, &color, &shadow_color);
	draw_string_set_color(&color);
	rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, string);
	draw_string_set_format(NONE, 0, 0);
	draw_string_set_tab_stops(NULL, 0);
}

bool game_engine_picking_up(long unit_index, long item_index)
{
	bool allow_pick_up = true;

	if (game_engine_globals.engine)
	{
		weapon_datum *weapon = weapon_try_and_get(item_index);

		if (weapon && weapon_is_flag(item_index))
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag))
			{
				SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag, false);

				if (game_engine_globals.engine->weapon_drop)
				{
					game_engine_globals.engine->weapon_drop(item_index);
				}
			}

			SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag, true);

			if (game_engine_globals.engine->weapon_pickup)
			{
				long player_index = player_index_from_unit_index(unit_index);

				allow_pick_up = game_engine_globals.engine->weapon_pickup(item_index, player_index);
			}

			match_assert(THIS_FILE, 0xEBD, !allow_pick_up || !TEST_FLAG(weapon->weapon.flags, _weapon_must_be_readied_bit) || !unit_has_weapon_with_flag(unit_index, _weapon_must_be_readied_bit));
		}
	}

	return allow_pick_up;
}

short game_engine_player_get_custom_motion_sensor_positions(long player_index, real_point2d *points, char *goal_indices, short max_points)
{
	short count = 0;

	if (game_engine_globals.engine && game_engine_globals.variant->universal_variant.goal_radar == _radar_motion_tracker && player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long itr;

		for (itr = 0; itr < MAXIMUM_NETGAME_GOALS; itr++)
		{
			if (goal_matches_player(player, player_index, itr) && count < max_points)
			{
				goal_indices[count] = (char)itr;
				points[count] = *(real_point2d *)&global_goal[itr].position;
				count++;
			}
		}
	}

	return count;
}

static bool goal_matches_player(player_datum *player, long player_index, long goal_index)
{
	bool result = false;

	if (game_engine_running())
	{
		netgame_goal *goal = &global_goal[goal_index];

		if (game_engine_globals.engine->goal_matches_player)
		{
			if (goal->in_use)
			{
				result = game_engine_globals.engine->goal_matches_player(player_index, goal_index);
			}
		}
		else if (goal->in_use &&
			(goal->player_index == NONE || player_index == goal->player_index) &&
			(goal->team_index == NONE || player->team_index == goal->team_index) &&
			(goal->ignore_player_index == NONE || player_index != goal->ignore_player_index))
		{
			result = true;
		}
	}

	return result;
}

long get_flag_definition_index(void)
{
	long flag_definition_index = NONE;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_multiplayer_information *multiplayer_info = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information);

	flag_definition_index = multiplayer_info->flag.index;

	return flag_definition_index;
}

long get_ball_definition_index(void)
{
	long ball_definition_index = NONE;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_multiplayer_information *multiplayer_info = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information);

	ball_definition_index = multiplayer_info->ball.index;

	return ball_definition_index;
}

void game_engine_switch_to_postgame(void)
{
	if (game_engine_globals.mode == game_engine_mode_active)
	{
		if (global_network_game_server_get())
		{
			game_engine_globals.mode = game_engine_mode_postgame_delay;
			game_engine_globals.game_ending_timer = 7.0f;
		}
		else
		{
			game_engine_globals.mode = game_engine_mode_postgame_rasterize;
		}
	}
}

game_variant const *game_engine_get_variant(void)
{
	match_assert(THIS_FILE, 0xF3A, game_engine_globals.variant);

	return game_engine_globals.variant;
}

bool game_engine_get_goal_in_use(short index)
{
	return global_goal[index].in_use;
}

real_point3d game_engine_get_goal_position(short index)
{
	match_assert(THIS_FILE, 0xF46, global_goal[index].in_use);

	return global_goal[index].position;
}

void game_engine_set_goal_position(short index, real_point3d *position, real vertical_offset, char *descriptor, long player_index, short team_index, long ignore_player_index)
{
	real height_offset = 0.63f;

	global_goal[index].ignore_player_index = ignore_player_index;
	global_goal[index].nav_index = find_nav_point(descriptor);
	global_goal[index].in_use = true;
	global_goal[index].position = *position;
	global_goal[index].position.z += height_offset + vertical_offset;
	global_goal[index].team_index = team_index;
	global_goal[index].player_index = player_index;
}

void game_engine_clear_goal_position(short index)
{
	csmemset(&global_goal[index], 0, sizeof(global_goal[index]));
}

bool game_engine_get_builtin_variant(char const *name, game_variant *variant)
{
	bool found = false;
	long builtin_variant_index;

	match_assert(THIS_FILE, 0xF6A, name && variant);
	csmemset(variant, 0, sizeof(*variant));

	for (builtin_variant_index = 0; builtin_variant_index < NUMBEROF(g_builtin_variants); builtin_variant_index++)
	{
		if (!strcmp(name, g_builtin_variants[builtin_variant_index].name))
		{
			match_assert(THIS_FILE, 0xF71, g_builtin_variants[builtin_variant_index].build_variant);
			g_builtin_variants[builtin_variant_index].build_variant(variant);
			found = true;
			break;
		}
	}

	return found;
}

void game_engine_render_nav_points(long user_index)
{
	if (game_engine_globals.engine && game_engine_globals.variant->universal_variant.goal_radar == _radar_nav_point && user_index != NONE)
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				real_point3d head_position;
				long itr;

				unit_get_head_position(player->unit_index, &head_position);

				for (itr = 0; itr < MAXIMUM_NETGAME_GOALS; itr++)
				{
					if (goal_matches_player(player, player_index, itr))
					{
						long reference_object_index = NONE;

						custom_render_nav_point(user_index, &global_goal[itr].position, global_goal[itr].nav_index, hud_get_nav_point_render_type(user_index, &head_position, &global_goal[itr].position, reference_object_index));
					}
				}
			}
		}
	}
}

static bool game_engine_infinite_grenades_internal(void)
{
	bool result = false;

	if (!TEST_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit))
	{
		result = TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _infinite_grenades_bit);
	}

	return result;
}

bool game_engine_infinite_grenades(long player_index)
{
	bool result = false;

	if (game_engine_running() && player_index != NONE)
	{
		result = game_engine_infinite_grenades_internal();
	}

	return result;
}

bool game_engine_has_teams(void)
{
	bool result = false;

	if (game_engine_running())
	{
		result = game_engine_globals.variant->universal_variant.teams;
	}

	return result;
}

bool game_engine_display_team_indicators(void)
{
	bool result = false;

	if (game_engine_running())
	{
		result = TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _allow_friendly_navpoints_bit) && game_engine_globals.variant->universal_variant.teams;
	}

	return result;
}

bool game_engine_has_shield(long player_index)
{
	bool result = true;

	if (game_engine_running() && player_index != NONE)
	{
		result = !TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _no_shields_bit);
	}

	return result;
}

long game_engine_remap_object_definition(long definition_index)
{
	return definition_index;
}

bool game_engine_man_out(long player_index)
{
	player_datum *player = player_get(player_index);
	bool result = player->quit_out_of_game || game_engine_player_is_out_of_lives(player_index) || game_engine_player_is_odd_man_out(player_index);

	return result;
}

bool game_engine_get_state_message(long player_index, wchar_t *buffer, long buffer_length)
{
	bool result = false;

	if (game_engine_running())
	{
		player_datum *player = player_get(player_index);

		switch (player->multiplayer.state_message)
		{
		case game_engine_message_odd_man_out:
		case game_engine_message_out_of_lives:
		case game_engine_message_respawn_timer:
		case game_engine_message_waiting_for_space_to_clear:
			player->multiplayer.state_message = NONE;
			break;
		}

		if (player->unit_index == NONE)
		{
			long message;
			long message_data = 0;

			if (player->quit_out_of_game == true)
			{
				message = game_engine_message_player_quit_self;
			}
			else if (game_engine_player_is_out_of_lives(player_index))
			{
				message = game_engine_message_out_of_lives;
			}
			else if (game_engine_player_is_odd_man_out(player_index))
			{
				message = game_engine_message_odd_man_out;
			}
			else if (player->respawn_timer > 0)
			{
				message = game_engine_message_respawn_timer;
				message_data = player->respawn_timer / TICKS_PER_SECOND;
			}
			else
			{
				message = game_engine_message_waiting_for_space_to_clear;
			}

			result = multiplayer_message_internal(player_index, message, message_data, buffer, buffer_length);
		}
		else if (game_time_get() < 15 * TICKS_PER_SECOND)
		{
			result = multiplayer_message_internal(player_index, game_engine_message_press_back_for_score, NONE, buffer, buffer_length);
		}
		else if (player->multiplayer.state_message != NONE)
		{
			result = multiplayer_message_internal(player_index, player->multiplayer.state_message, player->multiplayer.state_message_data, buffer, buffer_length);
		}
	}

	return result;
}

void game_engine_state_message(long player_index, long message, long message_data)
{
	player_datum *player = player_get(player_index);

	player->multiplayer.state_message = message;
	player->multiplayer.state_message_data = message_data;
}

real_rgb_color game_engine_player_get_change_color(long player_index)
{
	player_datum *player = player_get(player_index);
	real_rgb_color color;

	if (game_engine_globals.variant->universal_variant.teams)
	{
		if (player->team_index == 0)
		{
			color = *global_real_rgb_red;
		}
		else
		{
			color = *global_real_rgb_blue;
		}
	}
	else
	{
		long color_index = player->primary_color_index;

		if (debug_player_color != NONE)
		{
			color_index = debug_player_color;
		}

		color = player_profile_get_rgb_color(color_index);
	}

	return color;
}

bool game_engine_player_has_flag(long player_index)
{
	bool result = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long unit_index = player->unit_index;

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			long index;

			for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
			{
				long weapon_index = unit->unit.weapon_object_indices[index];

				if (weapon_index != NONE && weapon_is_flag(weapon_index))
				{
					result = true;
					break;
				}
			}
		}
	}

	return result;
}

void game_engine_player_depower_active_camo(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
			{
				unit->unit.active_camouflage = MIN(unit->unit.active_camouflage, 0.5f);
			}
		}
	}
}

wchar_t *get_place_name(game_engine_place place)
{
	enum
	{
		maximum_places = 16,
		_place_name_even = 2 * maximum_places,
		_place_name_winning,
		_place_name_losing,
		_place_name_tied
	};

	wchar_t *string;
	long lookup_index = NONE;

	match_assert(THIS_FILE, 0x1207, place.place < maximum_places);

	if (TEST_FLAG(place.flags, _place_two_groups) && TEST_FLAG(place.flags, _place_tied))
	{
		lookup_index = _place_name_tied;
	}
	else if (TEST_FLAG(place.flags, _place_two_groups) && place.place == 0)
	{
		lookup_index = _place_name_winning;
	}
	else if (TEST_FLAG(place.flags, _place_two_groups) && place.place == 1)
	{
		lookup_index = _place_name_losing;
	}
	else if (TEST_FLAG(place.flags, _place_all_tied))
	{
		lookup_index = _place_name_even;
	}
	else if (TEST_FLAG(place.flags, _place_tied))
	{
		lookup_index = place.place + maximum_places;
	}
	else
	{
		lookup_index = place.place;
	}

	match_assert(THIS_FILE, 0x1222, NONE != lookup_index);
	string = (wchar_t *)user_interface_global_string_get(lookup_index + _string_first_place);

	return string;
}

game_engine_place game_engine_get_place(long player_index, get_score_type get_score_type)
{
	game_engine_place place;
	player_datum *this_player = player_get(player_index);
	bool all_tied = true;
	bool tied = false;
	long group_count = 1;

	place.place = 0;
	place.flags = 0;

	if (game_engine_globals.engine->get_score)
	{
		unsigned long compared_this_team = 0;
		long score = game_engine_globals.engine->get_score(player_index, get_score_type);
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *other_player = player_iterator.get_datum();
			bool different_group = get_score_type == _get_score_team ? other_player->team_index != this_player->team_index : player_iterator.get_index() != player_index;

			if (different_group && get_score_type == _get_score_team)
			{
				if (!TEST_FLAG(compared_this_team, other_player->team_index))
				{
					SET_FLAG(compared_this_team, other_player->team_index, true);
					different_group = true;
				}
				else
				{
					different_group = false;
				}
			}

			if (different_group)
			{
				long other_score = game_engine_globals.engine->get_score(player_iterator.get_index(), get_score_type);

				group_count++;

				if (other_score != score)
				{
					all_tied = false;
				}

				if (other_score > score)
				{
					place.place += 1;
				}
				else if (other_score == score)
				{
					tied = true;
				}
			}
		}
	}

	match_assert(THIS_FILE, 0x1268, (!all_tied || (tied)) || (1 == group_count));

	all_tied &= tied;
	SET_FLAG(place.flags, _place_team, get_score_type == _get_score_team);
	SET_FLAG(place.flags, _place_tied, tied);
	SET_FLAG(place.flags, _place_all_tied, all_tied);
	SET_FLAG(place.flags, _place_two_groups, group_count == 2);

	return place;
}

bool game_engine_hud_draw_motion_sensor(long player_index)
{
	bool result = true;

	if (game_engine_running())
	{
		bool goal_radar;

		result = false;
		result |= TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _allow_motion_tracker_bit);
		goal_radar = game_engine_globals.variant->universal_variant.goal_radar == _radar_motion_tracker;

		if (game_engine_globals.variant->game_engine_index == _game_engine_slayer && !game_engine_globals.variant->game_engine_variant.slayer.kill_in_order)
		{
			goal_radar = false;
		}

		result |= goal_radar;
	}

	return result;
}

bool game_engine_test_flag(long flag)
{
	bool result = false;

	if (game_engine_running() && game_engine_globals.engine->game_engine_test_flag)
	{
		result = game_engine_globals.engine->game_engine_test_flag(flag);
	}

	return result;
}

bool game_engine_test_trait(long player_index, long trait)
{
	bool result = false;

	if (game_engine_running() && !result && game_engine_globals.engine->game_engine_test_trait)
	{
		result = game_engine_globals.engine->game_engine_test_trait(player_index, trait);
	}

	return result;
}

long game_engine_did_player_win_default(long player_index)
{
	long result = 0;

	if (game_engine_globals.variant->universal_variant.teams)
	{
		long team0_score = game_engine_get_team_score(0);
		long team1_score = game_engine_get_team_score(1);
		player_datum *player = player_get(player_index);
		long winning_team;

		if (multiple_teams_alive())
		{
			winning_team = team0_score == team1_score ? NONE : team0_score <= team1_score;
		}
		else
		{
			winning_team = !team_has_players(0);
		}

		if (winning_team == NONE)
		{
			result = NONE;
		}
		else if (player->team_index == winning_team)
		{
			result = 1;
		}
		else
		{
			result = 0;
		}
	}
	else
	{
		statistic_buffer place;

		place = game_engine_get_player_place(player_index);

		if (is_place_tied(&place) && place_get_position(&place) == 0)
		{
			result = NONE;
		}
		else if (place_get_position(&place) == 0)
		{
			result = 1;
		}
		else
		{
			result = 0;
		}
	}

	return result;
}

static bool is_place_tied(statistic_buffer *buffer)
{
	bool tied = (buffer->place & STATISTIC_BUFFER_PLACE_TIED_FLAG) > 0;

	return tied;
}

static long place_get_position(statistic_buffer *buffer)
{
	long position = buffer->place & ~STATISTIC_BUFFER_PLACE_TIED_FLAG;

	return position;
}

static statistic_buffer game_engine_get_player_place(long player_index)
{
	statistic_buffer statistic_buffer[MAXIMUM_MULTIPLAYER_PLAYERS];
	long place = 0;
	bool inverse = false;

	populate_statistic_buffer(statistic_buffer, _postgame_statistic_ranking, inverse);

	while (true)
	{
		if (statistic_buffer[place].player_index == player_index)
		{
			break;
		}

		place++;
		match_assert(THIS_FILE, 0x384, place<MAXIMUM_MULTIPLAYER_PLAYERS);
	}

	return statistic_buffer[place];
}

long game_engine_did_player_win(long player_index)
{
	long result = 0;

	if (game_engine_running())
	{
		if (game_engine_globals.engine->game_engine_did_player_win)
		{
			result = game_engine_globals.engine->game_engine_did_player_win(player_index);
		}
		else
		{
			result = game_engine_did_player_win_default(player_index);
		}
	}

	return result;
}

static void game_engine_verify_current_map(void)
{
	netgame_flag_verify_team_exists(_netgame_flag_ctf_flag, 0, "NETGAME MAP FAILURE: missing ctf flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_ctf_flag, 1, "NETGAME MAP FAILURE: missing ctf flag [team %d]");
	netgame_flag_verify_no_team_duplicates(_netgame_flag_ctf_flag, "NETGAME MAP FAILURE: duplicate ctf flag [team %d]");
	netgame_flag_verify_team_range(_netgame_flag_ctf_flag, 0, 1, "NETGAME MAP FAILURE: ctf flag out of range [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_hill, 0, "NETGAME MAP FAILURE: missing hill flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_hill, 1, "NETGAME MAP FAILURE: missing hill flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_oddball_ball_spawn, 0, "NETGAME MAP FAILURE: missing oddball flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_oddball_ball_spawn, 1, "NETGAME MAP FAILURE: missing oddball flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_race_track, 0, "NETGAME MAP FAILURE: missing race flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_race_track, 1, "NETGAME MAP FAILURE: missing race flag [team %d]");
	netgame_flag_verify_no_team_duplicates(_netgame_flag_race_track, "NETGAME MAP FAILURE: duplicate race track flag [team %d]");
	netgame_verify_spawn_points(_game_engine_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 0 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 1 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_slayer, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for slayer %d/%d");
	netgame_verify_spawn_points(_game_engine_oddball, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for oddball %d/%d");
	netgame_verify_spawn_points(_game_engine_king, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for king %d/%d");
	netgame_verify_spawn_points(_game_engine_race, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for race %d/%d");
	netgame_verify_equipment(_game_engine_ctf, "NETGAME MAP FAILURE: failed to find any equipment for ctf");
	netgame_verify_equipment(_game_engine_slayer, "NETGAME MAP FAILURE: failed to find any equipment for slayer");
	netgame_verify_equipment(_game_engine_oddball, "NETGAME MAP FAILURE: failed to find any equipment for oddball");
	netgame_verify_equipment(_game_engine_king, "NETGAME MAP FAILURE: failed to find any equipment for king");
	netgame_verify_equipment(_game_engine_race, "NETGAME MAP FAILURE: failed to find any equipment for race");
}

static void netgame_flag_verify_team_exists(short type, short team, char *string)
{
	long flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, type, team);

	if (flag_index == NONE)
	{
		error(_error_silent, string, team);
	}
}

static void netgame_flag_verify_no_team_duplicates(short type, char *string)
{
	short netgame_flag_index;
	scenario *scenario = global_scenario_get();

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);
		short other_flag_index;

		if (type != netgame_flag->type)
		{
			continue;
		}

		for (other_flag_index = netgame_flag_index + 1; other_flag_index < scenario->netgame_flags.count; other_flag_index++)
		{
			scenario_netgame_flag *other_netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, other_flag_index, scenario_netgame_flag);

			if (type != other_netgame_flag->type)
			{
				continue;
			}

			if (other_netgame_flag->team_index == netgame_flag->team_index)
			{
				error(_error_silent, string, other_netgame_flag->team_index);
			}
		}
	}
}

static void netgame_flag_verify_team_range(short type, short min, short max, char *string)
{
	short netgame_flag_index;
	scenario *scenario = global_scenario_get();

	for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
	{
		scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, scenario_netgame_flag);

		if (type != netgame_flag->type)
		{
			continue;
		}

		if (netgame_flag->team_index < min || netgame_flag->team_index > max)
		{
			error(_error_silent, string, netgame_flag->team_index);
		}
	}
}

static void netgame_verify_spawn_points(short game_type, short team, short count, char *string)
{
	scenario *scenario = global_scenario_get();
	long found_count = 0;
	short starting_location_index;

	for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
	{
		scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, scenario_player);

		if (match_game_type(game_type, NUMBEROF(starting_location->game_type), starting_location->game_type))
		{
			found_count++;
		}
	}

	if (found_count < count)
	{
		error(_error_silent, string, found_count, count);
	}
}

static void netgame_verify_equipment(short game_type, char *string)
{
	short netgame_equipment_index;
	long count = 0;
	scenario *scenario = global_scenario_get();

	for (netgame_equipment_index = 0; netgame_equipment_index < scenario->netgame_equipment.count; netgame_equipment_index++)
	{
		scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_equipment, netgame_equipment_index, scenario_netgame_equipment);

		if (match_game_type(game_type, NUMBEROF(equipment->game_type), equipment->game_type))
		{
			count++;
		}
	}

	if (!count)
	{
		error(_error_silent, string);
	}
}

game_variant *build_game_variant_slayer(game_variant *result)
{
	game_variant classic_slayer = { 0 };

	ustrncpy(classic_slayer.human_readable_game_description, L"Slayer", NUMBEROF(classic_slayer.human_readable_game_description) - 1);
	classic_slayer.human_readable_game_description[NUMBEROF(classic_slayer.human_readable_game_description) - 1] = 0;
	classic_slayer.game_engine_index = _game_engine_slayer;
	SET_BIT(classic_slayer.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_slayer.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_slayer.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_slayer.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_slayer.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_slayer.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_slayer.universal_variant.goal_radar = _radar_motion_tracker;
	classic_slayer.universal_variant.health = 1.0f;
	classic_slayer.universal_variant.lives = 0;
	classic_slayer.universal_variant.odd_man_out = false;
	classic_slayer.universal_variant.respawn_time = 0;
	classic_slayer.universal_variant.respawn_time_growth = 0;
	classic_slayer.universal_variant.score_to_win = 15;
	classic_slayer.universal_variant.suicide_penalty = 150;
	classic_slayer.universal_variant.teams = false;
	classic_slayer.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_slayer.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	classic_slayer.game_engine_variant.slayer.no_death_bonus = true;
	classic_slayer.game_engine_variant.slayer.no_kill_penalty = false;
	classic_slayer.game_engine_variant.slayer.kill_in_order = false;
	classic_slayer.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_slayer;

	return result;
}

game_variant *build_game_variant_slayer_pro(game_variant *result)
{
	game_variant slayer_pro = { 0 };

	ustrncpy(slayer_pro.human_readable_game_description, L"Slayer Pro", NUMBEROF(slayer_pro.human_readable_game_description) - 1);
	slayer_pro.human_readable_game_description[NUMBEROF(slayer_pro.human_readable_game_description) - 1] = 0;
	slayer_pro.game_engine_index = _game_engine_slayer;
	SET_BIT(slayer_pro.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(slayer_pro.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(slayer_pro.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(slayer_pro.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(slayer_pro.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(slayer_pro.universal_variant.flags, _generic_starting_equipment_bit, true);
	slayer_pro.universal_variant.goal_radar = _radar_motion_tracker;
	slayer_pro.universal_variant.health = 1.0f;
	slayer_pro.universal_variant.lives = 0;
	slayer_pro.universal_variant.odd_man_out = false;
	slayer_pro.universal_variant.respawn_time = 0;
	slayer_pro.universal_variant.respawn_time_growth = 0;
	slayer_pro.universal_variant.score_to_win = 25;
	slayer_pro.universal_variant.suicide_penalty = 450;
	slayer_pro.universal_variant.teams = false;
	slayer_pro.universal_variant.weapon_set = _game_engine_weapons_normal;
	slayer_pro.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	slayer_pro.game_engine_variant.slayer.no_death_bonus = true;
	slayer_pro.game_engine_variant.slayer.no_kill_penalty = true;
	slayer_pro.game_engine_variant.slayer.kill_in_order = false;
	slayer_pro.flags = FLAG(_variant_is_system_default_bit);

	*result = slayer_pro;

	return result;
}

game_variant *build_game_variant_elimination(game_variant *result)
{
	game_variant elimination = { 0 };

	ustrncpy(elimination.human_readable_game_description, L"Elimination", NUMBEROF(elimination.human_readable_game_description) - 1);
	elimination.human_readable_game_description[NUMBEROF(elimination.human_readable_game_description) - 1] = 0;
	elimination.game_engine_index = _game_engine_slayer;
	SET_BIT(elimination.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(elimination.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(elimination.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(elimination.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(elimination.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(elimination.universal_variant.flags, _generic_starting_equipment_bit, false);
	elimination.universal_variant.goal_radar = _radar_motion_tracker;
	elimination.universal_variant.health = 1.0f;
	elimination.universal_variant.lives = 1;
	elimination.universal_variant.odd_man_out = false;
	elimination.universal_variant.respawn_time = 0;
	elimination.universal_variant.respawn_time_growth = 0;
	elimination.universal_variant.score_to_win = 25;
	elimination.universal_variant.suicide_penalty = 300;
	elimination.universal_variant.teams = false;
	elimination.universal_variant.weapon_set = _game_engine_weapons_normal;
	elimination.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	elimination.game_engine_variant.slayer.no_death_bonus = false;
	elimination.game_engine_variant.slayer.no_kill_penalty = false;
	elimination.game_engine_variant.slayer.kill_in_order = false;
	elimination.flags = FLAG(_variant_is_system_default_bit);

	*result = elimination;

	return result;
}

game_variant *build_game_variant_phantoms(game_variant *result)
{
	game_variant phantoms = { 0 };

	ustrncpy(phantoms.human_readable_game_description, L"Phantoms", NUMBEROF(phantoms.human_readable_game_description) - 1);
	phantoms.human_readable_game_description[NUMBEROF(phantoms.human_readable_game_description) - 1] = 0;
	phantoms.game_engine_index = _game_engine_slayer;
	SET_BIT(phantoms.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(phantoms.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(phantoms.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(phantoms.universal_variant.flags, _always_invisible_bit, true);
	SET_BIT(phantoms.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(phantoms.universal_variant.flags, _generic_starting_equipment_bit, false);
	phantoms.universal_variant.goal_radar = _radar_nav_point;
	phantoms.universal_variant.health = 1.0f;
	phantoms.universal_variant.lives = 0;
	phantoms.universal_variant.odd_man_out = false;
	phantoms.universal_variant.respawn_time = 150;
	phantoms.universal_variant.respawn_time_growth = 0;
	phantoms.universal_variant.score_to_win = 10;
	phantoms.universal_variant.suicide_penalty = 150;
	phantoms.universal_variant.teams = false;
	phantoms.universal_variant.weapon_set = _game_engine_weapons_normal;
	phantoms.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	phantoms.game_engine_variant.slayer.no_death_bonus = true;
	phantoms.game_engine_variant.slayer.no_kill_penalty = true;
	phantoms.game_engine_variant.slayer.kill_in_order = true;
	phantoms.flags = FLAG(_variant_is_system_default_bit);

	*result = phantoms;

	return result;
}

game_variant *build_game_variant_endurance(game_variant *result)
{
	game_variant endurance = { 0 };

	ustrncpy(endurance.human_readable_game_description, L"Endurance", NUMBEROF(endurance.human_readable_game_description) - 1);
	endurance.human_readable_game_description[NUMBEROF(endurance.human_readable_game_description) - 1] = 0;
	endurance.game_engine_index = _game_engine_slayer;
	SET_BIT(endurance.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(endurance.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(endurance.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(endurance.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(endurance.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(endurance.universal_variant.flags, _generic_starting_equipment_bit, false);
	endurance.universal_variant.goal_radar = _radar_motion_tracker;
	endurance.universal_variant.health = 1.0f;
	endurance.universal_variant.lives = 5;
	endurance.universal_variant.odd_man_out = true;
	endurance.universal_variant.respawn_time = 0;
	endurance.universal_variant.respawn_time_growth = 300;
	endurance.universal_variant.score_to_win = 10;
	endurance.universal_variant.suicide_penalty = 300;
	endurance.universal_variant.teams = false;
	endurance.universal_variant.weapon_set = _game_engine_weapons_normal;
	endurance.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	endurance.game_engine_variant.slayer.no_death_bonus = false;
	endurance.game_engine_variant.slayer.no_kill_penalty = false;
	endurance.game_engine_variant.slayer.kill_in_order = false;
	endurance.flags = FLAG(_variant_is_system_default_bit);

	*result = endurance;

	return result;
}

game_variant *build_game_variant_rockets(game_variant *result)
{
	game_variant rockets = { 0 };

	ustrncpy(rockets.human_readable_game_description, L"Rockets", NUMBEROF(rockets.human_readable_game_description) - 1);
	rockets.human_readable_game_description[NUMBEROF(rockets.human_readable_game_description) - 1] = 0;
	rockets.game_engine_index = _game_engine_slayer;
	SET_BIT(rockets.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(rockets.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(rockets.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(rockets.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(rockets.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(rockets.universal_variant.flags, _generic_starting_equipment_bit, true);
	rockets.universal_variant.goal_radar = _radar_nav_point;
	rockets.universal_variant.health = 1.0f;
	rockets.universal_variant.lives = 0;
	rockets.universal_variant.odd_man_out = false;
	rockets.universal_variant.respawn_time = 0;
	rockets.universal_variant.respawn_time_growth = 0;
	rockets.universal_variant.score_to_win = 25;
	rockets.universal_variant.suicide_penalty = 300;
	rockets.universal_variant.teams = false;
	rockets.universal_variant.weapon_set = _game_engine_weapons_rocket_launchers;
	rockets.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	rockets.game_engine_variant.slayer.no_death_bonus = false;
	rockets.game_engine_variant.slayer.no_kill_penalty = false;
	rockets.game_engine_variant.slayer.kill_in_order = false;
	rockets.flags = FLAG(_variant_is_system_default_bit);

	*result = rockets;

	return result;
}

game_variant *build_game_variant_snipers(game_variant *result)
{
	game_variant snipers = { 0 };

	ustrncpy(snipers.human_readable_game_description, L"Snipers", NUMBEROF(snipers.human_readable_game_description) - 1);
	snipers.human_readable_game_description[NUMBEROF(snipers.human_readable_game_description) - 1] = 0;
	snipers.game_engine_index = _game_engine_slayer;
	SET_BIT(snipers.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(snipers.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(snipers.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(snipers.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(snipers.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(snipers.universal_variant.flags, _generic_starting_equipment_bit, true);
	snipers.universal_variant.goal_radar = _radar_nav_point;
	snipers.universal_variant.health = 1.0f;
	snipers.universal_variant.lives = 0;
	snipers.universal_variant.odd_man_out = false;
	snipers.universal_variant.respawn_time = 0;
	snipers.universal_variant.respawn_time_growth = 150;
	snipers.universal_variant.score_to_win = 15;
	snipers.universal_variant.suicide_penalty = 300;
	snipers.universal_variant.teams = false;
	snipers.universal_variant.weapon_set = _game_engine_weapons_sniping;
	snipers.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	snipers.game_engine_variant.slayer.no_death_bonus = false;
	snipers.game_engine_variant.slayer.no_kill_penalty = false;
	snipers.game_engine_variant.slayer.kill_in_order = false;
	snipers.flags = FLAG(_variant_is_system_default_bit);

	*result = snipers;

	return result;
}

game_variant *build_game_variant_team_slayer(game_variant *result)
{
	game_variant team_slayer = { 0 };

	ustrncpy(team_slayer.human_readable_game_description, L"Team Slayer", NUMBEROF(team_slayer.human_readable_game_description) - 1);
	team_slayer.human_readable_game_description[NUMBEROF(team_slayer.human_readable_game_description) - 1] = 0;
	team_slayer.game_engine_index = _game_engine_slayer;
	SET_BIT(team_slayer.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(team_slayer.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(team_slayer.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(team_slayer.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(team_slayer.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(team_slayer.universal_variant.flags, _generic_starting_equipment_bit, false);
	team_slayer.universal_variant.goal_radar = _radar_motion_tracker;
	team_slayer.universal_variant.health = 1.0f;
	team_slayer.universal_variant.lives = 0;
	team_slayer.universal_variant.odd_man_out = false;
	team_slayer.universal_variant.respawn_time = 150;
	team_slayer.universal_variant.respawn_time_growth = 0;
	team_slayer.universal_variant.score_to_win = 50;
	team_slayer.universal_variant.suicide_penalty = 150;
	team_slayer.universal_variant.teams = true;
	team_slayer.universal_variant.weapon_set = _game_engine_weapons_normal;
	team_slayer.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	team_slayer.game_engine_variant.slayer.no_death_bonus = true;
	team_slayer.game_engine_variant.slayer.no_kill_penalty = true;
	team_slayer.game_engine_variant.slayer.kill_in_order = false;
	team_slayer.flags = FLAG(_variant_is_system_default_bit);

	*result = team_slayer;

	return result;
}

game_variant *build_game_variant_oddball(game_variant *result)
{
	game_variant classic_oddball = { 0 };

	ustrncpy(classic_oddball.human_readable_game_description, L"Oddball", NUMBEROF(classic_oddball.human_readable_game_description) - 1);
	classic_oddball.human_readable_game_description[NUMBEROF(classic_oddball.human_readable_game_description) - 1] = 0;
	classic_oddball.game_engine_index = _game_engine_oddball;
	SET_BIT(classic_oddball.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_oddball.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_oddball.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_oddball.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_oddball.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_oddball.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_oddball.universal_variant.goal_radar = _radar_nav_point;
	classic_oddball.universal_variant.health = 1.0f;
	classic_oddball.universal_variant.lives = 0;
	classic_oddball.universal_variant.odd_man_out = false;
	classic_oddball.universal_variant.respawn_time = 150;
	classic_oddball.universal_variant.respawn_time_growth = 0;
	classic_oddball.universal_variant.score_to_win = 2;
	classic_oddball.universal_variant.suicide_penalty = 150;
	classic_oddball.universal_variant.teams = false;
	classic_oddball.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_oddball.universal_variant.vehicle_set = _game_engine_vehicles_none;
	classic_oddball.game_engine_variant.oddball.ball_spawn_count = 1;
	classic_oddball.game_engine_variant.oddball.ball_spawn_delay = true;
	classic_oddball.game_engine_variant.oddball.random_start = false;
	classic_oddball.game_engine_variant.oddball.oddball_ball_type = _oddball_normal;
	classic_oddball.game_engine_variant.oddball.trait_with_ball = _game_trait_none;
	classic_oddball.game_engine_variant.oddball.trait_without_ball = _game_trait_none;
	classic_oddball.game_engine_variant.oddball.speed_with_ball = _oddball_speed_slow;
	classic_oddball.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_oddball;

	return result;
}

game_variant *build_game_variant_team_oddball(game_variant *result)
{
	game_variant team_oddball;

	ustrncpy(team_oddball.human_readable_game_description, L"Team Ball", NUMBEROF(team_oddball.human_readable_game_description) - 1);
	team_oddball.human_readable_game_description[NUMBEROF(team_oddball.human_readable_game_description) - 1] = 0;
	team_oddball.game_engine_index = _game_engine_oddball;
	SET_BIT(team_oddball.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(team_oddball.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(team_oddball.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(team_oddball.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(team_oddball.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(team_oddball.universal_variant.flags, _generic_starting_equipment_bit, false);
	team_oddball.universal_variant.goal_radar = _radar_nav_point;
	team_oddball.universal_variant.health = 1.0f;
	team_oddball.universal_variant.lives = 0;
	team_oddball.universal_variant.odd_man_out = false;
	team_oddball.universal_variant.respawn_time = 300;
	team_oddball.universal_variant.respawn_time_growth = 0;
	team_oddball.universal_variant.score_to_win = 2;
	team_oddball.universal_variant.suicide_penalty = 150;
	team_oddball.universal_variant.teams = true;
	team_oddball.universal_variant.weapon_set = _game_engine_weapons_normal;
	team_oddball.universal_variant.vehicle_set = _game_engine_vehicles_none;
	team_oddball.game_engine_variant.oddball.ball_spawn_count = 1;
	team_oddball.game_engine_variant.oddball.ball_spawn_delay = false;
	team_oddball.game_engine_variant.oddball.random_start = false;
	team_oddball.game_engine_variant.oddball.oddball_ball_type = _oddball_normal;
	team_oddball.game_engine_variant.oddball.trait_with_ball = _game_trait_none;
	team_oddball.game_engine_variant.oddball.trait_without_ball = _game_trait_none;
	team_oddball.game_engine_variant.oddball.speed_with_ball = _oddball_speed_slow;
	team_oddball.flags = FLAG(_variant_is_system_default_bit);

	*result = team_oddball;

	return result;
}

game_variant *build_game_variant_reverse_tag(game_variant *result)
{
	game_variant reverse_tag = { 0 };

	ustrncpy(reverse_tag.human_readable_game_description, L"Reverse Tag", NUMBEROF(reverse_tag.human_readable_game_description) - 1);
	reverse_tag.human_readable_game_description[NUMBEROF(reverse_tag.human_readable_game_description) - 1] = 0;
	reverse_tag.game_engine_index = _game_engine_oddball;
	SET_BIT(reverse_tag.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(reverse_tag.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(reverse_tag.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(reverse_tag.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(reverse_tag.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(reverse_tag.universal_variant.flags, _generic_starting_equipment_bit, false);
	reverse_tag.universal_variant.goal_radar = _radar_nav_point;
	reverse_tag.universal_variant.health = 1.0f;
	reverse_tag.universal_variant.lives = 0;
	reverse_tag.universal_variant.odd_man_out = false;
	reverse_tag.universal_variant.respawn_time = 150;
	reverse_tag.universal_variant.respawn_time_growth = 0;
	reverse_tag.universal_variant.score_to_win = 2;
	reverse_tag.universal_variant.suicide_penalty = 150;
	reverse_tag.universal_variant.teams = false;
	reverse_tag.universal_variant.weapon_set = _game_engine_weapons_normal;
	reverse_tag.universal_variant.vehicle_set = _game_engine_vehicles_none;
	reverse_tag.game_engine_variant.oddball.ball_spawn_count = 1;
	reverse_tag.game_engine_variant.oddball.ball_spawn_delay = true;
	reverse_tag.game_engine_variant.oddball.random_start = false;
	reverse_tag.game_engine_variant.oddball.oddball_ball_type = _oddball_magic;
	reverse_tag.game_engine_variant.oddball.trait_with_ball = _game_trait_none;
	reverse_tag.game_engine_variant.oddball.trait_without_ball = _game_trait_none;
	reverse_tag.game_engine_variant.oddball.speed_with_ball = _oddball_speed_slow;
	reverse_tag.flags = FLAG(_variant_is_system_default_bit);

	*result = reverse_tag;

	return result;
}

game_variant *build_game_variant_accumulation(game_variant *result)
{
	game_variant accumulation = { 0 };

	ustrncpy(accumulation.human_readable_game_description, L"Accumulate", NUMBEROF(accumulation.human_readable_game_description) - 1);
	accumulation.human_readable_game_description[NUMBEROF(accumulation.human_readable_game_description) - 1] = 0;
	accumulation.game_engine_index = _game_engine_oddball;
	SET_BIT(accumulation.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(accumulation.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(accumulation.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(accumulation.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(accumulation.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(accumulation.universal_variant.flags, _generic_starting_equipment_bit, false);
	accumulation.universal_variant.goal_radar = _radar_none;
	accumulation.universal_variant.health = 1.0f;
	accumulation.universal_variant.lives = 0;
	accumulation.universal_variant.odd_man_out = false;
	accumulation.universal_variant.respawn_time = 150;
	accumulation.universal_variant.respawn_time_growth = 0;
	accumulation.universal_variant.score_to_win = 5;
	accumulation.universal_variant.suicide_penalty = 150;
	accumulation.universal_variant.teams = false;
	accumulation.universal_variant.weapon_set = _game_engine_weapons_normal;
	accumulation.universal_variant.vehicle_set = _game_engine_vehicles_none;
	accumulation.game_engine_variant.oddball.ball_spawn_count = 16;
	accumulation.game_engine_variant.oddball.ball_spawn_delay = false;
	accumulation.game_engine_variant.oddball.random_start = false;
	accumulation.game_engine_variant.oddball.trait_with_ball = _game_trait_none;
	accumulation.game_engine_variant.oddball.trait_without_ball = _game_trait_none;
	accumulation.game_engine_variant.oddball.oddball_ball_type = _oddball_magic;
	accumulation.flags = FLAG(_variant_is_system_default_bit);

	*result = accumulation;

	return result;
}

game_variant *build_game_variant_juggernaut(game_variant *result)
{
	game_variant juggernaut = { 0 };

	ustrncpy(juggernaut.human_readable_game_description, L"Juggernaut", NUMBEROF(juggernaut.human_readable_game_description) - 1);
	juggernaut.human_readable_game_description[NUMBEROF(juggernaut.human_readable_game_description) - 1] = 0;
	juggernaut.game_engine_index = _game_engine_oddball;
	SET_BIT(juggernaut.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(juggernaut.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(juggernaut.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(juggernaut.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(juggernaut.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(juggernaut.universal_variant.flags, _generic_starting_equipment_bit, false);
	juggernaut.universal_variant.goal_radar = _radar_nav_point;
	juggernaut.universal_variant.health = 1.0f;
	juggernaut.universal_variant.lives = 0;
	juggernaut.universal_variant.odd_man_out = false;
	juggernaut.universal_variant.respawn_time = 150;
	juggernaut.universal_variant.respawn_time_growth = 0;
	juggernaut.universal_variant.score_to_win = 10;
	juggernaut.universal_variant.suicide_penalty = 150;
	juggernaut.universal_variant.teams = false;
	juggernaut.universal_variant.weapon_set = _game_engine_weapons_normal;
	juggernaut.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	juggernaut.game_engine_variant.oddball.ball_spawn_count = 1;
	juggernaut.game_engine_variant.oddball.ball_spawn_delay = false;
	juggernaut.game_engine_variant.oddball.random_start = false;
	juggernaut.game_engine_variant.oddball.trait_with_ball = _game_trait_extra_damage;
	juggernaut.game_engine_variant.oddball.trait_without_ball = _game_trait_none;
	juggernaut.game_engine_variant.oddball.oddball_ball_type = _oddball_terminator;
	juggernaut.flags = FLAG(_variant_is_system_default_bit);

	*result = juggernaut;

	return result;
}

game_variant *build_game_variant_stalker(game_variant *result)
{
	game_variant stalker = { 0 };

	ustrncpy(stalker.human_readable_game_description, L"Stalker", NUMBEROF(stalker.human_readable_game_description) - 1);
	stalker.human_readable_game_description[NUMBEROF(stalker.human_readable_game_description) - 1] = 0;
	stalker.game_engine_index = _game_engine_oddball;
	SET_BIT(stalker.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(stalker.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(stalker.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(stalker.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(stalker.universal_variant.flags, _allow_motion_tracker_bit, false);
	SET_BIT(stalker.universal_variant.flags, _generic_starting_equipment_bit, false);
	stalker.universal_variant.goal_radar = _radar_motion_tracker;
	stalker.universal_variant.health = 1.0f;
	stalker.universal_variant.lives = 0;
	stalker.universal_variant.odd_man_out = false;
	stalker.universal_variant.respawn_time = 150;
	stalker.universal_variant.respawn_time_growth = 0;
	stalker.universal_variant.score_to_win = 10;
	stalker.universal_variant.suicide_penalty = 150;
	stalker.universal_variant.teams = false;
	stalker.universal_variant.weapon_set = _game_engine_weapons_normal;
	stalker.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	stalker.game_engine_variant.oddball.ball_spawn_count = 1;
	stalker.game_engine_variant.oddball.ball_spawn_delay = false;
	stalker.game_engine_variant.oddball.random_start = false;
	stalker.game_engine_variant.oddball.trait_with_ball = _game_trait_invisible;
	stalker.game_engine_variant.oddball.trait_without_ball = _game_trait_damage_resistant;
	stalker.game_engine_variant.oddball.oddball_ball_type = _oddball_terminator;
	stalker.game_engine_variant.oddball.speed_with_ball = _oddball_speed_faster;
	stalker.flags = FLAG(_variant_is_system_default_bit);

	*result = stalker;

	return result;
}

game_variant *build_game_variant_king(game_variant *result)
{
	game_variant classic_king = { 0 };

	ustrncpy(classic_king.human_readable_game_description, L"King", NUMBEROF(classic_king.human_readable_game_description) - 1);
	classic_king.human_readable_game_description[NUMBEROF(classic_king.human_readable_game_description) - 1] = 0;
	classic_king.game_engine_index = _game_engine_king;
	SET_BIT(classic_king.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_king.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_king.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_king.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_king.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_king.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_king.universal_variant.goal_radar = _radar_nav_point;
	classic_king.universal_variant.health = 1.0f;
	classic_king.universal_variant.lives = 0;
	classic_king.universal_variant.odd_man_out = false;
	classic_king.universal_variant.respawn_time = 150;
	classic_king.universal_variant.respawn_time_growth = 0;
	classic_king.universal_variant.score_to_win = 2;
	classic_king.universal_variant.suicide_penalty = 150;
	classic_king.universal_variant.teams = false;
	classic_king.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_king.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	classic_king.game_engine_variant.king.moving_hill = false;
	classic_king.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_king;

	return result;
}

game_variant *build_game_variant_king_pro(game_variant *result)
{
	game_variant king_pro = { 0 };

	ustrncpy(king_pro.human_readable_game_description, L"King Pro", NUMBEROF(king_pro.human_readable_game_description) - 1);
	king_pro.human_readable_game_description[NUMBEROF(king_pro.human_readable_game_description) - 1] = 0;
	king_pro.game_engine_index = _game_engine_king;
	SET_BIT(king_pro.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(king_pro.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(king_pro.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(king_pro.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(king_pro.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(king_pro.universal_variant.flags, _generic_starting_equipment_bit, true);
	king_pro.universal_variant.goal_radar = _radar_nav_point;
	king_pro.universal_variant.health = 1.0f;
	king_pro.universal_variant.lives = 0;
	king_pro.universal_variant.odd_man_out = false;
	king_pro.universal_variant.respawn_time = 300;
	king_pro.universal_variant.respawn_time_growth = 0;
	king_pro.universal_variant.score_to_win = 2;
	king_pro.universal_variant.suicide_penalty = 450;
	king_pro.universal_variant.teams = false;
	king_pro.universal_variant.weapon_set = _game_engine_weapons_normal;
	king_pro.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	king_pro.game_engine_variant.king.moving_hill = false;
	king_pro.flags = FLAG(_variant_is_system_default_bit);

	*result = king_pro;

	return result;
}

game_variant *build_game_variant_crazy_king(game_variant *result)
{
	game_variant crazy_king = { 0 };

	ustrncpy(crazy_king.human_readable_game_description, L"Crazy King", NUMBEROF(crazy_king.human_readable_game_description) - 1);
	crazy_king.human_readable_game_description[NUMBEROF(crazy_king.human_readable_game_description) - 1] = 0;
	crazy_king.game_engine_index = _game_engine_king;
	SET_BIT(crazy_king.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(crazy_king.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(crazy_king.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(crazy_king.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(crazy_king.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(crazy_king.universal_variant.flags, _generic_starting_equipment_bit, false);
	crazy_king.universal_variant.goal_radar = _radar_nav_point;
	crazy_king.universal_variant.health = 1.0f;
	crazy_king.universal_variant.lives = 0;
	crazy_king.universal_variant.odd_man_out = false;
	crazy_king.universal_variant.respawn_time = 0;
	crazy_king.universal_variant.respawn_time_growth = 0;
	crazy_king.universal_variant.score_to_win = 2;
	crazy_king.universal_variant.suicide_penalty = 150;
	crazy_king.universal_variant.teams = false;
	crazy_king.universal_variant.weapon_set = _game_engine_weapons_normal;
	crazy_king.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	crazy_king.game_engine_variant.king.moving_hill = true;
	crazy_king.flags = FLAG(_variant_is_system_default_bit);

	*result = crazy_king;

	return result;
}

game_variant *build_game_variant_team_king(game_variant *result)
{
	game_variant team_king = { 0 };

	ustrncpy(team_king.human_readable_game_description, L"Team King", NUMBEROF(team_king.human_readable_game_description) - 1);
	team_king.human_readable_game_description[NUMBEROF(team_king.human_readable_game_description) - 1] = 0;
	team_king.game_engine_index = _game_engine_king;
	SET_BIT(team_king.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(team_king.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(team_king.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(team_king.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(team_king.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(team_king.universal_variant.flags, _generic_starting_equipment_bit, false);
	team_king.universal_variant.goal_radar = _radar_nav_point;
	team_king.universal_variant.health = 1.0f;
	team_king.universal_variant.lives = 0;
	team_king.universal_variant.odd_man_out = false;
	team_king.universal_variant.respawn_time = 300;
	team_king.universal_variant.respawn_time_growth = 0;
	team_king.universal_variant.score_to_win = 5;
	team_king.universal_variant.suicide_penalty = 150;
	team_king.universal_variant.teams = true;
	team_king.universal_variant.weapon_set = _game_engine_weapons_normal;
	team_king.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	team_king.game_engine_variant.king.moving_hill = true;
	team_king.flags = FLAG(_variant_is_system_default_bit);

	*result = team_king;

	return result;
}

game_variant *build_game_variant_ctf(game_variant *result)
{
	game_variant classic_ctf = { 0 };

	ustrncpy(classic_ctf.human_readable_game_description, L"CTF", NUMBEROF(classic_ctf.human_readable_game_description) - 1);
	classic_ctf.human_readable_game_description[NUMBEROF(classic_ctf.human_readable_game_description) - 1] = 0;
	classic_ctf.game_engine_index = _game_engine_ctf;
	SET_BIT(classic_ctf.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_ctf.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_ctf.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_ctf.universal_variant.goal_radar = _radar_nav_point;
	classic_ctf.universal_variant.health = 1.0f;
	classic_ctf.universal_variant.lives = 0;
	classic_ctf.universal_variant.odd_man_out = false;
	classic_ctf.universal_variant.respawn_time = 90;
	classic_ctf.universal_variant.respawn_time_growth = 0;
	classic_ctf.universal_variant.score_to_win = 3;
	classic_ctf.universal_variant.suicide_penalty = 150;
	classic_ctf.universal_variant.teams = true;
	classic_ctf.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_ctf.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	classic_ctf.game_engine_variant.ctf.assault = false;
	classic_ctf.game_engine_variant.ctf.flag_at_home_to_score = false;
	classic_ctf.game_engine_variant.ctf.flag_must_reset = false;
	classic_ctf.game_engine_variant.ctf.reset_on_capture = false;
	classic_ctf.game_engine_variant.ctf.single_flag_time = 0;
	classic_ctf.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_ctf;

	return result;
}

game_variant *build_game_variant_ctf_pro(game_variant *result)
{
	game_variant ctf_pro = { 0 };

	ustrncpy(ctf_pro.human_readable_game_description, L"CTF Pro", NUMBEROF(ctf_pro.human_readable_game_description) - 1);
	ctf_pro.human_readable_game_description[NUMBEROF(ctf_pro.human_readable_game_description) - 1] = 0;
	ctf_pro.game_engine_index = _game_engine_ctf;
	SET_BIT(ctf_pro.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(ctf_pro.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(ctf_pro.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(ctf_pro.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(ctf_pro.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(ctf_pro.universal_variant.flags, _generic_starting_equipment_bit, true);
	ctf_pro.universal_variant.goal_radar = _radar_nav_point;
	ctf_pro.universal_variant.health = 1.0f;
	ctf_pro.universal_variant.lives = 0;
	ctf_pro.universal_variant.odd_man_out = false;
	ctf_pro.universal_variant.respawn_time = 150;
	ctf_pro.universal_variant.respawn_time_growth = 0;
	ctf_pro.universal_variant.score_to_win = 3;
	ctf_pro.universal_variant.suicide_penalty = 210;
	ctf_pro.universal_variant.teams = true;
	ctf_pro.universal_variant.weapon_set = _game_engine_weapons_normal;
	ctf_pro.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	ctf_pro.game_engine_variant.ctf.assault = false;
	ctf_pro.game_engine_variant.ctf.flag_at_home_to_score = true;
	ctf_pro.game_engine_variant.ctf.flag_must_reset = false;
	ctf_pro.game_engine_variant.ctf.reset_on_capture = false;
	ctf_pro.game_engine_variant.ctf.single_flag_time = 0;
	ctf_pro.flags = FLAG(_variant_is_system_default_bit);

	*result = ctf_pro;

	return result;
}

game_variant *build_game_variant_invasion(game_variant *result)
{
	game_variant invasion = { 0 };

	ustrncpy(invasion.human_readable_game_description, L"Invasion", NUMBEROF(invasion.human_readable_game_description) - 1);
	invasion.human_readable_game_description[NUMBEROF(invasion.human_readable_game_description) - 1] = 0;
	invasion.game_engine_index = _game_engine_ctf;
	SET_BIT(invasion.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(invasion.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(invasion.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(invasion.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(invasion.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(invasion.universal_variant.flags, _generic_starting_equipment_bit, false);
	invasion.universal_variant.goal_radar = _radar_nav_point;
	invasion.universal_variant.health = 1.0f;
	invasion.universal_variant.lives = 0;
	invasion.universal_variant.odd_man_out = false;
	invasion.universal_variant.respawn_time = 0;
	invasion.universal_variant.respawn_time_growth = 0;
	invasion.universal_variant.score_to_win = 3;
	invasion.universal_variant.suicide_penalty = 150;
	invasion.universal_variant.teams = true;
	invasion.universal_variant.weapon_set = _game_engine_weapons_normal;
	invasion.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	invasion.game_engine_variant.ctf.assault = true;
	invasion.game_engine_variant.ctf.flag_at_home_to_score = false;
	invasion.game_engine_variant.ctf.flag_must_reset = false;
	invasion.game_engine_variant.ctf.reset_on_capture = false;
	invasion.game_engine_variant.ctf.single_flag_time = 0;
	invasion.flags = FLAG(_variant_is_system_default_bit);

	*result = invasion;

	return result;
}

game_variant *build_game_variant_iron_ctf(game_variant *result)
{
	game_variant classic_ctf = { 0 };

	ustrncpy(classic_ctf.human_readable_game_description, L"Iron CTF", NUMBEROF(classic_ctf.human_readable_game_description) - 1);
	classic_ctf.human_readable_game_description[NUMBEROF(classic_ctf.human_readable_game_description) - 1] = 0;
	classic_ctf.game_engine_index = _game_engine_ctf;
	SET_BIT(classic_ctf.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_ctf.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_ctf.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_ctf.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_ctf.universal_variant.goal_radar = _radar_nav_point;
	classic_ctf.universal_variant.health = 2.0f;
	classic_ctf.universal_variant.lives = 0;
	classic_ctf.universal_variant.odd_man_out = false;
	classic_ctf.universal_variant.respawn_time = 450;
	classic_ctf.universal_variant.respawn_time_growth = 0;
	classic_ctf.universal_variant.score_to_win = 3;
	classic_ctf.universal_variant.suicide_penalty = 150;
	classic_ctf.universal_variant.teams = true;
	classic_ctf.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_ctf.universal_variant.vehicle_set = _game_engine_vehicles_tank;
	classic_ctf.game_engine_variant.ctf.assault = false;
	classic_ctf.game_engine_variant.ctf.flag_at_home_to_score = false;
	classic_ctf.game_engine_variant.ctf.flag_must_reset = true;
	classic_ctf.game_engine_variant.ctf.reset_on_capture = false;
	classic_ctf.game_engine_variant.ctf.single_flag_time = 0;
	classic_ctf.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_ctf;

	return result;
}

game_variant *build_game_variant_race(game_variant *result)
{
	game_variant classic_race = { 0 };

	ustrncpy(classic_race.human_readable_game_description, L"Race", NUMBEROF(classic_race.human_readable_game_description) - 1);
	classic_race.human_readable_game_description[NUMBEROF(classic_race.human_readable_game_description) - 1] = 0;
	classic_race.game_engine_index = _game_engine_race;
	SET_BIT(classic_race.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(classic_race.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(classic_race.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(classic_race.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(classic_race.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(classic_race.universal_variant.flags, _generic_starting_equipment_bit, false);
	classic_race.universal_variant.goal_radar = _radar_nav_point;
	classic_race.universal_variant.health = 1.0f;
	classic_race.universal_variant.lives = 0;
	classic_race.universal_variant.odd_man_out = false;
	classic_race.universal_variant.respawn_time = 0;
	classic_race.universal_variant.respawn_time_growth = 0;
	classic_race.universal_variant.score_to_win = 3;
	classic_race.universal_variant.suicide_penalty = 300;
	classic_race.universal_variant.teams = false;
	classic_race.universal_variant.weapon_set = _game_engine_weapons_normal;
	classic_race.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	classic_race.game_engine_variant.race.race_type = _race_type_normal;
	classic_race.game_engine_variant.race.team_scoring = _race_team_scoring_min;
	classic_race.flags = FLAG(_variant_is_system_default_bit);

	*result = classic_race;

	return result;
}

game_variant *build_game_variant_rally(game_variant *result)
{
	game_variant free_race = { 0 };

	ustrncpy(free_race.human_readable_game_description, L"Rally", NUMBEROF(free_race.human_readable_game_description) - 1);
	free_race.human_readable_game_description[NUMBEROF(free_race.human_readable_game_description) - 1] = 0;
	free_race.game_engine_index = _game_engine_race;
	SET_BIT(free_race.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(free_race.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(free_race.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(free_race.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(free_race.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(free_race.universal_variant.flags, _generic_starting_equipment_bit, false);
	free_race.universal_variant.goal_radar = _radar_nav_point;
	free_race.universal_variant.health = 1.0f;
	free_race.universal_variant.lives = 0;
	free_race.universal_variant.odd_man_out = false;
	free_race.universal_variant.respawn_time = 0;
	free_race.universal_variant.respawn_time_growth = 0;
	free_race.universal_variant.score_to_win = 15;
	free_race.universal_variant.suicide_penalty = 300;
	free_race.universal_variant.teams = false;
	free_race.universal_variant.weapon_set = _game_engine_weapons_normal;
	free_race.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	free_race.game_engine_variant.race.race_type = _race_type_flag_rally;
	free_race.game_engine_variant.race.team_scoring = _race_team_scoring_min;
	free_race.flags = FLAG(_variant_is_system_default_bit);

	*result = free_race;

	return result;
}

game_variant *build_game_variant_team_race(game_variant *result)
{
	game_variant team_race = { 0 };

	ustrncpy(team_race.human_readable_game_description, L"Team Race", NUMBEROF(team_race.human_readable_game_description) - 1);
	team_race.human_readable_game_description[NUMBEROF(team_race.human_readable_game_description) - 1] = 0;
	team_race.game_engine_index = _game_engine_race;
	SET_BIT(team_race.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(team_race.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(team_race.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(team_race.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(team_race.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(team_race.universal_variant.flags, _generic_starting_equipment_bit, false);
	team_race.universal_variant.goal_radar = _radar_nav_point;
	team_race.universal_variant.health = 1.0f;
	team_race.universal_variant.lives = 0;
	team_race.universal_variant.odd_man_out = false;
	team_race.universal_variant.respawn_time = 0;
	team_race.universal_variant.respawn_time_growth = 0;
	team_race.universal_variant.score_to_win = 3;
	team_race.universal_variant.suicide_penalty = 300;
	team_race.universal_variant.teams = true;
	team_race.universal_variant.weapon_set = _game_engine_weapons_normal;
	team_race.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	team_race.game_engine_variant.race.race_type = _race_type_normal;
	team_race.game_engine_variant.race.team_scoring = _race_team_scoring_min;
	team_race.flags = FLAG(_variant_is_system_default_bit);

	*result = team_race;

	return result;
}

game_variant *build_game_variant_team_rally(game_variant *result)
{
	game_variant team_rally = { 0 };

	ustrncpy(team_rally.human_readable_game_description, L"Team Rally", NUMBEROF(team_rally.human_readable_game_description) - 1);
	team_rally.human_readable_game_description[NUMBEROF(team_rally.human_readable_game_description) - 1] = 0;
	team_rally.game_engine_index = _game_engine_race;
	SET_BIT(team_rally.universal_variant.flags, _allow_friendly_navpoints_bit, true);
	SET_BIT(team_rally.universal_variant.flags, _infinite_grenades_bit, false);
	SET_BIT(team_rally.universal_variant.flags, _no_shields_bit, false);
	SET_BIT(team_rally.universal_variant.flags, _always_invisible_bit, false);
	SET_BIT(team_rally.universal_variant.flags, _allow_motion_tracker_bit, true);
	SET_BIT(team_rally.universal_variant.flags, _generic_starting_equipment_bit, false);
	team_rally.universal_variant.goal_radar = _radar_nav_point;
	team_rally.universal_variant.health = 1.0f;
	team_rally.universal_variant.lives = 0;
	team_rally.universal_variant.odd_man_out = false;
	team_rally.universal_variant.respawn_time = 0;
	team_rally.universal_variant.respawn_time_growth = 0;
	team_rally.universal_variant.score_to_win = 5;
	team_rally.universal_variant.suicide_penalty = 300;
	team_rally.universal_variant.teams = true;
	team_rally.universal_variant.weapon_set = _game_engine_weapons_normal;
	team_rally.universal_variant.vehicle_set = _game_engine_vehicles_warthog;
	team_rally.game_engine_variant.race.race_type = _race_type_flag_rally;
	team_rally.game_engine_variant.race.team_scoring = _race_team_scoring_min;
	team_rally.flags = FLAG(_variant_is_system_default_bit);

	*result = team_rally;

	return result;
}

static void game_engine_rasterize_in_game_score(long player_index, real alpha)
{
	wchar_t title_string[MAXIMUM_TITLE_STRING_LENGTH];
	statistic_buffer statistic_buffer[6];
	long count;
	bool has_teams = game_engine_has_teams();

	game_engine_generate_title_string(player_index, title_string);
	count = game_engine_stats_select_players_to_display(statistic_buffer, _postgame_statistic_ranking, NUMBEROF(statistic_buffer));

	{
		real_argb_color color;

		color.red = 0.7f;
		color.green = 0.7f;
		color.blue = 0.7f;
		color.alpha = alpha;
		rasterize_in_game_score_draw_line(title_string, false, &color, 0);
	}

	{
		wchar_t buffer[256];
		wchar_t custom_buffer[256];
		long itr;

		{
			wchar_t const *place_label;
			wchar_t const *name_label;
			real_argb_color color;

			color.red = 0.5f;
			color.green = 0.5f;
			color.blue = 0.5f;
			color.alpha = alpha;
			place_label = user_interface_global_string_get(_string_place);
			name_label = user_interface_global_string_get(_string_name);
			game_engine_globals.engine->get_score_header_string(NUMBEROF(custom_buffer), custom_buffer);
			usnzprintf(buffer, NUMBEROF(buffer), L"\t%s\t%s\t%s", place_label, name_label, custom_buffer);
			rasterize_in_game_score_draw_line(buffer, false, &color, 1);
		}

		for (itr = 0; itr < count; itr++)
		{
			long statistic_player_index = statistic_buffer[itr].player_index;
			bool hilite = player_index == statistic_player_index;
			player_datum *player;

			if (player_try_and_get(statistic_player_index))
			{
				real_argb_color color;
				real_argb_color team_colors[2];
				wchar_t const *status_string;

				color = hud_get_text_color();
				player = player_get(statistic_player_index);
				team_colors[0].red = 0.6f;
				team_colors[0].green = 0.3f;
				team_colors[0].blue = 0.3f;
				team_colors[0].alpha = alpha;
				team_colors[1].red = 0.3f;
				team_colors[1].green = 0.3f;
				team_colors[1].blue = 0.6f;
				team_colors[1].alpha = alpha;
				color.alpha = alpha;
				game_engine_globals.engine->get_score_string(statistic_player_index, NUMBEROF(custom_buffer), custom_buffer);

				if (game_engine_player_is_out_of_lives(statistic_player_index))
				{
					status_string = user_interface_global_string_get(_string_dead);
				}
				else if (player->quit_out_of_game)
				{
					status_string = user_interface_global_string_get(_string_quit);
				}
				else
				{
					status_string = custom_buffer;
				}

				usnzprintf(buffer, NUMBEROF(buffer), L"\t%s\t%s\t%s", game_engine_get_place_string(&statistic_buffer[itr]), player->name, status_string);
				rasterize_in_game_score_draw_line(buffer, hilite, has_teams ? &team_colors[PIN(player->team_index, 0, 1)] : &color, itr + 2);
			}
		}
	}
}

static void game_engine_generate_title_string(long player_index, wchar_t *const title_string)
{
	wchar_t const *lives_remaining_string = L"";
	wchar_t n_limited_lives_string[128];

	match_assert(THIS_FILE, 0x38F, title_string);

	if (game_engine_globals.variant->universal_variant.lives > 0)
	{
		player_datum *player = player_get(player_index);
		long lives_remaining = game_engine_globals.variant->universal_variant.lives - player->statistics.deaths;

		switch (lives_remaining)
		{
		case 0:
			lives_remaining_string = user_interface_global_string_get(_string_no_lives);
			break;

		case 1:
			lives_remaining_string = user_interface_global_string_get(_string_1_life);
			break;

		default:
			lives_remaining_string = user_interface_global_string_get(_string_n_lives);
			usnzprintf(n_limited_lives_string, NUMBEROF(n_limited_lives_string), lives_remaining_string, lives_remaining);
			lives_remaining_string = n_limited_lives_string;
			break;
		}
	}

	if (game_engine_globals.mode == game_engine_mode_postgame_delay)
	{
		long result = game_engine_did_player_win(player_index);
		bool has_teams = game_engine_has_teams();
		wchar_t const *string;

		switch (result)
		{
		case NONE:
			string = user_interface_global_string_get(_string_game_ends_in_a_draw);
			ustrnzcpy(title_string, string, NUMBEROF(title_string));
			break;

		case 0:
			if (has_teams)
			{
				string = user_interface_global_string_get(_string_your_team_lost);
				ustrnzcpy(title_string, string, NUMBEROF(title_string));
			}
			else
			{
				string = user_interface_global_string_get(_string_you_lost);
				ustrnzcpy(title_string, string, NUMBEROF(title_string));
			}

			break;

		case 1:
			if (has_teams)
			{
				string = user_interface_global_string_get(_string_your_team_won);
				ustrnzcpy(title_string, string, NUMBEROF(title_string));
			}
			else
			{
				string = user_interface_global_string_get(_string_you_won);
				ustrnzcpy(title_string, string, NUMBEROF(title_string));
			}

			break;
		}
	}
	else if (game_engine_has_teams())
	{
		wchar_t team0_score_string[8];
		wchar_t team1_score_string[8];
		wchar_t const *string;
		long team0_score;
		long team1_score;

		game_engine_globals.engine->get_team_score_string(0, NUMBEROF(team0_score_string), team0_score_string);
		game_engine_globals.engine->get_team_score_string(1, NUMBEROF(team1_score_string), team1_score_string);
		team0_score = game_engine_get_team_score(0);
		team1_score = game_engine_get_team_score(1);

		if (team0_score > team1_score)
		{
			string = user_interface_global_string_get(_string_red_leads_blue_score_to_score_lives);
			usnzprintf(title_string, NUMBEROF(title_string), string, team0_score_string, team1_score_string, lives_remaining_string);
		}
		else if (team0_score < team1_score)
		{
			string = user_interface_global_string_get(_string_blue_leads_red_score_to_score_lives);
			usnzprintf(title_string, NUMBEROF(title_string), string, team1_score_string, team0_score_string, lives_remaining_string);
		}
		else
		{
			string = user_interface_global_string_get(_string_teams_tied_lives);
			usnzprintf(title_string, NUMBEROF(title_string), string, team1_score_string, lives_remaining_string);
		}
	}
	else
	{
		statistic_buffer place;
		wchar_t personalScore[256];
		wchar_t const *string;

		place = game_engine_get_player_place(player_index);
		game_engine_globals.engine->get_score_string(player_index, NUMBEROF(personalScore), personalScore);

		if (is_place_tied(&place))
		{
			string = user_interface_global_string_get(_string_tied_for_nth_place_with_score_lives);
			usnzprintf(title_string, NUMBEROF(title_string), string, game_engine_get_place_string(&place), personalScore, lives_remaining_string);
		}
		else
		{
			string = user_interface_global_string_get(_string_in_nth_place_with_score_lives);
			usnzprintf(title_string, NUMBEROF(title_string), string, game_engine_get_place_string(&place), personalScore, lives_remaining_string);
		}
	}
}

static void rasterize_in_game_score_draw_line(wchar_t const *text, bool hilite, real_argb_color *color, int line)
{
	rectangle2d bounds = render.camera.window_bounds;
	bool split_screen = render_globals.player_window_count > 1;
	bool wide_screen = bounds.x1 - bounds.x0 > 320;
	short split_screen_tab_stops[3];
	short normal_tab_stops[3];
	short const *tab_stops;
	font_id font;

	split_screen_tab_stops[0] = 80;
	split_screen_tab_stops[1] = 125;
	split_screen_tab_stops[2] = 200;
	normal_tab_stops[0] = 130;
	normal_tab_stops[1] = 195;
	normal_tab_stops[2] = 315;
	tab_stops = wide_screen ? normal_tab_stops : split_screen_tab_stops;
	font = hud_get_font_index(split_screen);

	if (line)
	{
		draw_string_set_tab_stops(tab_stops, NUMBEROF(normal_tab_stops));
	}
	else
	{
		draw_string_set_tab_stops(NULL, 0);
	}

	offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

	if (font != NONE)
	{
		long first_line = split_screen ? 4 : 8;
		long line_height = font_get_line_height(font, split_screen);
		real_argb_color shadow_color;

		if (hilite)
		{
			color->red += 0.4f;
			color->green += 0.4f;
			color->blue += 0.4f;

			if (color->red > 1.0f)
			{
				color->red = 1.0f;
			}

			if (color->green > 1.0f)
			{
				color->green = 1.0f;
			}

			if (color->blue > 1.0f)
			{
				color->blue = 1.0f;
			}
		}

		shadow_color.rgb = *global_real_rgb_black;
		shadow_color.alpha = color->alpha;
		line += first_line;
		bounds.y1 = bounds.y0;
		bounds.y0 = (short)(line * line_height);
		bounds.y1 = (short)((line + 1) * line_height);
		draw_string_set_draw_mode(font, NONE, 0, 0, color, &shadow_color);
		rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, text);
	}

	draw_string_set_tab_stops(NULL, 0);
}

bool game_engine_hud_draw_messages(long player_index)
{
	bool result = true;

	if (game_engine_running() && player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			real alpha = game_engine_globals.score_alpha[player->user_index];

			if (alpha > 0.0f)
			{
				result = false;
			}
		}
	}

	return result;
}

bool game_engine_player_has_stealth_weapon(long player_index)
{
	bool result = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long unit_index = player->unit_index;

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			long current_weapon_index = unit->unit.current_weapon_index;

			if (current_weapon_index != NONE)
			{
				long weapon_index = unit->unit.weapon_object_indices[current_weapon_index];

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon->definition_index != NONE)
					{
						weapon_definition *definition = weapon_definition_get(weapon->definition_index);

						result = TEST_FLAG(definition->weapon.flags, _weapon_does_not_depower_active_camo_bit);
					}
				}
			}
		}
	}

	return result;
}

void game_engine_weapon_fired(long player_index)
{
	if (game_engine_running() && player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			long unit_index = player->unit_index;
			unit_datum *unit = unit_get(unit_index);
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
			real minimum_active_camouflage = 0.05f;
			real active_camo_ding = 0.1f;

			if (game_engine_player_has_stealth_weapon(player_index))
			{
				active_camo_ding = 0.0f;
			}
			else if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);
				weapon_definition *definition = weapon_definition_get(weapon->definition_index);

				if (0.0f != definition->weapon.active_camo_ding)
				{
					active_camo_ding = definition->weapon.active_camo_ding;
				}
			}

			if (unit->unit.active_camouflage >= minimum_active_camouflage)
			{
				unit->unit.cause_for_camo_regrowth = cause_for_camo_regrowth_shot_fired;
				unit->unit.active_camouflage -= active_camo_ding;
				unit->unit.active_camouflage = MAX(minimum_active_camouflage, unit->unit.active_camouflage);
			}
		}
	}
}

static bool test_any_gamepad_button(long button_index)
{
	bool pressed = false;
	long gamepad_index;

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		gamepad_state const *gamepad = input_get_gamepad_state((short)gamepad_index);

		if (gamepad && gamepad->button_frames[button_index] > 0)
		{
			pressed = true;
			break;
		}
	}

	return pressed;
}

void ticks_to_unicode_time_string(long ticks, long count, wchar_t *buffer)
{
	wchar_t minutes_buffer[64];
	wchar_t seconds_buffer[64];
	long total_seconds = ticks / TICKS_PER_SECOND;
	long minutes = total_seconds / SECONDS_PER_MINUTE;
	long remaining_seconds = total_seconds - minutes * SECONDS_PER_MINUTE;

	if (minutes == 0)
	{
		usnzprintf(minutes_buffer, NUMBEROF(minutes_buffer), L" ");
	}
	else
	{
		usnzprintf(minutes_buffer, NUMBEROF(minutes_buffer), L"%d", minutes);
	}

	if (remaining_seconds <= 9)
	{
		usnzprintf(seconds_buffer, NUMBEROF(seconds_buffer), L"0%d", remaining_seconds);
	}
	else
	{
		usnzprintf(seconds_buffer, NUMBEROF(seconds_buffer), L"%d", remaining_seconds);
	}

	usnzprintf(buffer, count, L"%s:%s", minutes_buffer, seconds_buffer);
}

void game_engine_flag_reset(long weapon_index, real_point3d const *position)
{
	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		object_set_position(weapon_index, position, global_forward3d, global_up3d);
		object_reset(weapon_index);
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag, false);
		weapon->item.last_owned_time = game_time_get();
		weapon->item.ignore_object_index = NONE;
	}
}

void game_engine_variant_cleanup(game_variant *variant)
{
	game_variant old_variant = *variant;

	switch (variant->game_engine_index)
	{
	case _game_engine_ctf:
		variant->universal_variant.teams = true;
		variant->game_engine_variant.ctf.assault = variant->game_engine_variant.ctf.assault != false;
		variant->game_engine_variant.ctf.reset_on_capture = variant->game_engine_variant.ctf.reset_on_capture != false;
		variant->game_engine_variant.ctf.flag_must_reset = variant->game_engine_variant.ctf.flag_must_reset != false;
		variant->game_engine_variant.ctf.flag_at_home_to_score = variant->game_engine_variant.ctf.flag_at_home_to_score != false;
		variant->game_engine_variant.ctf.single_flag_time = FLOOR(variant->game_engine_variant.ctf.single_flag_time, 0);
		break;

	case _game_engine_slayer:
		variant->game_engine_variant.slayer.no_death_bonus = variant->game_engine_variant.slayer.no_death_bonus != false;
		variant->game_engine_variant.slayer.no_kill_penalty = variant->game_engine_variant.slayer.no_kill_penalty != false;
		variant->game_engine_variant.slayer.kill_in_order = variant->game_engine_variant.slayer.kill_in_order != false;
		break;

	case _game_engine_oddball:
	case _game_engine_king:
	case _game_engine_race:
		break;

	default:
		variant->game_engine_index = _game_engine_stub;
		break;
	}

	variant->human_readable_game_description[NUMBEROF(variant->human_readable_game_description) - 1] = L'\0';
	variant->game_engine_index = PIN(variant->game_engine_index, FIRST_USABLE_GAME_ENGINE_INDEX, LAST_USABLE_GAME_ENGINE_INDEX);
	variant->universal_variant.teams = variant->universal_variant.teams != false;
	variant->universal_variant.odd_man_out = variant->universal_variant.odd_man_out != false;
	variant->universal_variant.respawn_time_growth = MAX(variant->universal_variant.respawn_time_growth, 0);
	variant->universal_variant.respawn_time = MAX(variant->universal_variant.respawn_time, 0);
	variant->universal_variant.suicide_penalty = MAX(variant->universal_variant.suicide_penalty, 0);
	variant->universal_variant.lives = MAX(variant->universal_variant.lives, 0);
	variant->universal_variant.health = PIN(variant->universal_variant.health, 0.25f, 4.0f);
	variant->universal_variant.weapon_set = PIN(variant->universal_variant.weapon_set, 0, NUMBER_OF_GAME_ENGINE_WEAPON_SETS - 1);
	variant->universal_variant.vehicle_set = PIN(variant->universal_variant.vehicle_set, 0, NUMBER_OF_GAME_ENGINE_VEHICLE_SETS - 1);

	if (csmemcmp(&old_variant, variant, sizeof(*variant)))
	{
		error(_error_silent, "INVALID MULTIPLAYER VARIANT: game_engine_variant_cleanup had to make changes");
	}
}

bool game_engine_allow_pause(void)
{
	return game_engine_globals.mode == game_engine_mode_active;
}

static void game_engine_predict_resources(void)
{
}

bool game_engine_draw_object_in_motion_sensor(long unit_index)
{
	bool result = true;

	if (game_engine_running())
	{
		result = TEST_FLAG(game_engine_globals.variant->universal_variant.flags, _allow_motion_tracker_bit);
	}

	return result;
}

bool game_engine_allow_dynamic_lighting(void)
{
	bool result = true;

	if (game_engine_running())
	{
		result = !TEST_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit);
	}

	return result;
}

bool game_engine_allow_integrated_lights(long object_index)
{
	bool result = true;

	if (game_engine_running())
	{
		result = !TEST_FLAG(game_engine_globals.flags, _game_engine_disable_integrated_lights_bit);
	}

	return result;
}

bool game_engine_force_autopickup(long unit_index, long weapon_index)
{
	bool result = false;

	if (game_engine_running() && game_engine_globals.variant->game_engine_index == _game_engine_ctf && weapon_is_flag(weapon_index))
	{
		result = true;
	}

	return result;
}
