/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#endif
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_oddball.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud_messaging.h"
#include "interface/new_hud.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collision_features.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include "render/render_primitive.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include "cseries/system_headers.h"
#ifndef TAG_BUILD
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

#include <malloc.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\game\\game_engine_util.cpp"

enum
{
	k_teleporter_blocked_message_delay_seconds = 4
};

enum
{
	_collision_test_for_teleporters_flags =
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_bipeds_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_ignore_dead_bipeds_bit) |
		FLAG(_collision_test_ignore_passthrough_bipeds_bit)
};

enum e_game_engine_event_audience
{
	_game_engine_event_audience_cause_player = 0,
	_game_engine_event_audience_cause_team,
	_game_engine_event_audience_effect_player,
	_game_engine_event_audience_effect_team,
	_game_engine_event_audience_all,
	k_number_of_game_engine_event_audiences
};

enum e_game_engine_event_input
{
	_game_engine_event_input_none = 0,
	_game_engine_event_input_cause_player,
	_game_engine_event_input_cause_team,
	_game_engine_event_input_effect_player,
	_game_engine_event_input_effect_team,
	k_number_of_game_engine_event_inputs
};

enum
{
	_multiplayer_event_response_quantity_message_bit = 0
};

enum
{
	_multiplayer_event_sound_announcer_bit = 0
};

enum
{
	_starting_equipment_no_grenades_bit = 0,
	_starting_equipment_plasma_grenades_only_bit
};

enum
{
	_ring_vertex_color_register = 11
};

static real k_ring_fade_distance_scale = 1.5f;

/* ---------- types */

struct s_multiplayer_event_sound_response_definition
{
	word flags;
	word pad;
	tag_reference sounds[k_language_count];
	real probability;
};

struct s_multiplayer_event_response_definition
{
	word flags;
	short event_type;
	short event;
	short audience;
	byte unknown8[0x4];
	string_id display_string;
	short required_input;
	short excluded_input;
	string_id primary_string;
	long primary_string_duration_in_seconds;
	string_id display_string_plural_string;
	byte unknown20[0x1C];
	real announcer_sound_delay_in_seconds;
	s_multiplayer_event_sound_response_definition default_sound;
	byte unknown90[0x10];
	tag_block sound_permutations;                 /* s_multiplayer_event_sound_response_definition */
};

#ifndef TAG_BUILD
/* what the vertex declaration of transformed screen geometry reads; the names are ours */
struct s_ring_vertex
{
	real_vector4d position;
	real_point2d texcoord;
	pixel32 color;
};

/* the name is ours */
struct s_achievement_event_multiplayer_level_complete :
	public s_achievement_event
{
	s_achievement_event_multiplayer_level_complete(e_map_id new_map_id, s_game_variant const &new_game_variant)
	{
		type = _achievement_event_multiplayer_level_complete;
		map_id = new_map_id;
		game_variant = new_game_variant;
	}

	e_map_id map_id;
	s_game_variant game_variant;
};
#endif

/* ---------- prototypes */

#ifndef TAG_BUILD
extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);

void send_event_to_achievements(s_game_engine_event_data const *event_data);
#endif

static long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write);
static void game_engine_get_player_name(long player_index, c_static_wchar_string<512> *text);
long find_netpoint(real_point3d *center, real radius, real height, short type, short team_index, short identifier);

static void notify_audience_member_of_event(long player_index, s_game_engine_event_data const *event_data);
static s_multiplayer_event_response_definition *find_event_response(long player_index, s_game_engine_event_data const *event_data, long audience);
static void player_submit_event_response(long player_index, s_game_engine_event_data const *event_data, s_multiplayer_event_response_definition *response_definition);
static void player_submit_event_response_sounds(long player_index, s_game_engine_event_data const *event_data, s_multiplayer_event_response_definition *response_definition);

static long remap_starting_weapon_index(long weapon_definition_index, char starting_weapon, long avoid_definition_index);

long first_object_from_collection(long collection_tag_index);
static real item_collection_get_total_weight(item_collection_definition *item_collection);
static real vehicle_collection_get_total_weight(vehicle_collection_definition *vehicle_collection);
static void netgame_verify_spawn_points(short game_type, short team_index, short minimum_count, char const *message);
static void netgame_verify_equipment(short game_type, char const *message);

/* ---------- code */

void display_teleporter_blocked_message(long player_index)
{
	c_static_wchar_string<512> blocked_message;
	player_datum *player = NULL;

	match_assert(THIS_FILE, 73, player_index != NONE);

	player = player_get(player_index);
	blocked_message.set(L"");

#ifndef TAG_BUILD
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);

	if (match_assert_return(THIS_FILE, 82, multiplayer_globals)->runtime.count != 0)
	{
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
		s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 87, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

		hud_get_string(match_assert_return(THIS_FILE, 89, constants)->blocked_teleporter_string, &blocked_message);
	}

	hud_print_message_from_buffer(player->user_index, blocked_message.get_string());
#endif
}

void game_engine_initialize_teleporters(void)
{
	long teleporter_index;

	game_engine_globals->teleporter_count = 0;
	for (teleporter_index = 0; teleporter_index < k_maximum_teleporters; teleporter_index++)
	{
		if (game_engine_globals->teleporters[game_engine_globals->teleporter_count].initialize(teleporter_index))
		{
			game_engine_globals->teleporter_count++;
		}
	}
}

bool c_netgame_teleporter::initialize(long teleporter_index)
{
	m_source_netpoint_index = find_netpoint(NULL, 0.0f, 0.0f, _netpoint_type_teleporter_source, _netpoint_team_none, teleporter_index);
	m_destination_netpoint_index = find_netpoint(NULL, 0.0f, 0.0f, _netpoint_type_teleporter_destination, _netpoint_team_none, teleporter_index);
	m_recharge_ticks = 0;
	m_blocked_ticks = 0;

	return m_source_netpoint_index != NONE && m_destination_netpoint_index != NONE;
}

bool c_netgame_teleporter::blocked(long player_index)
{
	bool blocked = false;
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 142, player->unit_index!=NONE);

	real_point3d biped_position;
	real biped_height;
	real biped_width;
	real_point3d feature_center;
	real combined_radius;
	collision_feature_list features;
	real_point3d destination_position;

	scenario_netpoint_get_position_and_facing(m_destination_netpoint_index, &destination_position, NULL);
	biped_get_physics_pill(player->unit_index, &biped_position, &biped_height, &biped_width);
	feature_center = destination_position;
	combined_radius = 0.5f * biped_height + biped_width;
	feature_center.z += combined_radius;

	if (collision_get_features_in_sphere(_collision_test_for_teleporters_flags, &feature_center, combined_radius, biped_height, biped_width, player->unit_index, NONE, &features))
	{
		collision_plane collision;

		biped_position = destination_position;
		biped_position.z += biped_width;
		if (collision_features_test_point(&features, &biped_position, &collision))
		{
			if (collision.object_index != NONE)
			{
				object_datum *object = object_get(collision.object_index);

				if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
				{
					unit_datum *unit = unit_get(collision.object_index);

					match_vwarn(THIS_FILE, 188, unit->unit.player_index != player_index, "a player is blocking his own teleporter");

					if (unit->unit.player_index != NONE)
					{
						player_datum *blocking_player = player_get(unit->unit.player_index);

						SET_BIT(blocking_player->flags, _player_blocking_teleporter_bit, true);
						simulation_action_game_engine_player_update(DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index), FLAG(_simulation_game_engine_player_update_blocking_teleporter_bit));
					}
				}
			}

			blocked = true;
		}
	}

	return blocked;
}

void game_engine_update_teleporters(void)
{
	long teleporter_index;
	c_player_with_unit_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		SET_BIT(player_iterator.get_datum()->flags, _player_standing_in_teleporter_bit, false);
	}

	for (teleporter_index = 0; teleporter_index < game_engine_globals->teleporter_count; teleporter_index++)
	{
		game_engine_globals->teleporters[teleporter_index].update_player_teleporter_flags();
	}

	player_iterator.begin();
	while (player_iterator.next())
	{
		if (!TEST_BIT(player_iterator.get_datum()->flags, _player_standing_in_teleporter_bit))
		{
			SET_BIT(player_iterator.get_datum()->flags, _player_standing_in_teleporter_teleported_bit, false);
		}
	}

	for (teleporter_index = 0; teleporter_index < game_engine_globals->teleporter_count; teleporter_index++)
	{
		game_engine_globals->teleporters[teleporter_index].update();
	}
}

void c_netgame_teleporter::update_player_teleporter_flags()
{
	if (m_recharge_ticks == 0)
	{
		real radius = 0.5f;
		c_player_with_unit_iterator player_iterator;
		real_point3d source_position;
		real source_facing;
		real radius_squared = radius * radius;

		scenario_netpoint_get_position_and_facing(m_source_netpoint_index, &source_position, &source_facing);

		player_iterator.begin();
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			unit_datum *unit = unit_get(player->unit_index);
			real_point3d unit_position;

			object_get_origin(player->unit_index, &unit_position);

			real distance_squared = distance_squared3d(&source_position, &unit_position);

			if (unit->object.parent_object_index == NONE && distance_squared < radius_squared)
			{
				SET_BIT(player->flags, _player_standing_in_teleporter_bit, true);
			}
		}
	}
}

void c_netgame_teleporter::update()
{
	if (m_recharge_ticks == 0)
	{
		bool was_blocked = false;
		real radius = 0.5f;
		c_player_with_unit_iterator player_iterator;
		real_point3d source_position;
		real source_facing;
		long closest_player_index = NONE;
		real radius_squared = radius * radius;
		real closest_distance_squared = radius_squared;

		scenario_netpoint_get_position_and_facing(m_source_netpoint_index, &source_position, &source_facing);

		player_iterator.begin();
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			unit_datum *unit = unit_get(player->unit_index);
			real_point3d unit_position;

			object_get_origin(player->unit_index, &unit_position);

			real distance_squared = distance_squared3d(&source_position, &unit_position);

			if (unit->object.parent_object_index == NONE && distance_squared < closest_distance_squared)
			{
				closest_player_index = player_iterator.get_index();
				closest_distance_squared = distance_squared;
			}
		}

		if (closest_player_index != NONE)
		{
			player_datum *player = player_get(closest_player_index);

			if (!TEST_BIT(player->flags, _player_standing_in_teleporter_teleported_bit))
			{
				if (!blocked(closest_player_index))
				{
					real_point3d destination_position;
					real destination_facing;
					unit_datum *unit = unit_get(player->unit_index);
					real_vector3d forward = unit->object.forward;
					real angle;

					scenario_netpoint_get_position_and_facing(m_destination_netpoint_index, &destination_position, &destination_facing);
					SET_BIT(player->flags, _player_standing_in_teleporter_teleported_bit, true);

					{
						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_teleporter_used, &event_data);
						event_data.cause_player_index = closest_player_index;
						event_data.audience_player_index = closest_player_index;
						game_engine_send_event(&event_data);
					}

					angle = arctangent(forward.j, forward.i) + destination_facing - source_facing;

					forward.i = cosine(angle);
					forward.j = sine(angle);
					forward.k = 0.0f;
					normalize3d(&forward);
					object_stop_having_parent(player->unit_index);
					object_set_position(player->unit_index, &destination_position, &forward, global_up3d, NULL);

					if (player->user_index != NONE)
					{
						player_control_set_facing(player->user_index, &forward);
					}

					{
						s_game_globals *game_globals = scenario_get_game_globals();
						s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
						s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 405, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
						s_multiplayer_constants *spawn_constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 406, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

						m_recharge_ticks = game_seconds_to_ticks_round(spawn_constants->teleporter_recharge_time);
					}
				}
				else
				{
					was_blocked = true;

					player_datum *blocked_player = player_get(closest_player_index);

					if (m_blocked_ticks > 0)
					{
						m_blocked_ticks--;
					}
					else
					{
						m_blocked_ticks = game_seconds_integer_to_ticks(k_teleporter_blocked_message_delay_seconds);

						if (blocked_player->user_index != NONE)
						{
							display_teleporter_blocked_message(closest_player_index);
						}

						simulation_action_teleporter_blocked(blocked_player->unit_index);
					}
				}
			}
		}

		if (!was_blocked)
		{
			m_blocked_ticks = 0;
		}
	}
	else
	{
		m_recharge_ticks--;
	}
}

s_game_variant *build_default_game_variant(s_game_variant *out_variant, e_game_variant_type variant_type)
{
	s_game_variant variant;
	string_id name = _string_id_empty_string;
	long engine_index = _game_engine_type_slayer;

	csmemset(&variant, 0, sizeof(variant));

	switch (variant_type)
	{
	case _game_variant_type_slayer:
		engine_index = _game_engine_type_slayer;
		name = _string_id_variant_slayer;
		break;
	case _game_variant_type_juggernaut:
		engine_index = _game_engine_type_juggernaut;
		name = _string_id_variant_juggernaut;
		break;
	case _game_variant_type_king:
		engine_index = _game_engine_type_king;
		name = _string_id_variant_king;
		break;
	case _game_variant_type_oddball:
		engine_index = _game_engine_type_oddball;
		name = _string_id_variant_oddball;
		break;
	case _game_variant_type_ctf:
		engine_index = _game_engine_type_ctf;
		name = _string_id_variant_ctf;
		break;
	case _game_variant_type_assault:
		engine_index = _game_engine_type_assault;
		name = _string_id_variant_assault;
		break;
	case _game_variant_type_territories:
		engine_index = _game_engine_type_territories;
		name = _string_id_variant_territories;
		break;
	}

	c_static_wchar_string<512> temp;
	game_engine_get_universal_string(name, &temp);
	ustrnzcpy(variant.name, temp.get_string(), k_game_variant_name_length);

	variant.game_engine_index = engine_index;
	variant.description_index = NONE;

	switch (variant_type)
	{
	case _game_variant_type_ctf:
	case _game_variant_type_assault:
	case _game_variant_type_territories:
		variant.game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		break;
	default:
		variant.game_engine_flags.set(_game_engine_teams_enabled_bit, false);
		break;
	}
	variant.game_engine_flags.set(_game_engine_motion_sensor_bit, true);
	variant.game_engine_flags.set(_game_engine_invisibility_bit, false);
	variant.game_engine_flags.set(_game_engine_rounds_reset_map_bit, true);
	variant.game_engine_flags.set(_game_engine_tie_resolution_bit, true);
	variant.game_engine_flags.set(_game_engine_observers_bit, false);
	variant.game_engine_flags.set(_game_engine_team_changing_bit, false);
	variant.game_engine_flags.set(_game_engine_friendly_fire_bit, true);
	variant.game_engine_flags.set(_game_engine_overshields_on_map_bit, true);
	variant.game_engine_flags.set(_game_engine_active_camo_on_map_bit, true);
	variant.game_engine_flags.set(_game_engine_grenades_on_map_bit, true);
	variant.game_engine_flags.set(_game_engine_starting_grenades_bit, true);
	variant.game_engine_flags.set(_game_engine_players_extra_damage_bit, false);
	variant.game_engine_flags.set(_game_engine_players_damage_resistant_bit, false);
	variant.game_engine_flags.set(_game_engine_force_even_teams_bit, false);

	variant.round_setting = _game_variant_round_setting_1_round;
	switch (variant_type)
	{
	case _game_variant_type_slayer:
		variant.score_to_win_round = 25;
		break;
	case _game_variant_type_juggernaut:
		variant.score_to_win_round = 15;
		break;
	case _game_variant_type_king:
		variant.score_to_win_round = 120;
		break;
	case _game_variant_type_oddball:
		variant.score_to_win_round = 120;
		break;
	case _game_variant_type_territories:
		variant.score_to_win_round = 300;
		break;
	case _game_variant_type_assault:
		variant.score_to_win_round = 3;
		break;
	case _game_variant_type_ctf:
		variant.score_to_win_round = 3;
		break;
	}
	variant.round_time_limit = 480;
	variant.join_in_progress = false;

	variant.maximum_players = k_maximum_players;
	variant.maximum_living_players = k_maximum_players;
	variant.lives_per_round = 0;
	switch (variant_type)
	{
	case _game_variant_type_ctf:
	case _game_variant_type_assault:
	case _game_variant_type_territories:
		variant.respawn_time = 10;
		break;
	default:
		variant.respawn_time = 5;
		break;
	}
	switch (variant_type)
	{
	case _game_variant_type_ctf:
	case _game_variant_type_assault:
	case _game_variant_type_territories:
		variant.suicide_penalty = 10;
		break;
	default:
		variant.suicide_penalty = 5;
		break;
	}
	variant.shield_setting = _game_variant_shield_setting_normal_shields;

	variant.team_score_setting = _game_variant_team_score_setting_sum;
	variant.team_respawn_setting = _game_variant_team_respawn_setting_none;
	variant.betrayal_penalty = 10;
	variant.unusedB0 = 0;

	variant.vehicle_respawn_setting = _game_variant_respawn_setting_map_default;
	variant.primary_light_land_vehicle = _game_variant_light_land_vehicle_map_default;
	variant.secondary_light_land_vehicle = _game_variant_light_land_vehicle_map_default;
	variant.primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_map_default;
	variant.primary_flying_vehicle = _game_variant_flying_vehicle_map_default;
	variant.secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_map_default;
	variant.primary_turret_vehicle = _game_variant_turret_vehicle_map_default;
	variant.secondary_turret_vehicle = _game_variant_turret_vehicle_map_default;

	variant.weapon_set = _game_variant_weapon_set_map_default;
	variant.weapon_respawn_setting = _game_variant_respawn_setting_map_default;
	variant.starting_equipment_primary = _game_variant_starting_weapon_map_default;
	variant.starting_equipment_secondary = _game_variant_starting_weapon_map_default;

	switch (variant_type)
	{
	case _game_variant_type_slayer:
		SET_BIT(variant.game_engine_variant.slayer.flags, _slayer_variant_suicide_point_loss_bit, true);
		SET_BIT(variant.game_engine_variant.slayer.flags, _slayer_variant_bonus_points_bit, false);
		SET_BIT(variant.game_engine_variant.slayer.flags, _slayer_variant_death_point_loss_bit, false);
		break;
	case _game_variant_type_juggernaut:
		variant.game_engine_variant.juggernaut.juggernaut_movement_speed = _juggernaut_movement_speed_fast;
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_motion_sensor_bit, true);
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_overshields_bit, true);
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_active_camo_bit, false);
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_betrayal_point_loss_bit, true);
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_extra_damage_bit, true);
		SET_BIT(variant.game_engine_variant.juggernaut.flags, _juggernaut_variant_infinite_ammo_bit, false);
		break;
	case _game_variant_type_king:
		SET_BIT(variant.game_engine_variant.king.flags, _king_variant_uncontested_hill_bit, false);
		SET_BIT(variant.game_engine_variant.king.flags, _king_variant_team_time_multiplier_bit, false);
		SET_BIT(variant.game_engine_variant.king.flags, _king_variant_extra_damage_on_hill_bit, false);
		SET_BIT(variant.game_engine_variant.king.flags, _king_variant_damage_resistant_on_hill_bit, false);
		SET_BIT(variant.game_engine_variant.king.flags, _king_variant_invisible_on_hill_bit, false);
		variant.game_engine_variant.king.hill_move_time = 60;
		break;
	case _game_variant_type_oddball:
		SET_BIT(variant.game_engine_variant.oddball.flags, _oddball_variant_driving_gunning_with_ball_bit, false);
		SET_BIT(variant.game_engine_variant.oddball.flags, _oddball_variant_carrier_invisible_bit, false);
		SET_BIT(variant.game_engine_variant.oddball.flags, _oddball_variant_carrier_damage_resistant_bit, false);
		variant.game_engine_variant.oddball.ball_count = 1;
		variant.game_engine_variant.oddball.ball_hit_damage = _game_variant_hit_damage_massive;
		variant.game_engine_variant.oddball.speed_with_ball = _oddball_speed_with_ball_slow;
		variant.game_engine_variant.oddball.waypoint_to_ball = _oddball_waypoint_to_ball_always;
		break;
	case _game_variant_type_assault:
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_sudden_death_bit, true);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_flag_may_be_returned_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_flag_at_home_to_score_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_driving_gunning_with_flag_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_sticky_arming_bit, true);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_carrier_damage_resistant_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_carrier_invisible_bit, false);
		variant.game_engine_variant.ctf.flag_reset_time = 30;
		variant.game_engine_variant.ctf.flag_hit_damage = _game_variant_hit_damage_massive;
		variant.game_engine_variant.ctf.bomb_arming_time = 5;
		variant.game_engine_variant.ctf.bomb_fuse_time = 3;
		variant.game_engine_variant.ctf.flag_reset_time = 30;
		variant.game_engine_variant.ctf.speed_with_flag = _ctf_speed_with_flag_slow;
		variant.game_engine_variant.ctf.game_type = _ctf_variant_game_type_all_flags;
		variant.game_engine_variant.ctf.waypoint_to_own_flag = _ctf_waypoint_to_own_flag_always;
		break;
	case _game_variant_type_ctf:
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_sudden_death_bit, true);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_flag_may_be_returned_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_flag_at_home_to_score_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_driving_gunning_with_flag_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_sticky_arming_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_carrier_damage_resistant_bit, false);
		SET_BIT(variant.game_engine_variant.ctf.flags, _ctf_variant_carrier_invisible_bit, false);
		variant.game_engine_variant.ctf.flag_reset_time = 30;
		variant.game_engine_variant.ctf.flag_hit_damage = _game_variant_hit_damage_massive;
		variant.game_engine_variant.ctf.bomb_arming_time = 0;
		variant.game_engine_variant.ctf.bomb_fuse_time = 0;
		variant.game_engine_variant.ctf.flag_reset_time = 30;
		variant.game_engine_variant.ctf.speed_with_flag = _ctf_speed_with_flag_slow;
		variant.game_engine_variant.ctf.game_type = _ctf_variant_game_type_all_flags;
		variant.game_engine_variant.ctf.waypoint_to_own_flag = _ctf_waypoint_to_own_flag_when_dropped;
		break;
	case _game_variant_type_territories:
		variant.game_engine_variant.territories.territory_capture_time = 5;
		variant.game_engine_variant.territories.territory_count = 3;
		variant.game_engine_variant.territories.territory_contest_time = 5;
		break;
	}

	*out_variant = variant;

	return out_variant;
}

bool game_engine_variant_is_valid(s_game_variant const *variant)
{
	s_game_variant test_variant = *variant;

	return game_engine_variant_validate(&test_variant);
}

bool game_engine_variant_validate(s_game_variant *variant)
{
	s_game_variant original_variant = *variant;
	bool valid = true;

	variant->flags &= MASK(k_game_variant_flag_count);
	variant->name[ustrnlen(variant->name, NUMBEROF(variant->name) - 1)] = L'\0';
	valid = wchar_string_is_valid_utf16(variant->name);
	variant->game_engine_flags.set_unsafe(variant->game_engine_flags.get_unsafe() & MASK(k_game_engine_flag_count));

	variant->round_setting = PIN(variant->round_setting, 0, k_game_variant_round_setting_count - 1);
	variant->score_to_win_round = PIN(variant->score_to_win_round, 0, SHORT_MAX);
	variant->round_time_limit = PIN(variant->round_time_limit, 0, SHORT_MAX);
	variant->join_in_progress = PIN(variant->join_in_progress, 0, 2);

	variant->maximum_players = PIN(variant->maximum_players, 0, k_maximum_players);
	variant->maximum_living_players = PIN(variant->maximum_living_players, 0, k_maximum_players);
	variant->lives_per_round = PIN(variant->lives_per_round, 0, SHORT_MAX);
	variant->respawn_time = PIN(variant->respawn_time, 0, SHORT_MAX);
	variant->suicide_penalty = PIN(variant->suicide_penalty, 0, SHORT_MAX);
	variant->shield_setting = PIN(variant->shield_setting, 0, k_game_variant_shield_setting_count - 1);

	variant->team_score_setting = PIN(variant->team_score_setting, 0, k_game_variant_team_score_setting_count - 1);
	variant->team_respawn_setting = PIN(variant->team_respawn_setting, 0, k_game_variant_team_respawn_setting_count - 1);
	variant->betrayal_penalty = PIN(variant->betrayal_penalty, 0, SHORT_MAX);
	variant->unusedB0 = 0;
	variant->maximum_allowable_teams = PIN(variant->maximum_allowable_teams, 0, k_multiplayer_team_count);

	variant->vehicle_respawn_setting = PIN(variant->vehicle_respawn_setting, 0, k_game_variant_respawn_setting_count - 1);
	variant->primary_light_land_vehicle = PIN(variant->primary_light_land_vehicle, 0, k_game_variant_light_land_vehicle_count - 1);
	variant->secondary_light_land_vehicle = PIN(variant->secondary_light_land_vehicle, 0, k_game_variant_light_land_vehicle_count - 1);
	variant->primary_heavy_land_vehicle = PIN(variant->primary_heavy_land_vehicle, 0, k_game_variant_heavy_land_vehicle_count - 1);
	variant->primary_flying_vehicle = PIN(variant->primary_flying_vehicle, 0, k_game_variant_flying_vehicle_count - 1);
	variant->secondary_heavy_land_vehicle = PIN(variant->secondary_heavy_land_vehicle, 0, k_game_variant_heavy_land_vehicle_count - 1);
	variant->primary_turret_vehicle = PIN(variant->primary_turret_vehicle, 0, k_game_variant_turret_vehicle_count - 1);
	variant->secondary_turret_vehicle = PIN(variant->secondary_turret_vehicle, 0, k_game_variant_turret_vehicle_count - 1);

	variant->weapon_set = PIN(variant->weapon_set, 0, k_game_variant_weapon_set_count - 1);
	variant->weapon_respawn_setting = PIN(variant->weapon_respawn_setting, 0, k_game_variant_respawn_setting_count - 1);
	variant->starting_equipment_primary = PIN(variant->starting_equipment_primary, 0, _game_variant_starting_weapon_sentinel_beam);
	variant->starting_equipment_secondary = PIN(variant->starting_equipment_secondary, 0, _game_variant_starting_weapon_sentinel_beam);

	variant->game_engine_index = PIN(variant->game_engine_index, k_first_usable_game_engine_type, k_last_usable_game_engine_type);
	if (variant->game_engine_index == original_variant.game_engine_index)
	{
		switch (variant->game_engine_index)
		{
		case _game_engine_type_assault:
			variant->game_engine_variant.ctf.bomb_arming_time = PIN(variant->game_engine_variant.ctf.bomb_arming_time, 0, 15);
			variant->game_engine_variant.ctf.bomb_fuse_time = PIN(variant->game_engine_variant.ctf.bomb_fuse_time, 0, 15);
			do { } while (0); // falls through, assault is ctf with bombs
		case _game_engine_type_ctf:
			variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
			variant->game_engine_variant.ctf.flags &= MASK(k_ctf_variant_flag_count);
			variant->game_engine_variant.ctf.flag_reset_time = PIN(variant->game_engine_variant.ctf.flag_reset_time, 0, SHORT_MAX);
			variant->game_engine_variant.ctf.speed_with_flag = PIN(variant->game_engine_variant.ctf.speed_with_flag, 0, k_ctf_speed_with_flag_count - 1);
			variant->game_engine_variant.ctf.flag_hit_damage = PIN(variant->game_engine_variant.ctf.flag_hit_damage, 0, k_game_variant_hit_damage_count - 1);
			variant->game_engine_variant.ctf.waypoint_to_own_flag = PIN(variant->game_engine_variant.ctf.waypoint_to_own_flag, 0, k_ctf_waypoint_to_own_flag_count - 1);
			variant->game_engine_variant.ctf.game_type = PIN(variant->game_engine_variant.ctf.game_type, 0, k_ctf_variant_game_type_count - 1);
			break;
		case _game_engine_type_slayer:
			variant->game_engine_variant.slayer.flags &= MASK(k_slayer_variant_flag_count);
			break;
		case _game_engine_type_oddball:
			variant->game_engine_variant.oddball.flags &= MASK(k_oddball_variant_flag_count);
			variant->game_engine_variant.oddball.ball_count = PIN(variant->game_engine_variant.oddball.ball_count, 0, k_maximum_oddball_balls);
			variant->game_engine_variant.oddball.ball_hit_damage = PIN(variant->game_engine_variant.oddball.ball_hit_damage, 0, k_game_variant_hit_damage_count - 1);
			variant->game_engine_variant.oddball.speed_with_ball = PIN(variant->game_engine_variant.oddball.speed_with_ball, 0, k_oddball_speed_with_ball_count - 1);
			variant->game_engine_variant.oddball.waypoint_to_ball = PIN(variant->game_engine_variant.oddball.waypoint_to_ball, 0, k_oddball_waypoint_to_ball_count - 1);
			break;
		case _game_engine_type_king:
			variant->game_engine_variant.king.flags &= MASK(k_king_variant_flag_count);
			variant->game_engine_variant.king.hill_move_time = PIN(variant->game_engine_variant.king.hill_move_time, 0, SHORT_MAX);
			break;
		case _game_engine_type_juggernaut:
			variant->game_engine_flags.set(_game_engine_teams_enabled_bit, false);
			variant->game_engine_variant.juggernaut.flags &= MASK(k_juggernaut_variant_flag_count);
			variant->game_engine_variant.juggernaut.juggernaut_movement_speed = PIN(variant->game_engine_variant.juggernaut.juggernaut_movement_speed, 0, k_juggernaut_movement_speed_count - 1);
			break;
		case _game_engine_type_territories:
			variant->game_engine_variant.territories.territory_count = PIN(variant->game_engine_variant.territories.territory_count, 1, k_maximum_territories_flags);
			variant->game_engine_variant.territories.territory_contest_time = PIN(variant->game_engine_variant.territories.territory_contest_time, 1, SHORT_MAX);
			variant->game_engine_variant.territories.territory_capture_time = PIN(variant->game_engine_variant.territories.territory_capture_time, 1, SHORT_MAX);
			break;
		default:
			variant->game_engine_index = k_last_usable_game_engine_type + 1;
			break;
		}
	}

	if (csmemcmp(&original_variant, variant, sizeof(s_game_variant)) != 0)
	{
		error(_error_category_multiplayer, _error_silent, "INVALID MULTIPLAYER VARIANT: game_engine_variant_cleanup had to make changes");
		valid = false;
		build_default_game_variant(variant, _game_variant_type_slayer);
	}

	return valid;
}

void build_multiplayer_string(wchar_t const *raw_string, s_game_engine_event_data const *event_data, long buffer_size, wchar_t *buffer)
{
	wchar_t const *source_ptr = raw_string;
	wchar_t *dest_ptr = buffer;
	bool done = false;
	long available_characters_to_write = buffer_size;

	while (!done)
	{
		wchar_t const *token_start = ustrchr(source_ptr, L'#');

		if (token_start == NULL)
		{
			ustrnzcpy(dest_ptr, source_ptr, available_characters_to_write);
			dest_ptr += available_characters_to_write - 1;
			done = true;
		}
		else
		{
			long characters_before_token = token_start - source_ptr;
			long characters_writable_before_token;
			wchar_t const *token_end = token_start + 1;
			long token_length;
			long translated_token_length;

			for (;;)
			{
				if (*token_end >= L'a' && *token_end <= L'z')
				{
				}
				else if (*token_end == L'_')
				{
				}
				else
				{
					break;
				}
				token_end++;
			}

			token_length = token_end - token_start;

			characters_writable_before_token = MIN(characters_before_token, available_characters_to_write - 1);
			ustrnzcpy(dest_ptr, source_ptr, characters_writable_before_token + 1);
			dest_ptr += characters_writable_before_token;
			available_characters_to_write -= characters_writable_before_token;

			translated_token_length = parse_multiplayer_string_token(token_start, token_length, event_data, dest_ptr, available_characters_to_write);
			dest_ptr += translated_token_length;
			available_characters_to_write -= translated_token_length;

			/* an original bug: this tests the pointer, not the character; when the string ends in a token
			   without a translation, the loop goes on behind the terminator */
			if (token_end == NULL)
			{
				done = true;
			}
			else
			{
				source_ptr = token_end;
				if (translated_token_length == 0)
				{
					source_ptr++;
				}
			}
		}
	}

	match_assert(THIS_FILE, 990, (long)(dest_ptr - buffer)<buffer_size);
}

static long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write)
{
	long characters_written = 0;

	if (ustrncmp(L"#cause_player", token, token_length) == 0 && event_data != NULL && event_data->cause_player_index != NONE)
	{
		c_static_wchar_string<512> name;

		game_engine_get_player_name(event_data->cause_player_index, &name);

		long player_name_length = ustrlen(name.get_string());

		characters_written = MIN(available_characters_to_write - 1, player_name_length);
		ustrnzcpy(destination, name.get_string(), characters_written + 1);
	}
	else if (ustrncmp(L"#effect_player", token, token_length) == 0 && event_data != NULL && event_data->effect_player_index != NONE)
	{
		c_static_wchar_string<512> name;

		game_engine_get_player_name(event_data->effect_player_index, &name);

		long player_name_length = ustrlen(name.get_string());

		characters_written = MIN(available_characters_to_write - 1, player_name_length);
		ustrnzcpy(destination, name.get_string(), characters_written + 1);
	}
	else if (ustrncmp(L"#cause_team", token, token_length) == 0 && event_data != NULL)
	{
		if ((event_data->event_type == _game_engine_event_type_general &&
			(event_data->event == _game_engine_general_event_game_start_team_notification || event_data->event == _game_engine_general_event_player_switched_team)) ||
			event_data->cause_team_index != NONE)
		{
			c_static_wchar_string<512> team_name;

			game_engine_get_team_name(event_data->cause_team_index, &team_name);

			long team_name_length = ustrlen(team_name);

			characters_written = MIN(available_characters_to_write - 1, team_name_length);
			ustrnzcpy(destination, team_name, characters_written + 1);
		}
	}
	else if (ustrncmp(L"#effect_team", token, token_length) == 0 && event_data != NULL)
	{
		if ((event_data->event_type == _game_engine_event_type_general &&
			(event_data->event == _game_engine_general_event_game_start_team_notification || event_data->event == _game_engine_general_event_player_switched_team)) ||
			event_data->effect_team_index != NONE)
		{
			c_static_wchar_string<512> team_name;

			game_engine_get_team_name(event_data->effect_team_index, &team_name);

			long team_name_length = ustrlen(team_name);

			characters_written = MIN(available_characters_to_write - 1, team_name_length);
			ustrnzcpy(destination, team_name, characters_written + 1);
		}
	}
	else if (ustrncmp(L"#cause_team_score", token, token_length) == 0 && event_data != NULL && event_data->cause_team_index != NONE)
	{
		c_static_wchar_string<512> score_buffer;

		game_engine_get_score_string(game_engine_get_team_score(event_data->cause_team_index), &score_buffer);

		characters_written = usnzprintf(destination, available_characters_to_write, L"%s", score_buffer.get_string());
		if (characters_written < 0)
		{
			characters_written = available_characters_to_write - 1;
		}
	}
	else if (ustrncmp(L"#cause_team_opponent_score", token, token_length) == 0 && game_engine_has_teams())
	{
		c_static_wchar_string<512> score_buffer;
		long best_enemy_team_score = LONG_MIN;

		for (long enemy_team_index = 0; enemy_team_index < k_multiplayer_team_count; enemy_team_index++)
		{
			if (game_engine_is_team_active(enemy_team_index) && enemy_team_index != event_data->cause_team_index)
			{
				best_enemy_team_score = _tmpl_MAX<long>(best_enemy_team_score, game_engine_get_team_score(enemy_team_index));
			}
		}

		game_engine_get_score_string(best_enemy_team_score, &score_buffer);

		characters_written = usnzprintf(destination, available_characters_to_write, L"%s", score_buffer.get_string());
		if (characters_written < 0)
		{
			characters_written = available_characters_to_write - 1;
		}
	}
	else if (ustrncmp(L"#local_player_score", token, token_length) == 0)
	{
		long user_index = render.user_index;
		long local_player_index = player_index_from_user_index(user_index);

		if (local_player_index != NONE)
		{
			c_static_wchar_string<512> score_buffer;

			game_engine_get_score_string(game_engine_get_player_score(local_player_index), &score_buffer);

			characters_written = usnzprintf(destination, available_characters_to_write, L"%s", score_buffer.get_string());
			if (characters_written < 0)
			{
				characters_written = available_characters_to_write - 1;
			}
		}
	}
	else if (ustrncmp(L"#local_team_score", token, token_length) == 0 && game_engine_has_teams())
	{
		long user_index = render.user_index;
		long local_player_index = player_index_from_user_index(user_index);

		if (local_player_index != NONE)
		{
			player_datum *player = player_get(local_player_index);

			if (player->configuration.team_index != NONE)
			{
				c_static_wchar_string<512> score_buffer;

				game_engine_get_score_string(game_engine_get_team_score(player->configuration.team_index), &score_buffer);

				characters_written = usnzprintf(destination, available_characters_to_write, L"%s", score_buffer.get_string());
				if (characters_written < 0)
				{
					characters_written = available_characters_to_write - 1;
				}
			}
		}
	}
	else if (ustrncmp(L"#score_to_win", token, token_length) == 0)
	{
		c_static_wchar_string<512> score_buffer;

		game_engine_get_score_string(current_game_variant()->score_to_win_round, &score_buffer);

		characters_written = usnzprintf(destination, available_characters_to_write, L"%s", score_buffer.get_string());
		if (characters_written < 0)
		{
			characters_written = available_characters_to_write - 1;
		}
	}
	else if (ustrncmp(L"#local_spawn_time", token, token_length) == 0)
	{
		long user_index = render.user_index;
		long local_player_index = player_index_from_user_index(user_index);

		if (local_player_index != NONE)
		{
			player_datum *player = player_get(local_player_index);

			characters_written = usnzprintf(destination, available_characters_to_write, L"%d", player->respawn_timer_seconds);
			if (characters_written < 0)
			{
				characters_written = available_characters_to_write - 1;
			}
		}
	}
	else if (ustrncmp(L"#local_lives_remaining", token, token_length) == 0)
	{
		long user_index = render.user_index;
		long local_player_index = player_index_from_user_index(user_index);

		if (local_player_index != NONE)
		{
			player_datum *player = player_get(local_player_index);
			long lives_remaining = player->multiplayer.remaining_lives;

			characters_written = usnzprintf(destination, available_characters_to_write, L"%d", lives_remaining);
			if (characters_written < 0)
			{
				characters_written = available_characters_to_write - 1;
			}
		}
	}
	else if (ustrncmp(L"#switch_side_time", token, token_length) == 0)
	{
		long time_left_in_seconds = game_engine_globals->round_timer_in_seconds;

		characters_written = usnzprintf(destination, available_characters_to_write, L"%d", time_left_in_seconds);
		if (characters_written < 0)
		{
			characters_written = available_characters_to_write - 1;
		}
	}
	else
	{
		long game_engine_characters_written = current_game_engine()->parse_multiplayer_string_token(token, token_length, event_data, destination, available_characters_to_write);

		if (game_engine_characters_written != 0)
		{
			characters_written = game_engine_characters_written;
		}
		else
		{
			characters_written = MIN(available_characters_to_write - 1, token_length);
			ustrnzcpy(destination, token, characters_written + 1);
		}
	}

	return characters_written;
}

static void game_engine_get_player_name(long player_index, c_static_wchar_string<512> *text)
{
	player_datum *player = player_get(player_index);

	text->set(player->configuration.name);
#ifndef TAG_BUILD
	user_interface_parse_normal_string(text);
#endif
}

void game_engine_get_team_name(long team_index, c_static_wchar_string<512> *name)
{
	s_game_globals *globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1429, multiplayer_globals)->universal, 0, s_multiplayer_universal_globals_definition);
	name->clear();
	match_assert(THIS_FILE, 1433, universal_data);

	if (universal_data->team_names.index != NONE)
	{
		string_id string = string_id_number(team_index == NONE ? k_multiplayer_team_count : team_index);

		string_list_get_normal_string(universal_data->team_names.index, string, name);
	}
}

void game_engine_handle_event(s_game_engine_event_data const *event_data)
{
	if (event_data->audience_player_index == NONE)
	{
		c_player_in_game_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			notify_audience_member_of_event(player_iterator.get_index(), event_data);
		}
	}
	else
	{
		notify_audience_member_of_event(event_data->audience_player_index, event_data);
	}

#ifndef TAG_BUILD
	send_event_to_achievements(event_data);
#endif
}

#ifndef TAG_BUILD
/* the name is ours */
void send_event_to_achievements(s_game_engine_event_data const *event_data)
{
	player_datum *player = event_data->cause_player_index != NONE ? player_get(event_data->cause_player_index) : NULL;
	unsigned __int64 local_xuid;

	XUserGetXUID(0, &local_xuid);

	bool caused_by_local_player = player && csmemcmp(&player->player_identifier, &local_xuid, sizeof(local_xuid)) == 0;

	switch (event_data->event_type)
	{
	case _game_engine_event_type_general:
		switch (event_data->event)
		{
		case _game_engine_general_event_player_quit:
			{
				s_achievement_event_player_quit event;

				achievement_manager::get()->handle_event(&event);
			}
			break;
		case _game_engine_general_event_time_expired:
		case _game_engine_general_event_game_over:
		case _game_engine_general_event_round_over:
			{
				game_options options;

				csmemcpy(&options, game_options_get(), sizeof(options));

				s_achievement_event_multiplayer_level_complete event(options.map_id, options.game_variant);

				achievement_manager::get()->handle_event(&event);
			}
			break;
		case _game_engine_general_event_kill:
		case _game_engine_general_event_killed_by_unknown:
		case _game_engine_general_event_killed_by_falling:
		case _game_engine_general_event_kill_collision:
		case _game_engine_general_event_kill_melee:
		case _game_engine_general_event_kill_flag_carrier:
		case _game_engine_general_event_kill_bomb_carrier:
		case _game_engine_general_event_kill_sticky_grenade:
		case _game_engine_general_event_kill_sniper:
		case _game_engine_general_event_kill_stealth_melee:
			if (caused_by_local_player)
			{
				s_achievement_event_multiplayer_kill event(event_data->event, event_data->effect_player_index);

				achievement_manager::get()->handle_event(&event);
			}
			break;
		case _game_engine_general_event_boarded_vehicle:
			if (caused_by_local_player)
			{
				s_achievement_event_vehicle_boarded event;

				achievement_manager::get()->handle_event(&event);
			}
			break;
		}
		break;
	case _game_engine_event_type_flavor:
	case _game_engine_event_type_race:
		if (caused_by_local_player)
		{
			s_achievement_event_game_engine_event event(event_data->event_type, event_data->event);

			achievement_manager::get()->handle_event(&event);
		}
		break;
	}
}
#endif

static void notify_audience_member_of_event(long player_index, s_game_engine_event_data const *event_data)
{
	player_datum *player = player_get(player_index);
	s_multiplayer_event_response_definition *found_message = NULL;

	if (player_index == event_data->cause_player_index)
	{
		found_message = find_event_response(player_index, event_data, _game_engine_event_audience_cause_player);
	}
	if (found_message == NULL && player_index == event_data->effect_player_index)
	{
		found_message = find_event_response(player_index, event_data, _game_engine_event_audience_effect_player);
	}
	if (found_message == NULL && player->configuration.team_index == event_data->cause_team_index)
	{
		found_message = find_event_response(player_index, event_data, _game_engine_event_audience_cause_team);
	}
	if (found_message == NULL && player->configuration.team_index == event_data->effect_team_index)
	{
		found_message = find_event_response(player_index, event_data, _game_engine_event_audience_effect_team);
	}
	if (found_message == NULL)
	{
		found_message = find_event_response(player_index, event_data, _game_engine_event_audience_all);
	}
	if (found_message != NULL)
	{
		player_submit_event_response(player_index, event_data, found_message);
	}
}

static s_multiplayer_event_response_definition *find_event_response(long player_index, s_game_engine_event_data const *event_data, long audience)
{
	s_game_globals *globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 848, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_event_response_definition *out_response = NULL;
	tag_block *block = NULL;
	long block_index;

	switch (event_data->event_type)
	{
	case _game_engine_event_type_general:
		block = &runtime_data->general_events;
		break;
	case _game_engine_event_type_slayer:
		block = &runtime_data->slayer_events;
		break;
	case _game_engine_event_type_ctf:
		block = &runtime_data->ctf_events;
		break;
	case _game_engine_event_type_oddball:
		block = &runtime_data->oddball_events;
		break;
	case _game_engine_event_type_king:
		block = &runtime_data->king_events;
		break;
	case _game_engine_event_type_flavor:
		block = &runtime_data->flavor_events;
		break;
	case _game_engine_event_type_juggernaut:
		block = &runtime_data->juggernaut_events;
		break;
	case _game_engine_event_type_territories:
		block = &runtime_data->territories_events;
		break;
	case _game_engine_event_type_assault:
		block = &runtime_data->assault_events;
		break;
	case _game_engine_event_type_race:
		return NULL;
	}
	match_assert(THIS_FILE, 867, block!=NULL);

	for (block_index = 0; block_index < block->count; block_index++)
	{
		s_multiplayer_event_response_definition *response = TAG_BLOCK_GET_ELEMENT(block, block_index, s_multiplayer_event_response_definition);

		if (response->event == event_data->event && response->audience == audience)
		{
			bool valid = true;

			switch (response->required_input)
			{
			case _game_engine_event_input_cause_player:
				valid = valid && event_data->cause_player_index != NONE;
				break;
			case _game_engine_event_input_cause_team:
				valid = valid && event_data->cause_team_index != NONE;
				break;
			case _game_engine_event_input_effect_player:
				valid = valid && event_data->effect_player_index != NONE;
				break;
			case _game_engine_event_input_effect_team:
				valid = valid && event_data->effect_team_index != NONE;
				break;
			}

			switch (response->excluded_input)
			{
			case _game_engine_event_input_cause_player:
				valid = valid && event_data->cause_player_index != player_index;
				break;
			case _game_engine_event_input_cause_team:
				valid = valid && event_data->cause_team_index != player_get(player_index)->configuration.team_index;
				break;
			case _game_engine_event_input_effect_player:
				valid = valid && event_data->effect_player_index != player_index;
				break;
			case _game_engine_event_input_effect_team:
				valid = valid && event_data->effect_team_index != player_get(player_index)->configuration.team_index;
				break;
			}

			if (valid)
			{
				out_response = response;
				break;
			}
		}
	}

	return out_response;
}

static void player_submit_event_response(long player_index, s_game_engine_event_data const *event_data, s_multiplayer_event_response_definition *response_definition)
{
	player_datum *player = player_get(player_index);
	s_game_globals *globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1267, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	if (player->user_index != NONE &&
		(!game_is_finished() || event_data->event_type == _game_engine_event_type_general && event_data->event == _game_engine_general_event_game_over))
	{
		/* the name is a guess; with several local players the messages that concern everybody do not go to each of them */
		bool suppress_messages = false;

		if (players_user_active_count() >= 2)
		{
			switch (event_data->event_type)
			{
			case _game_engine_event_type_general:
				switch (event_data->event)
				{
				case _game_engine_general_event_one_minute_to_win:
				case _game_engine_general_event_team_one_minute_to_win:
				case _game_engine_general_event_half_minute_to_win:
				case _game_engine_general_event_team_half_minute_to_win:
				case _game_engine_general_event_30_minutes_left:
				case _game_engine_general_event_15_minutes_left:
				case _game_engine_general_event_5_minutes_left:
				case _game_engine_general_event_1_minute_left:
				case _game_engine_general_event_gained_lead:
				case _game_engine_general_event_gained_team_lead:
				case _game_engine_general_event_lost_lead:
				case _game_engine_general_event_lost_team_lead:
				case _game_engine_general_event_tied_leader:
				case _game_engine_general_event_tied_team_leader:
				case _game_engine_general_event_30_seconds_left:
				case _game_engine_general_event_10_seconds_left:
				case _game_engine_general_event_boarded_vehicle:
				case _game_engine_general_event_ten_seconds_to_win:
				case _game_engine_general_event_team_ten_seconds_to_win:
					suppress_messages = true;
					break;
				case _game_engine_general_event_kill:
				case _game_engine_general_event_kill_collision:
				case _game_engine_general_event_kill_melee:
				case _game_engine_general_event_kill_sticky_grenade:
				case _game_engine_general_event_kill_sniper:
				case _game_engine_general_event_kill_stealth_melee:
					if (response_definition->audience == _game_engine_event_audience_cause_team || response_definition->audience == _game_engine_event_audience_effect_team)
					{
						suppress_messages = true;
					}
					break;
				}
				break;
			case _game_engine_event_type_oddball:
				if (event_data->event == _game_engine_oddball_event_ball_picked_up)
				{
					suppress_messages = true;
				}
				break;
			case _game_engine_event_type_king:
				switch (event_data->event)
				{
				case _game_engine_king_event_hill_controlled:
				case _game_engine_king_event_hill_contested:
				case _game_engine_king_event_hill_controlled_team:
				case _game_engine_king_event_hill_contested_team:
					suppress_messages = true;
					break;
				}
				break;
			case _game_engine_event_type_juggernaut:
				if (event_data->event == _game_engine_juggernaut_event_new_juggernaut)
				{
					suppress_messages = true;
				}
				break;
			}
		}

		if (!suppress_messages)
		{
			if (response_definition->display_string != NONE && response_definition->display_string != _string_id_empty_string)
			{
				wchar_t buffer[256];
				c_static_wchar_string<512> list_string;

				match_assert(THIS_FILE, 1358, runtime_data);
				string_list_get_normal_string(runtime_data->multiplayer_text.index, response_definition->display_string, &list_string);
				build_multiplayer_string(list_string, event_data, NUMBEROF(buffer), buffer);
				if (TEST_BIT(response_definition->flags, _multiplayer_event_response_quantity_message_bit))
				{
					wchar_t plural_buffer[256];
					c_static_wchar_string<512> plural_list_string;

					string_list_get_normal_string(runtime_data->multiplayer_text.index, response_definition->display_string_plural_string, &plural_list_string);
					build_multiplayer_string(plural_list_string, event_data, NUMBEROF(plural_buffer), plural_buffer);
#ifndef TAG_BUILD
					hud_print_quantity_message(player->user_index, buffer, plural_buffer, event_data->event_quantity);
#endif
				}
#ifndef TAG_BUILD
				else
				{
					hud_print_message_from_buffer(player->user_index, buffer);
				}
#endif
			}

			if (response_definition->primary_string != NONE && response_definition->primary_string != _string_id_empty_string)
			{
#ifndef TAG_BUILD
				long duration = response_definition->primary_string_duration_in_seconds;
#endif
				wchar_t buffer[256];
				c_static_wchar_string<512> list_string;

				string_list_get_normal_string(runtime_data->multiplayer_text.index, response_definition->primary_string, &list_string);
				build_multiplayer_string(list_string, event_data, NUMBEROF(buffer), buffer);
#ifndef TAG_BUILD
				hud_set_primary_message(player->user_index, buffer, game_seconds_to_ticks_round((real)duration));
#endif
			}
		}

		player_submit_event_response_sounds(player_index, event_data, response_definition);
	}
}

static void player_submit_event_response_sounds(long player_index, s_game_engine_event_data const *event_data, s_multiplayer_event_response_definition *response_definition)
{
	bool sound_is_announcer = TEST_BIT(response_definition->default_sound.flags, _multiplayer_event_sound_announcer_bit);
	e_language sound_language = sound_is_announcer ? get_current_language() : k_first_language;
	long sound_tag_index = response_definition->default_sound.sounds[sound_language].index;
	long delay_in_ticks = response_definition->announcer_sound_delay_in_seconds == 0.0f ? 0 : game_seconds_to_ticks_round(response_definition->announcer_sound_delay_in_seconds);

	if (response_definition->sound_permutations.count > 0)
	{
		real random_value = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1232, 0.0f, 1.0f);
		real total = 0.0f;
		long sound_permutation_index;

		for (sound_permutation_index = 0; sound_permutation_index < response_definition->sound_permutations.count; sound_permutation_index++)
		{
			s_multiplayer_event_sound_response_definition *sound_permutation = TAG_BLOCK_GET_ELEMENT(&response_definition->sound_permutations, sound_permutation_index, s_multiplayer_event_sound_response_definition);

			total += sound_permutation->probability;
			if (total < random_value)
			{
				sound_tag_index = sound_permutation->sounds[sound_language].index;
				sound_is_announcer = TEST_BIT(sound_permutation->flags, _multiplayer_event_sound_announcer_bit);
				break;
			}
		}
	}

	if (sound_tag_index != NONE)
	{
		game_engine_play_multiplayer_sound(sound_tag_index, delay_in_ticks, event_data, sound_is_announcer);
	}
}

void game_engine_send_event(s_game_engine_event_data *event_data)
{
	if (!game_is_predicted())
	{
		simulation_action_multiplayer_event(event_data);
		game_engine_handle_event(event_data);
	}
}

void game_engine_initialize_event(long event_type, long event, s_game_engine_event_data *event_data)
{
	event_data->event_type = event_type;
	event_data->event = event;
	event_data->audience_player_index = NONE;
	event_data->cause_player_index = NONE;
	event_data->cause_team_index = NONE;
	event_data->effect_player_index = NONE;
	event_data->effect_team_index = NONE;
	event_data->event_quantity = 0;
	event_data->territory_index = NONE;
}

void game_engine_set_event_cause_player_and_team(long player_index, s_game_engine_event_data *event_data)
{
	event_data->cause_player_index = player_index;
	event_data->cause_team_index = player_get(player_index)->configuration.team_index;
}

void game_engine_set_event_effect_player_and_team(long player_index, s_game_engine_event_data *event_data)
{
	event_data->effect_player_index = player_index;
	event_data->effect_team_index = player_get(player_index)->configuration.team_index;
}

long find_netpoints(real_point3d *center, real radius, real height, short type, short team_index, short identifier, long maximum_count, long *netpoint_indices)
{
	long count = 0;
	real max_distance_squared = radius * radius;
	scenario *scenario = global_scenario_get();
	short netpoint_index;
	real closest_distance_squared = 0.0f;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1651, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

		if (type != NONE && type != netpoint->type)
		{
			continue;
		}
		if (team_index != NONE && team_index != netpoint->team_index)
		{
			continue;
		}
		if (identifier != NONE && identifier != netpoint->identifier)
		{
			continue;
		}

		real distance_squared = 0.0f;
		if (center)
		{
			real_point3d netpoint_position;

			scenario_netpoint_get_position_and_facing(netpoint_index, &netpoint_position, NULL);
			distance_squared = distance_squared3d(&netpoint_position, center);
		}

		if (center && radius >= 0.0f && distance_squared > max_distance_squared)
		{
			continue;
		}
		if (center && height > 0.0f && fabs(netpoint->position.z - center->z) > height)
		{
			continue;
		}

		if (count < maximum_count)
		{
			netpoint_indices[count] = netpoint_index;
			count++;
		}
		/* an original bug: closest_distance_squared is still 0 here, so the first netpoint is never replaced by a closer one */
		else if (count == 1 && distance_squared < closest_distance_squared)
		{
			netpoint_indices[0] = netpoint_index;
			closest_distance_squared = distance_squared;
		}
	}

	return count;
}

long find_netpoint(real_point3d *center, real radius, real height, short type, short team_index, short identifier)
{
	long result = NONE;

	find_netpoints(center, radius, height, type, team_index, identifier, 1, &result);

	return result;
}

void handle_scenario_default_starting_equipment(long unit_index, long *frag_grenade_count, long *plasma_grenade_count)
{
	scenario *scenario = global_scenario_get();
	long starting_equipment_index;

	for (starting_equipment_index = 0; starting_equipment_index < scenario->starting_equipment.count; starting_equipment_index++)
	{
		scenario_starting_equipment *starting_equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1832, scenario)->starting_equipment, starting_equipment_index, scenario_starting_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(starting_equipment->game_types), starting_equipment->game_types) != NONE)
		{
			long const maximum_weapon_count = 2;
			long slot_index;
			long collection_index;
			long starting_weapon_definition_indices[maximum_weapon_count];

			unit_delete_all_weapons(unit_index);
			starting_weapon_definition_indices[0] = NONE;
			starting_weapon_definition_indices[1] = NONE;

			for (collection_index = 0; collection_index < MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS; collection_index++)
			{
				if (starting_equipment->item_collections[collection_index].index != NONE)
				{
					string_id dummy;
					long item_definition_index = random_item(starting_equipment->item_collections[collection_index].index, &dummy);

					if (item_definition_index != NONE)
					{
						if (starting_weapon_definition_indices[0] == NONE)
						{
							starting_weapon_definition_indices[0] = item_definition_index;
						}
						else if (item_definition_index != starting_weapon_definition_indices[0])
						{
							starting_weapon_definition_indices[1] = item_definition_index;
							break;
						}
					}
				}
			}

			if (current_game_variant()->starting_equipment_primary == _game_variant_starting_weapon_random)
			{
				starting_weapon_definition_indices[1] = remap_starting_weapon_index(starting_weapon_definition_indices[1], current_game_variant()->starting_equipment_secondary, NONE);
				starting_weapon_definition_indices[0] = remap_starting_weapon_index(starting_weapon_definition_indices[0], current_game_variant()->starting_equipment_primary, starting_weapon_definition_indices[1]);
			}
			else
			{
				starting_weapon_definition_indices[0] = remap_starting_weapon_index(starting_weapon_definition_indices[0], current_game_variant()->starting_equipment_primary, NONE);
				starting_weapon_definition_indices[1] = remap_starting_weapon_index(starting_weapon_definition_indices[1], current_game_variant()->starting_equipment_secondary, starting_weapon_definition_indices[0]);
			}

			for (slot_index = 0; slot_index < maximum_weapon_count; slot_index++)
			{
				if (starting_weapon_definition_indices[slot_index] != NONE)
				{
					object_placement_data placement_data;
					long weapon_index;
					string_id variant_name = _string_id_empty_string;

					object_placement_data_new(&placement_data, starting_weapon_definition_indices[slot_index], NONE, NULL);
					placement_data.variant_name = variant_name;

					weapon_index = object_new(&placement_data);
					if (weapon_index != NONE)
					{
						item_datum *item = item_get(weapon_index);

						if (!unit_has_weapon_definition_index(unit_index, item->definition_index))
						{
							unit_add_weapon_to_inventory(unit_index, weapon_index, 1);
						}
						else
						{
							object_delete(weapon_index);
						}
					}
				}
			}

			if (TEST_BIT(starting_equipment->flags, _starting_equipment_no_grenades_bit))
			{
				*frag_grenade_count = 0;
				*plasma_grenade_count = 0;
			}

			if (TEST_BIT(starting_equipment->flags, _starting_equipment_plasma_grenades_only_bit))
			{
				*plasma_grenade_count = *plasma_grenade_count + *frag_grenade_count;
				*frag_grenade_count = 0;
			}

			break;
		}
	}
}

static long remap_starting_weapon_index(long weapon_definition_index, char starting_weapon, long avoid_definition_index)
{
	long result = weapon_definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1728, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (starting_weapon)
	{
	case _game_variant_starting_weapon_map_default:
		break;
	case _game_variant_starting_weapon_none:
		result = NONE;
		break;
	case _game_variant_starting_weapon_random:
		do
		{
			result = remap_starting_weapon_index(weapon_definition_index, _random_range(get_random_seed_address(), "random starting weapon", THIS_FILE, 1742, _game_variant_starting_weapon_battle_rifle, _game_variant_starting_weapon_sentinel_beam), avoid_definition_index);
		}
		while ((result == avoid_definition_index && avoid_definition_index != NONE) || result == NONE);
		break;
	case _game_variant_starting_weapon_battle_rifle:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1747, runtime_data)->weapons, _weapon_list_battle_rifle, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_magnum:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1751, runtime_data)->weapons, _weapon_list_magnum, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_smg:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1755, runtime_data)->weapons, _weapon_list_smg, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_plasma_pistol:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1759, runtime_data)->weapons, _weapon_list_plasma_pistol, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_plasma_rifle:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1763, runtime_data)->weapons, _weapon_list_plasma_rifle, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_rocket_launcher:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1767, runtime_data)->weapons, _weapon_list_rocket_launcher, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_shotgun:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1771, runtime_data)->weapons, _weapon_list_shotgun, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_sniper_rifle:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1775, runtime_data)->weapons, _weapon_list_sniper_rifle, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_brute_shot:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1779, runtime_data)->weapons, _weapon_list_brute_shot, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_needler:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1783, runtime_data)->weapons, _weapon_list_needler, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_carbine:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1787, runtime_data)->weapons, _weapon_list_carbine, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_beam_rifle:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1791, runtime_data)->weapons, _weapon_list_beam_rifle, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_unused15:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1795, runtime_data)->weapons, _weapon_list_disintegrator, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_unused16:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1799, runtime_data)->weapons, _weapon_list_fuel_rod_gun, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_plasma_sword:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1803, runtime_data)->weapons, _weapon_list_energy_sword, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_brute_plasma_rifle:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1807, runtime_data)->weapons, _weapon_list_brute_plasma_rifle, tag_reference)->index;
		break;
	case _game_variant_starting_weapon_sentinel_beam:
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1811, runtime_data)->weapons, _weapon_list_sentinel_beam, tag_reference)->index;
		break;
	}

	return result;
}

static real item_collection_get_total_weight(item_collection_definition *item_collection)
{
	long permutation_index;
	long permutation_count = item_collection->permutations.count;
	item_permutation_definition *permutations = (item_permutation_definition *)tag_block_get_address(&item_collection->permutations);
	real total;

	match_assert(THIS_FILE, 1942, item_collection->permutations.count<=0 || permutations);

	total = 0.0f;

	for (permutation_index = 0; permutation_index < permutation_count; permutation_index++)
	{
		total += permutations[permutation_index].weight;
	}

	return total;
}

static real vehicle_collection_get_total_weight(vehicle_collection_definition *vehicle_collection)
{
	long permutation_index;
	long permutation_count = vehicle_collection->permutations.count;
	vehicle_permutation_definition *permutations = (vehicle_permutation_definition *)tag_block_get_address(&vehicle_collection->permutations);
	real total;

	match_assert(THIS_FILE, 1959, vehicle_collection->permutations.count<=0 || permutations);

	total = 0.0f;

	for (permutation_index = 0; permutation_index < permutation_count; permutation_index++)
	{
		total += permutations[permutation_index].weight;
	}

	return total;
}

long first_object_from_collection(long collection_tag_index)
{
	long object_definition_index = NONE;

	if (collection_tag_index != NONE)
	{
		unsigned long group_tag = tag_get_group_tag(collection_tag_index);
		switch (group_tag)
		{
		case ITEM_COLLECTION_DEFINITION_TAG:
			{
				item_collection_definition *item_collection = (item_collection_definition *)tag_get(ITEM_COLLECTION_DEFINITION_TAG, collection_tag_index);
				item_permutation_definition *permutations = (item_permutation_definition *)tag_block_get_address(&item_collection->permutations);
				long permutation_count = item_collection->permutations.count;

				if (permutation_count > 0)
				{
					match_assert(THIS_FILE, 1990, permutations);

					object_definition_index = permutations->item.index;
				}
			}
			break;
		case VEHICLE_COLLECTION_DEFINITION_TAG:
			{
				vehicle_collection_definition *vehicle_collection = (vehicle_collection_definition *)tag_get(VEHICLE_COLLECTION_DEFINITION_TAG, collection_tag_index);
				vehicle_permutation_definition *permutations = (vehicle_permutation_definition *)tag_block_get_address(&vehicle_collection->permutations);
				long permutation_count = vehicle_collection->permutations.count;

				if (permutation_count > 0)
				{
					match_assert(THIS_FILE, 2005, permutations);

					object_definition_index = permutations->vehicle.index;
				}
			}
			break;
		}
	}

	return object_definition_index;
}

long random_item(long item_collection_index, string_id *variant_name)
{
	item_collection_definition *item_collection = (item_collection_definition *)tag_get(ITEM_COLLECTION_DEFINITION_TAG, item_collection_index);
	item_permutation_definition *permutations = (item_permutation_definition *)tag_block_get_address(&item_collection->permutations);
	long permutation_count = item_collection->permutations.count;
	long item_definition_index = NONE;
	real total_weight = item_collection_get_total_weight(item_collection);

	if (permutation_count > 1)
	{
		real random = (real)_random_range(get_random_seed_address(), "random-item-collection", THIS_FILE, 2030, 0, (short)total_weight);

		for (long permutation_index = 0; permutation_index < permutation_count; permutation_index++)
		{
			match_assert(THIS_FILE, 2035, permutations);

			item_permutation_definition *permutation = &permutations[permutation_index];

			match_assert(THIS_FILE, 2037, permutation);

			random -= permutation->weight;
			if (random <= 0.0f)
			{
				item_definition_index = permutation->item.index;
				if (variant_name != NULL)
				{
					*variant_name = permutation->variant_name;
				}
				break;
			}
		}
	}
	else if (permutation_count > 0)
	{
		match_assert(THIS_FILE, 2054, permutations);

		item_definition_index = permutations->item.index;
		if (variant_name != NULL)
		{
			*variant_name = permutations->variant_name;
		}
	}

	return item_definition_index;
}

long random_vehicle(long vehicle_collection_index, string_id *variant_name)
{
	vehicle_collection_definition *vehicle_collection = (vehicle_collection_definition *)tag_get(VEHICLE_COLLECTION_DEFINITION_TAG, vehicle_collection_index);
	vehicle_permutation_definition *permutations = (vehicle_permutation_definition *)tag_block_get_address(&vehicle_collection->permutations);

	match_assert(THIS_FILE, 2071, permutations);

	long permutation_count = vehicle_collection->permutations.count;
	long vehicle_definition_index = NONE;
	real total_weight = vehicle_collection_get_total_weight(vehicle_collection);

	if (permutation_count > 1)
	{
		real random = (real)_random_range(get_random_seed_address(), "random-vehicle-collection", THIS_FILE, 2079, 0, (short)total_weight);

		for (long permutation_index = 0; permutation_index < permutation_count; permutation_index++)
		{
			vehicle_permutation_definition *permutation = &permutations[permutation_index];

			random -= permutation->weight;
			if (random <= 0.0f)
			{
				vehicle_definition_index = permutation->vehicle.index;
				if (variant_name != NULL)
				{
					*variant_name = permutation->variant_name;
				}
				break;
			}
		}
	}
	else if (permutation_count > 0)
	{
		vehicle_definition_index = permutations->vehicle.index;
		if (variant_name != NULL)
		{
			*variant_name = permutations->variant_name;
		}
	}

	return vehicle_definition_index;
}

long game_engine_get_game_object_definition_index(long game_object_index)
{
	long index = NONE;

	if (game_engine_running())
	{
		s_game_globals *globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2120, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

		switch (game_object_index)
		{
		case _game_engine_game_object_ball:
			match_assert(THIS_FILE, 2125, runtime_data);
			index = runtime_data->ball.index;
			break;
		case _game_engine_game_object_flag:
			match_assert(THIS_FILE, 2130, runtime_data);
			index = runtime_data->flag.index;
			break;
		case _game_engine_game_object_bomb:
			match_assert(THIS_FILE, 2135, runtime_data);
			index = runtime_data->bomb.index;
			break;
		case _game_engine_game_object_juggernaut_powerup:
			match_assert(THIS_FILE, 2140, runtime_data);
			index = runtime_data->juggernaut_powerup.index;
			break;
		}

		match_vassert(THIS_FILE, 2145, index != NONE, "game_engine_get_game_object_definition_index: object not found!");
	}

	return index;
}

void game_engine_verify_current_map(void)
{
	netgame_verify_spawn_points(_game_engine_type_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 0 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_type_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 1 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_type_slayer, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for slayer %d/%d");
	netgame_verify_spawn_points(_game_engine_type_oddball, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for oddball %d/%d");
	netgame_verify_spawn_points(_game_engine_type_king, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for king %d/%d");
	netgame_verify_equipment(_game_engine_type_ctf, "NETGAME MAP FAILURE: failed to find any equipment for ctf");
	netgame_verify_equipment(_game_engine_type_slayer, "NETGAME MAP FAILURE: failed to find any equipment for slayer");
	netgame_verify_equipment(_game_engine_type_oddball, "NETGAME MAP FAILURE: failed to find any equipment for oddball");
	netgame_verify_equipment(_game_engine_type_king, "NETGAME MAP FAILURE: failed to find any equipment for king");
}

static void netgame_verify_spawn_points(short game_type, short team_index, short minimum_count, char const *message)
{
	scenario const *scenario = global_scenario_get();
	short player_index;
	long count = 0;

	for (player_index = 0; player_index < scenario->players.count; player_index++)
	{
		scenario_player *player = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2247, scenario)->players, player_index, scenario_player);

		if (match_game_type(game_type, NUMBEROF(player->game_types), player->game_types))
		{
			count++;
		}
	}

	if (count < minimum_count)
	{
		error(_error_category_multiplayer, _error_silent, message, count, minimum_count);
	}
}

static void netgame_verify_equipment(short game_type, char const *message)
{
	long count = 0;
	scenario *scenario = global_scenario_get();
	short index;

	for (index = 0; index < scenario->netgame_equipment.count; index++)
	{
		scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2273, scenario)->netgame_equipment, index, scenario_netgame_equipment);

		if (match_game_type(game_type, NUMBEROF(equipment->game_types), equipment->game_types))
		{
			count++;
		}
	}

	if (count == 0)
	{
		error(_error_category_multiplayer, _error_silent, message);
	}
}

void c_player_in_game_iterator::begin()
{
	m_player_iterator.begin(player_data);
}

bool c_player_in_game_iterator::next()
{
	m_player_iterator.m_datum = (player_datum *)data_iterator_next(&m_player_iterator.m_iterator);
	while (m_player_iterator.m_datum && TEST_BIT(m_player_iterator.m_datum->flags, _player_left_game_bit))
	{
		m_player_iterator.m_datum = (player_datum *)data_iterator_next(&m_player_iterator.m_iterator);
	}

	return m_player_iterator.m_datum != NULL;
}

player_datum *c_player_in_game_iterator::get_datum()
{
	return m_player_iterator.m_datum;
}

long c_player_in_game_iterator::get_index()
{
	return m_player_iterator.m_iterator.index;
}

void c_player_with_unit_iterator::begin()
{
	m_player_iterator.begin(player_data);
}

bool c_player_with_unit_iterator::next()
{
	m_player_iterator.m_datum = (player_datum *)data_iterator_next(&m_player_iterator.m_iterator);
	while (m_player_iterator.m_datum && m_player_iterator.m_datum->unit_index == NONE)
	{
		m_player_iterator.m_datum = (player_datum *)data_iterator_next(&m_player_iterator.m_iterator);
	}

	return m_player_iterator.m_datum != NULL;
}

player_datum *c_player_with_unit_iterator::get_datum()
{
	return m_player_iterator.m_datum;
}

long c_player_with_unit_iterator::get_index()
{
	return m_player_iterator.m_iterator.index;
}

c_game_engine const *current_game_engine(void)
{
	match_assert(THIS_FILE, 2390, game_engine_globals->game_engine_index>=0 && game_engine_globals->game_engine_index<k_number_of_game_engine_types);

	return game_engines[game_engine_globals->game_engine_index];
}

s_game_variant const *current_game_variant(void)
{
	match_assert(THIS_FILE, 2398, game_options_get()!=NULL);

	return &game_options_get()->game_variant;
}

long game_engine_get_carried_multiplayer_weapon_index(long player_index, long multiplayer_type)
{
	player_datum *player = player_get(player_index);
	long carried_multiplayer_weapon_index = NONE;

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		long weapon_num;

		for (weapon_num = 0; weapon_num < MAXIMUM_WEAPONS_PER_UNIT; weapon_num++)
		{
			long weapon_index = unit->unit.weapon_object_indices[weapon_num];

			if (weapon_index != NONE && weapon_get_multiplayer_type(weapon_index) == multiplayer_type)
			{
				carried_multiplayer_weapon_index = weapon_index;
				break;
			}
		}
	}

	return carried_multiplayer_weapon_index;
}

void game_engine_handle_time_messages(long player_index, long new_score)
{
	if (current_game_variant()->score_to_win_round - new_score == 10)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, game_engine_has_teams() ? _game_engine_general_event_team_ten_seconds_to_win : _game_engine_general_event_ten_seconds_to_win, &event_data);
		game_engine_set_event_cause_player_and_team(player_index, &event_data);
		game_engine_send_event(&event_data);
	}

	if (current_game_variant()->score_to_win_round - new_score == 30)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, game_engine_has_teams() ? _game_engine_general_event_team_half_minute_to_win : _game_engine_general_event_half_minute_to_win, &event_data);
		game_engine_set_event_cause_player_and_team(player_index, &event_data);
		game_engine_send_event(&event_data);
	}

	if (current_game_variant()->score_to_win_round - new_score == 60)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, game_engine_has_teams() ? _game_engine_general_event_team_one_minute_to_win : _game_engine_general_event_one_minute_to_win, &event_data);
		game_engine_set_event_cause_player_and_team(player_index, &event_data);
		game_engine_send_event(&event_data);
	}
}

#ifndef TAG_BUILD
/* the name is ours */
real_vector4d *set_ring_vertex_position(real_vector4d *position, real x, real y, real z, real w)
{
	position->i = x;
	position->j = y;
	position->k = z;
	position->l = w;

	return position;
}
#endif

void game_engine_render_ring(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry, real_point2d const *points, long point_count, real_point3d const *center, real radius, real length, real_rgb_color const *color, real height)
{
#ifndef TAG_BUILD
	/* One function of the original's file has a variable aligned to 16 bytes that leaves no code: only then does the compiler keep the parameters of all
	   static functions of a file out of ebx. In which function it stood and what it was is not known. */
	__declspec(align(16)) real_vector4d unknown_vector;
#endif
	real ring_inner_radius = 0.0f;
	real ring_outer_radius = radius - 0.0001f;
	bool visible = true;
	real camera_distance = distance2d((real_point2d const *)&render.camera.position, (real_point2d const *)center);
	real distance_from_edge = camera_distance - radius;

	distance_from_edge = PIN(distance_from_edge, 0.0f, radius * k_ring_fade_distance_scale);

	real fade = 1.0f - distance_from_edge / (radius * k_ring_fade_distance_scale);

	if (fade > 0.0f)
	{
		ring_inner_radius += fade * radius * 2.0f;
		ring_outer_radius += fade * radius * 2.0f;
	}
	else
	{
		visible = false;
	}

#ifndef TAG_BUILD
	if (visible)
	{
		rasterizer_shader_signal_new_extern_info(NULL);
		rasterizer_submit_geometry_decompression(0, NULL);
		rasterizer_dynamic_geometry_submit_shaders(shader_index, geometry->implementation_index, level_of_detail, layer_index, pass_index);

		unsigned long previous_cull_mode = rasterizer_get_renderstate(D3DRS_CULLMODE);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
		rasterizer_submit_stream_and_declaration_flush();

		real u_distance_scale = 0.0f;
		{
			real segment_length = height * 1.2f;
			real segment_count = length / segment_length;
			real rounded_count = (real)FLOOR(real_to_long_round(segment_count), 2);

			u_distance_scale = rounded_count / length;
		}

		real current_u = 0.0f;
		{
			long period = game_tick_rate() * 2;
			long ticks = game_time_get() % period;

			current_u = (real)ticks / (real)period;
		}

		s_ring_vertex *vertices = (s_ring_vertex *)_alloca(2 * (point_count + 1) * sizeof(s_ring_vertex));
		long point_index;
		for (point_index = 0; point_index <= point_count; point_index++)
		{
			long index = point_index != point_count ? point_index : 0;
			real distance = distance2d((real_point2d const *)&render.camera.position, &points[index]);
			real alpha = (ring_outer_radius - distance) / (ring_outer_radius - ring_inner_radius);

			alpha = PIN(alpha, 0.0f, 1.0f);

			real_point3d ring_points[2];

			ring_points[0].x = points[index].x;
			ring_points[0].y = points[index].y;
			ring_points[0].z = center->z;
			ring_points[1] = ring_points[0];
			ring_points[1].z += height;

			s_ring_vertex *lower = &vertices[2 * point_index];
			s_ring_vertex *upper = lower + 1;

			set_ring_vertex_position(&lower->position, ring_points[0].x, ring_points[0].y, ring_points[0].z, 1.0f);
			lower->texcoord.x = current_u;
			lower->texcoord.y = 1.0f;
			lower->color = real_a_rgb_color_to_pixel32(alpha, color);
			set_ring_vertex_position(&upper->position, ring_points[1].x, ring_points[1].y, ring_points[1].z, 1.0f);
			upper->texcoord.x = current_u;
			upper->texcoord.y = 0.0f;
			upper->color = lower->color;

			long previous_vertex_index = index ? point_index - 1 : point_count - 1;
			real edge_length_2d = distance2d(&points[index], &points[previous_vertex_index]);

			current_u -= u_distance_scale * edge_length_2d;
		}

		rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2 * point_count, vertices, sizeof(s_ring_vertex));
		rasterizer_submit_renderstate(D3DRS_CULLMODE, previous_cull_mode);
	}
#endif // TAG_BUILD
}

void game_engine_get_scenario_string(string_id string, c_static_wchar_string<512> *text)
{
	long string_list_index = global_scenario_get()->game_engine_strings.index;

	text->clear();
	if (string_list_index != NONE)
	{
		string_list_get_normal_string(string_list_index, string, text);
	}
}

bool game_engine_point_within_disc(real_point3d const *point, real_point3d const *center, real radius, real lower_height, real upper_height)
{
	bool within_disc = false;

	if (distance_squared2d((real_point2d const *)center, (real_point2d const *)point) < radius * radius &&
		point->z - center->z < upper_height &&
		center->z - point->z < lower_height)
	{
		within_disc = true;
	}

	return within_disc;
}

long player_get_composite_score(long player_index)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	long player_composite_score = 0;

	if (statborg != NULL)
	{
		player_datum *player = player_get(player_index);

		if (game_engine_has_teams())
		{
			if (player->configuration.team_index != NONE)
			{
				player_composite_score = statborg->get_team_stat(player->configuration.team_index, _statborg_entry_round_score);
			}
		}
		else
		{
			player_composite_score = statborg->get_player_stat(player_index, _statborg_entry_round_score);
		}
	}

	return player_composite_score;
}
