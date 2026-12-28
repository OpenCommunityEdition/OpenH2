/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: validate the loaded zone data before changing multiplayer spawn settings. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/havok.h"
#include "physics/havok_constants.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/biped_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_engine_spawning.cpp"

/* ---------- types */

class hkShape;

/* ---------- prototypes */

real get_spawn_zone_weight(real_point3d const *point, real_point3d const *spawn_zone_point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name);
static real rate_starting_location(long player_index, real_point3d const *point, s_spawn_influencer_proxy_collection *collection);
static void game_engine_render_spawn_zone(real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, char const *name);
static void build_scenario_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
static void get_static_spawn_zone_heights(s_static_spawn_zone const *spawn_zone, real *upper_height, real *lower_height);
static void build_dynamic_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
static void build_object_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
static void build_player_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
void game_engine_add_spawn_influencer_proxy(s_spawn_influencer_proxy_collection *collection, real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name);

/* ---------- globals */

string_id k_dynamic_spawn_zone_names[k_number_of_dynamic_spawn_zones] =
{
	_string_id_enemy,
	_string_id_friend,
	_string_id_enemy_vehicle,
	_string_id_friendly_vehicle,
	_string_id_empty_vehicle,
	_string_id_oddball_inclusion,
	_string_id_oddball_exclusion,
	_string_id_hill_inclusion,
	_string_id_hill_exclusion,
	_string_id_last_race_flag,
	_string_id_dead_ally,
	_string_id_controlled_territory
};

s_spawn_zone_globals spawn_zone_globals;
bool debug_spawn_zones;
wchar_t debug_spawn_player_name[32];
bool debug_spawn_player_initial;

/* ---------- code */

void game_engine_build_spawn_zone_globals(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
#ifdef OPENH2_NATIVE
	/* port: the initial zone values come from the first runtime record. */
	if ((unsigned long)multiplayer_globals % alignof(s_multiplayer_globals_definition) ||
		global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(game_globals->multiplayer_globals.index)].size < (long)sizeof(*multiplayer_globals) ||
		!multiplayer_globals->runtime.count ||
		!cache_file_tag_block_valid<s_multiplayer_runtime_globals_definition>(multiplayer_globals->runtime))
		throw std::runtime_error("invalid multiplayer runtime data");
#endif
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
	scenario *scenario = global_scenario_get();
	long dynamic_spawn_zone_index;

#ifdef OPENH2_NATIVE
	/* port: check every override before applying any heights, radii or weights. */
	if (!scenario || !cache_file_tag_block_valid<s_scenario_spawn_data>(scenario->spawn_data))
		throw std::runtime_error("invalid scenario spawn data");
	if (scenario->spawn_data.count)
	{
		s_scenario_spawn_data const *spawn_data = TAG_BLOCK_GET_ELEMENT(&scenario->spawn_data, 0, s_scenario_spawn_data);
		tag_block const &overloads = spawn_data->dynamic_spawn_overloads;
		if (!cache_file_tag_block_valid<s_dynamic_spawn_zone_overload>(overloads))
			throw std::runtime_error("invalid dynamic spawn zones");
		for (long index = 0; index < overloads.count; index++)
		{
			short type = TAG_BLOCK_GET_ELEMENT(&overloads, index, s_dynamic_spawn_zone_overload)->dynamic_zone_type;
			if (type < 0 || type >= k_number_of_dynamic_spawn_zones)
				throw std::runtime_error("invalid dynamic spawn zone type");
		}
	}
#endif
	spawn_zone_globals.dynamic_spawn_zone_names = k_dynamic_spawn_zone_names;
	spawn_zone_globals.lower_height = runtime_data->dynamic_spawn_lower_height;
	spawn_zone_globals.upper_height = runtime_data->dynamic_spawn_upper_height;

	for (dynamic_spawn_zone_index = 0; dynamic_spawn_zone_index < k_number_of_dynamic_spawn_zones; dynamic_spawn_zone_index++)
	{
		spawn_zone_globals.dynamic_spawn_zones[dynamic_spawn_zone_index].inner_radius = runtime_data->dynamic_spawn_zones[dynamic_spawn_zone_index].inner_radius;
		spawn_zone_globals.dynamic_spawn_zones[dynamic_spawn_zone_index].outer_radius = runtime_data->dynamic_spawn_zones[dynamic_spawn_zone_index].outer_radius;
		spawn_zone_globals.dynamic_spawn_zones[dynamic_spawn_zone_index].weight = runtime_data->dynamic_spawn_zones[dynamic_spawn_zone_index].weight;
	}

	if (scenario->spawn_data.count > 0)
	{
		s_scenario_spawn_data *spawn_data = TAG_BLOCK_GET_ELEMENT(&scenario->spawn_data, 0, s_scenario_spawn_data);

		if (spawn_data->dynamic_spawn_lower_height != 0.0f)
		{
			spawn_zone_globals.lower_height = spawn_data->dynamic_spawn_lower_height;
		}

		if (spawn_data->dynamic_spawn_upper_height != 0.0f)
		{
			spawn_zone_globals.upper_height = spawn_data->dynamic_spawn_upper_height;
		}

		for (long overload_index = 0; overload_index < spawn_data->dynamic_spawn_overloads.count; overload_index++)
		{
			s_dynamic_spawn_zone_overload *overload = TAG_BLOCK_GET_ELEMENT(&spawn_data->dynamic_spawn_overloads, overload_index, s_dynamic_spawn_zone_overload);

			spawn_zone_globals.dynamic_spawn_zones[overload->dynamic_zone_type].inner_radius = overload->inner_radius;
			spawn_zone_globals.dynamic_spawn_zones[overload->dynamic_zone_type].outer_radius = overload->outer_radius;
			spawn_zone_globals.dynamic_spawn_zones[overload->dynamic_zone_type].weight = overload->weight;
		}
	}
}

void build_dynamic_spawn_zone(real_point3d const *point, long dynamic_spawn_zone_index, s_spawn_influencer_proxy_collection *collection)
{
	match_assert(THIS_FILE, 558, dynamic_spawn_zone_index>=0 && dynamic_spawn_zone_index<k_number_of_dynamic_spawn_zones);

	s_spawn_zone *spawn_zone = &spawn_zone_globals.dynamic_spawn_zones[dynamic_spawn_zone_index];

	game_engine_add_spawn_influencer_proxy(collection, point, spawn_zone->inner_radius, spawn_zone->outer_radius,
		spawn_zone_globals.upper_height, spawn_zone_globals.lower_height, spawn_zone->weight,
		spawn_zone_globals.dynamic_spawn_zone_names[dynamic_spawn_zone_index]);
}

real get_spawn_zone_weight(real_point3d const *point, real_point3d const *spawn_zone_point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name)
{
	real value = 0.0f;
	real_vector3d center_to_spawn;

	vector_from_points3d(spawn_zone_point, point, &center_to_spawn);
	real distance_squared = magnitude_squared2d((real_vector2d *)&center_to_spawn);

	if (outer_radius * outer_radius > distance_squared && upper_height >= center_to_spawn.k && center_to_spawn.k >= -lower_height)
	{
		if (inner_radius * inner_radius > distance_squared || inner_radius >= outer_radius)
		{
			value = weight;
		}
		else
		{
			real distance = sqrt(distance_squared);
			real fraction = 1.0f - (distance - inner_radius) / (outer_radius - inner_radius);

			value = fraction * weight;
		}
	}

	if (debug_spawn_zones)
	{
		game_engine_render_spawn_zone(spawn_zone_point, inner_radius, outer_radius, upper_height, lower_height, weight, string_id_get_string_const(name));
	}

	return value;
}

real game_engine_rate_starting_location(long player_index, scenario_player *starting_location, bool use_seed, unsigned long *seed, s_spawn_influencer_proxy_collection *collection)
{
	real rating = 0.0f;
	real_point3d position;

	scenario_player_get_position_and_facing(starting_location, &position, NULL);
	rating = rate_starting_location(player_index, &position, collection);

	if (current_game_engine())
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
		s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&runtime_data->multiplayer_constants, 0, s_multiplayer_constants);

		if (use_seed)
		{
			rating += _real_random_range(seed, NULL, THIS_FILE, 635, 0.0f, constants->spawn_random_max);
		}
		else
		{
			rating += _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 639, 0.0f, constants->spawn_random_max);
		}
	}

	return rating;
}

static real rate_starting_location(long player_index, real_point3d const *point, s_spawn_influencer_proxy_collection *collection)
{
	real rating = 0.0f;

	if (current_game_engine())
	{
		for (long proxy_index = 0; proxy_index < collection->count; proxy_index++)
		{
			s_spawn_influencer_proxy *proxy = &collection->proxies[proxy_index];

			rating += get_spawn_zone_weight(point, &proxy->position, proxy->inner_radius, proxy->outer_radius, proxy->upper_height, proxy->lower_height, proxy->weight, proxy->name);
		}
	}

	return rating;
}

bool game_engine_validate_starting_location(long player_index, long biped_definition_index, scenario_player *starting_location)
{
	bool valid = true;

	if (biped_definition_index != NONE)
	{
		real const k_floor_fudge = 0.0701f;
		biped_definition *biped_definition = (::biped_definition *)tag_get(BIPED_DEFINITION_TAG, biped_definition_index);
		real_matrix4x3 transform;

		matrix4x3_identity(&transform);
		scenario_player_get_position_and_facing(starting_location, &transform.position, NULL);
		transform.position.z += k_floor_fudge;

		hkShape const *shape = character_physics_definition_get_shape(&biped_definition->biped.physics, s_character_physics_definition::_shape_type_standing);

		if (havok_world_shape_collides(shape, NONE, &transform, _havok_group_bipeds))
		{
			valid = false;
		}
	}

	return valid;
}

static void game_engine_render_spawn_zone(real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, char const *name)
{
	long const k_segment_count = 14;
	real blend_factor = ((10.0f + PIN(weight, -10.0f, 10.0f)) / 20.0f);
	real_argb_color color;
	char string[1024];
	real_point3d last_points[4];
	long sector_index;

	color.alpha = 1.0f;
	color.red = 1.0f - blend_factor;
	color.green = blend_factor;
	color.blue = 0.0f;

	if (name)
	{
		csnzprintf(string, sizeof(string), "%s: %.2f", name, weight);
	}
	else
	{
		csnzprintf(string, sizeof(string), "%.2f", weight);
	}

	render_debug_string_at_point(point, string, &color);

	for (sector_index = 0; sector_index <= k_segment_count; sector_index++)
	{
		real theta = (real)sector_index * (2.0f * _pi) / k_segment_count;
		real sine_theta = sine(theta);
		real cosine_theta = cosine(theta);
		real_point3d current_points[4];

		current_points[0] = *point;
		point_from_line3d(&current_points[0], global_up3d, upper_height, &current_points[0]);
		point_from_line3d(&current_points[0], global_forward3d, sine_theta * inner_radius, &current_points[0]);
		point_from_line3d(&current_points[0], global_right3d, cosine_theta * inner_radius, &current_points[0]);

		current_points[1] = *point;
		point_from_line3d(&current_points[1], global_up3d, upper_height, &current_points[1]);
		point_from_line3d(&current_points[1], global_forward3d, sine_theta * outer_radius, &current_points[1]);
		point_from_line3d(&current_points[1], global_right3d, cosine_theta * outer_radius, &current_points[1]);

		current_points[2] = *point;
		point_from_line3d(&current_points[2], global_up3d, -lower_height, &current_points[2]);
		point_from_line3d(&current_points[2], global_forward3d, sine_theta * inner_radius, &current_points[2]);
		point_from_line3d(&current_points[2], global_right3d, cosine_theta * inner_radius, &current_points[2]);

		current_points[3] = *point;
		point_from_line3d(&current_points[3], global_up3d, -lower_height, &current_points[3]);
		point_from_line3d(&current_points[3], global_forward3d, sine_theta * outer_radius, &current_points[3]);
		point_from_line3d(&current_points[3], global_right3d, cosine_theta * outer_radius, &current_points[3]);

		if (sector_index > 0)
		{
			render_debug_line(true, &current_points[0], &last_points[0], &color);
			render_debug_line(true, &current_points[1], &last_points[1], &color);
			render_debug_line(true, &current_points[2], &last_points[2], &color);
			render_debug_line(true, &current_points[3], &last_points[3], &color);
			render_debug_line(true, &current_points[0], &current_points[2], &color);
			render_debug_line(true, &current_points[1], &current_points[3], &color);
		}

		csmemcpy(last_points, current_points, sizeof(current_points));
	}
}

void game_engine_render_spawn_points(void)
{
	scenario *scenario = global_scenario_get();
	short starting_location_index;
	long player_index = NONE;

	if (debug_spawn_player_name[0])
	{
		c_player_in_game_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			if (ustricmp(player_iterator.get_datum()->configuration.name, debug_spawn_player_name) == 0)
			{
				player_index = player_iterator.get_index();
				break;
			}
		}
	}

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		bool old_initial = TEST_BIT(player->flags, _player_initial_spawn_bit);
		s_spawn_influencer_proxy_collection proxy_collection;

		SET_BIT(player->flags, _player_initial_spawn_bit, debug_spawn_player_initial);

		game_engine_populate_spawn_influencer_proxy_collection(player_index, &proxy_collection);
		long best_starting_location_index = find_best_starting_location_index(player_index, NONE, false, true);

		for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
		{
			scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, scenario_player);
			real_point3d position;

			scenario_player_get_position_and_facing(starting_location, &position, NULL);

			if (starting_location_index == 0)
			{
				debug_spawn_zones = true;
			}

			real weight = rate_starting_location(player_index, &position, &proxy_collection);

			if (starting_location_index == 0)
			{
				debug_spawn_zones = false;
			}

			if (starting_location_index == best_starting_location_index)
			{
				render_debug_sphere(true, &position, 0.5f, global_real_argb_yellow);
			}

			real_argb_color color;
			{
				real interpolation = (10.0f + PIN(weight, -10.0f, 10.0f)) / 20.0f;

				color.alpha = 1.0f;
				color.red = 1.0f - interpolation;
				color.green = interpolation;
				color.blue = 0.0f;
			}

			char buffer[1024];

			if (distance3d(&position, &render.camera.position) < 10.0f)
			{
				csnzprintf(buffer, sizeof(buffer), "%.2f", weight);
				render_debug_string_at_point(&position, buffer, &color);
			}

			real_point3d corners[4];
			long corner_index;

			for (corner_index = 0; corner_index < 4; corner_index++)
			{
				real forward_distance = (corner_index & 2) ? 0.2f : -0.2f;
				real right_distance = ((corner_index - 1) & 2) ? 0.2f : -0.2f;

				corners[corner_index] = position;
				point_from_line3d(&corners[corner_index], global_up3d, 0.1f, &corners[corner_index]);
				point_from_line3d(&corners[corner_index], global_forward3d, forward_distance, &corners[corner_index]);
				point_from_line3d(&corners[corner_index], global_right3d, right_distance, &corners[corner_index]);
			}

			render_debug_line(true, &corners[0], &corners[1], &color);
			render_debug_line(true, &corners[1], &corners[2], &color);
			render_debug_line(true, &corners[2], &corners[3], &color);
			render_debug_line(true, &corners[3], &corners[0], &color);

			{
				s_game_globals *game_globals = scenario_get_game_globals();
				s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
				s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
				long biped_definition_index = runtime_data->default_biped.index;

				if (!game_engine_validate_starting_location(player_index, biped_definition_index, starting_location))
				{
					render_debug_sphere(true, &position, 0.2f, global_real_argb_red);
					render_debug_string_at_point(&position, "    <-- BLOCKED", global_real_argb_red);
				}
			}
		}

		SET_BIT(player->flags, _player_initial_spawn_bit, old_initial);
	}
}

void game_engine_debug_spawning(char const *player_name, bool initial)
{
	if (player_name)
	{
		ascii_string_to_wchar_string(player_name, debug_spawn_player_name, NUMBEROF(debug_spawn_player_name));
	}

	debug_spawn_player_initial = initial;
}

void game_engine_populate_spawn_influencer_proxy_collection(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	match_assert(THIS_FILE, 894, collection);

	collection->count = 0;

	if (game_engine_running())
	{
		build_scenario_spawn_zones(player_index, collection);
		build_dynamic_spawn_zones(player_index, collection);
	}
}

static void build_scenario_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	player_datum *player = player_get(player_index);
	scenario *scenario = global_scenario_get();

	if (scenario->spawn_data.count > 0)
	{
		s_scenario_spawn_data *spawn_data = TAG_BLOCK_GET_ELEMENT(&scenario->spawn_data, 0, s_scenario_spawn_data);
		tag_block *spawn_zone_block = NULL;
		long spawn_zone_index;

		if (TEST_BIT(player->flags, _player_initial_spawn_bit))
		{
			spawn_zone_block = &spawn_data->scenario_initial_spawn_zones;
		}
		else
		{
			spawn_zone_block = &spawn_data->scenario_respawn_zones;
		}

		for (spawn_zone_index = 0; spawn_zone_index < spawn_zone_block->count; spawn_zone_index++)
		{
			s_static_spawn_zone *spawn_zone = TAG_BLOCK_GET_ELEMENT(spawn_zone_block, spawn_zone_index, s_static_spawn_zone);
			bool valid = true;

			if (game_engine_has_teams() && player->configuration.team_index != NONE)
			{
				bool team_valid = false;

				for (long team_designator = 0; team_designator < k_multiplayer_team_designator_count; team_designator++)
				{
					if (game_engine_team_designator_is_valid(team_designator) && (FLAG(team_designator) & spawn_zone->data.relevant_team_designators))
					{
						if (game_engine_team_designator_to_team_index(team_designator) == player->configuration.team_index)
						{
							team_valid = true;
						}
					}
				}

				if (!team_valid)
				{
					valid = false;
				}
			}

			if (valid && spawn_zone->data.relevant_games)
			{
				switch (game_engine_globals->game_engine_index)
				{
				case _game_engine_type_slayer:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_slayer_bit);
					break;
				case _game_engine_type_ctf:
				case _game_engine_type_assault:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_ctf_bit);
					break;
				case _game_engine_type_oddball:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_oddball_bit);
					break;
				case _game_engine_type_king:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_king_bit);
					break;
				case _game_engine_type_juggernaut:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_juggernaut_bit);
					break;
				case _game_engine_type_territories:
					valid &= TEST_BIT(spawn_zone->data.relevant_games, _static_spawn_zone_territories_bit);
					break;
				default:
					match_unreachable(THIS_FILE, 287);
					break;
				}
			}

			if (valid)
			{
				valid = current_game_engine()->static_spawn_zone_is_valid_for_player(player_index, spawn_zone);
			}

			if (valid)
			{
				real upper_height;
				real lower_height;

				get_static_spawn_zone_heights(spawn_zone, &upper_height, &lower_height);
				game_engine_add_spawn_influencer_proxy(collection, &spawn_zone->position, spawn_zone->inner_radius, spawn_zone->outer_radius,
					upper_height, lower_height, spawn_zone->weight, spawn_zone->data.name);
			}
		}
	}
}

static void get_static_spawn_zone_heights(s_static_spawn_zone const *spawn_zone, real *upper_height, real *lower_height)
{
	if (spawn_zone->lower_height == 0.0f)
	{
		scenario *scenario = global_scenario_get();
		s_game_globals *game_globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

		if (scenario->spawn_data.count > 0)
		{
			s_scenario_spawn_data *spawn_data = TAG_BLOCK_GET_ELEMENT(&scenario->spawn_data, 0, s_scenario_spawn_data);

			if (spawn_data->dynamic_spawn_lower_height == 0.0f)
			{
				*lower_height = fabs(runtime_data->dynamic_spawn_lower_height);
			}
			else
			{
				*lower_height = fabs(spawn_data->dynamic_spawn_lower_height);
			}
		}
		else
		{
			*lower_height = fabs(runtime_data->dynamic_spawn_lower_height);
		}
	}
	else
	{
		*lower_height = fabs(spawn_zone->lower_height);
	}

	if (spawn_zone->upper_height == 0.0f)
	{
		scenario *scenario = global_scenario_get();
		s_game_globals *game_globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

		if (scenario->spawn_data.count > 0)
		{
			s_scenario_spawn_data *spawn_data = TAG_BLOCK_GET_ELEMENT(&scenario->spawn_data, 0, s_scenario_spawn_data);

			if (spawn_data->dynamic_spawn_upper_height == 0.0f)
			{
				*upper_height = fabs(runtime_data->dynamic_spawn_upper_height);
			}
			else
			{
				*upper_height = fabs(spawn_data->dynamic_spawn_upper_height);
			}
		}
		else
		{
			*upper_height = fabs(runtime_data->dynamic_spawn_upper_height);
		}
	}
	else
	{
		*upper_height = fabs(spawn_zone->upper_height);
	}
}

static void build_dynamic_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	build_object_spawn_zones(player_index, collection);
	build_player_spawn_zones(player_index, collection);
	current_game_engine()->build_starting_location_influencers(player_index, collection);
}

static void build_object_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *spawn_constants = TAG_BLOCK_GET_ELEMENT(&runtime_data->multiplayer_constants, 0, s_multiplayer_constants);
	player_datum *player = player_get(player_index);
	c_object_iterator<object_datum> object_iterator;

	object_iterator.begin(_object_mask_vehicle | _object_mask_projectile, 0);
	while (object_iterator.next())
	{
		object_datum *object = object_iterator.get_datum();

		if (FLAG(object->object.object_identifier.get_type()) & _object_mask_vehicle)
		{
			object_datum *vehicle = object;

			if (!vehicle->object.damage_flags.test(_object_dead_bit) && !vehicle->object.flags.test(_object_created_with_parent_bit))
			{
				bool empty = true;
				bool all_friendly = true;
				c_multi_unit_passenger_iterator passenger_iterator;

				passenger_iterator.begin(object_iterator.get_index());
				while (passenger_iterator.next())
				{
					unit_datum *unit = unit_get(passenger_iterator.m_passenger_unit_index);

					if (FLAG(unit->object.object_identifier.get_type()) & _object_mask_biped)
					{
						empty = false;

						if (unit->unit.player_index != NONE)
						{
							player_datum *passenger = player_get(unit->unit.player_index);

							if (passenger->configuration.team_index != player->configuration.team_index)
							{
								all_friendly = false;
							}
						}
					}
				}

				if (empty)
				{
					build_dynamic_spawn_zone(&vehicle->object.bounding_sphere_center, _dynamic_spawn_zone_empty_vehicle, collection);
				}
				else if (all_friendly)
				{
					build_dynamic_spawn_zone(&vehicle->object.bounding_sphere_center, _dynamic_spawn_zone_friend_vehicle, collection);
				}
				else
				{
					build_dynamic_spawn_zone(&vehicle->object.bounding_sphere_center, _dynamic_spawn_zone_enemy_vehicle, collection);
				}

				{
					real speed_squared = magnitude_squared3d(&vehicle->object.translational_velocity);

					if (speed_squared > SQR(spawn_constants->moving_vehicle_danger_minimum_speed))
					{
						real_point3d center;
						real radius = sqrt(speed_squared);

						radius = PIN(radius, 0.0f, spawn_constants->moving_vehicle_danger_radius);
						/* the parentheses around the time change the code */
						point_from_line3d(&vehicle->object.bounding_sphere_center, &vehicle->object.translational_velocity, (spawn_constants->moving_vehicle_danger_lead_time), &center);
						game_engine_add_spawn_influencer_proxy(collection, &center, radius, 1.2f * radius,
							spawn_zone_globals.upper_height, spawn_zone_globals.lower_height, spawn_constants->moving_vehicle_danger_weight, _string_id_moving_vehicle);
					}
				}
			}
		}
		else if (FLAG(object->object.object_identifier.get_type()) & _object_mask_projectile)
		{
			projectile_datum *projectile = (projectile_datum *)object;
			projectile_definition *definition = projectile_definition_get(projectile->definition_index);

			if (definition->projectile.arming_time > 0.0f && definition->projectile.danger_radius > 0.0f)
			{
				real_point3d center;
				real speed_squared = magnitude_squared3d(&projectile->object.translational_velocity);

				speed_squared = magnitude_squared3d(&projectile->object.translational_velocity);
				/* the parentheses around the time change the code */
				point_from_line3d(&projectile->object.bounding_sphere_center, &projectile->object.translational_velocity, (spawn_constants->grenade_danger_lead_time), &center);
				game_engine_add_spawn_influencer_proxy(collection, &center, spawn_constants->grenade_danger_inner_radius, spawn_constants->grenade_danger_outer_radius,
					spawn_zone_globals.upper_height, spawn_zone_globals.lower_height, spawn_constants->grenade_danger_weight, _string_id_projectile);
			}
		}
	}
}

static void build_player_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *other_player = player_iterator.get_datum();

		if (other_player->unit_index != NONE && player_iterator.get_index() != player_index)
		{
			unit_datum *unit = unit_get(other_player->unit_index);

			if (!unit->object.damage_flags.test(_object_dead_bit))
			{
				if (other_player->configuration.team_index == player->configuration.team_index)
				{
					build_dynamic_spawn_zone(&unit->object.bounding_sphere_center, _dynamic_spawn_zone_friend, collection);
				}
				else
				{
					build_dynamic_spawn_zone(&unit->object.bounding_sphere_center, _dynamic_spawn_zone_enemy, collection);
				}
			}
		}
		else if (!game_engine_has_teams() || !game_engine_team_is_enemy(player->configuration.team_index, other_player->configuration.team_index))
		{
			long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
			s_player_waypoint_data *waypoint = &game_engine_globals->player_waypoint_data[absolute_index];

			if (waypoint->last_living_location_valid && waypoint->total_time_to_respawn_in_ticks)
			{
				build_dynamic_spawn_zone(&waypoint->last_living_location, _dynamic_spawn_zone_dead_ally, collection);
			}
		}
	}
}

void game_engine_add_spawn_influencer_proxy(s_spawn_influencer_proxy_collection *collection, real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name)
{
	if (collection->count < k_maximum_spawn_influencer_proxies)
	{
		s_spawn_influencer_proxy *proxy = &collection->proxies[collection->count];

		collection->count++;
		proxy->position = *point;
		proxy->inner_radius = inner_radius;
		proxy->outer_radius = outer_radius;
		proxy->upper_height = upper_height;
		proxy->lower_height = lower_height;
		proxy->weight = weight;
		proxy->name = name;
	}
	else
	{
		static long warning_countdown = 0;

		if (--warning_countdown < 0)
		{
			error(_error_silent, "WARNING: game_engine_add_spawn_influencer_proxy ran out of influencer proxies!");
			warning_countdown = 100;
		}
	}
}
