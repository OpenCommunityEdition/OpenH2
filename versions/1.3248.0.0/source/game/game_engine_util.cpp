#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "achievements/achievement_manager.h"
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
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

#include <malloc.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_util.cpp"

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

/* ---------- prototypes */

extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);

long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write);

void notify_audience_member_of_event(long player_index, s_game_engine_event_data const *event_data);
s_multiplayer_event_response_definition *find_event_response(long player_index, s_game_engine_event_data const *event_data, long audience);
void player_submit_event_response(long player_index, s_game_engine_event_data const *event_data, s_multiplayer_event_response_definition *response_definition);

long remap_starting_weapon_index(long weapon_definition_index, char starting_weapon, long avoid_definition_index);

/* ---------- code */

__declspec(noinline) real distance_squared2d(real_point2d const *a, real_point2d const *b);

bool c_netgame_teleporter::blocked(long player_index)
{
	bool blocked = false;
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 140, player->unit_index!=NONE);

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

					match_vwarn(THIS_FILE, 186, unit->unit.player_index != player_index, "a player is blocking his own teleporter");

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

bool game_engine_variant_is_valid(s_game_variant const *variant)
{
	s_game_variant test_variant = *variant;

	return game_engine_variant_validate(&test_variant);
}

bool game_engine_variant_validate(s_game_variant *variant);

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

	match_assert(THIS_FILE, 1069, (long)(dest_ptr - buffer)<buffer_size);
}

void game_engine_get_team_name(long team_index, c_static_wchar_string<512> *name)
{
	s_game_globals *globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1579, multiplayer_globals)->universal, 0, s_multiplayer_universal_globals_definition);
	name->clear();
	match_assert(THIS_FILE, 1583, universal_data);

	if (universal_data->team_names.index != NONE)
	{
		string_id string = string_id_number(team_index == NONE ? k_multiplayer_team_count : team_index);

		string_list_get_normal_string(universal_data->team_names.index, string, name);
	}
}

/* the name is ours */

void notify_audience_member_of_event(long player_index, s_game_engine_event_data const *event_data)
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

long random_item(long item_collection_index, string_id *variant_name);

long game_engine_get_game_object_definition_index(long game_object_index)
{
	long index = NONE;

	if (game_engine_running())
	{
		s_game_globals *globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2269, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

		switch (game_object_index)
		{
		case _game_engine_game_object_ball:
			match_assert(THIS_FILE, 2274, runtime_data);
			index = runtime_data->ball.index;
			break;
		case _game_engine_game_object_flag:
			match_assert(THIS_FILE, 2279, runtime_data);
			index = runtime_data->flag.index;
			break;
		case _game_engine_game_object_bomb:
			match_assert(THIS_FILE, 2284, runtime_data);
			index = runtime_data->bomb.index;
			break;
		case _game_engine_game_object_juggernaut_powerup:
			match_assert(THIS_FILE, 2289, runtime_data);
			index = runtime_data->juggernaut_powerup.index;
			break;
		}

		match_vassert(THIS_FILE, 2294, index != NONE, "game_engine_get_game_object_definition_index: object not found!");
	}

	return index;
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

c_game_engine const *current_game_engine(void)
{
	match_assert(THIS_FILE, 2553, game_engine_globals->game_engine_index>=0 && game_engine_globals->game_engine_index<k_number_of_game_engine_types);

	return game_engines[game_engine_globals->game_engine_index];
}

s_game_variant const *current_game_variant(void)
{
	match_assert(THIS_FILE, 2561, game_options_get()!=NULL);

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

/* the name is ours */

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

void game_engine_get_player_name(long player_index, c_static_wchar_string<512> *text);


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

	if (match_assert_return(THIS_FILE, 81, multiplayer_globals)->runtime.count != 0)
	{
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
		s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 86, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

		hud_get_string(match_assert_return(THIS_FILE, 88, constants)->blocked_teleporter_string, &blocked_message);
	}

	hud_print_message_from_buffer(player->user_index, blocked_message.get_string());
#endif
}

long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write)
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
					match_assert(THIS_FILE, 2139, permutations);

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
					match_assert(THIS_FILE, 2154, permutations);

					object_definition_index = permutations->vehicle.index;
				}
			}
			break;
		}
	}

	return object_definition_index;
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
	event_data->damage_reporting_info = 0xFF;
	event_data->territory_index = NONE;
}
