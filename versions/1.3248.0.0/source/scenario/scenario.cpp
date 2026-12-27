#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/materials.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_main.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_load_parameters.h"
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_access.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\scenario\\scenario.cpp"

enum
{
	k_maximum_ensure_point_retries = 150,

	k_map_id_beavercreek = 100,
	k_map_id_dune = 1200
};

/* ---------- prototypes */

static void scenario_invalidate_internal(void);
static void scenario_invalidate_structure_bsp_internal(void);
bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);
void scenario_tags_fixup(void);

/* ---------- globals */

long global_scenario_index = NONE;
#ifdef DEBUG
e_scenario_type global_scenario_type = _scenario_type_invalid;
#endif
short global_structure_bsp_index = NONE;

scenario *global_scenario;
s_game_globals *global_game_globals;
structure_bsp *global_structure_bsp;
structure_lightmap *global_structure_lightmap;
collision_bsp *global_collision_bsp;
bsp3d *global_bsp3d;

/* ---------- code */

char const *scenario_get_name(void)
{
	return tag_name_strip_path(scenario_get_path());
}

char const *scenario_get_path(void)
{
	char const *result;

	if (global_scenario_index != NONE)
	{
		result = tag_get_name(global_scenario_index);
	}
	else
	{
		result = "";
	}

	return result;
}

char const *scenario_get_structure_bsp_name(short structure_bsp_index)
{
	return tag_name_strip_path(scenario_get_structure_bsp_path(structure_bsp_index));
}

char const *scenario_get_structure_bsp_path(short structure_bsp_index);

/* The tools load no custom map: their scenario_tags_load_custom always fails. The names of the two are ours. */
bool scenario_load_custom(wchar_t const *path, long attempt, bool *done)
{
	bool success = false;

	success = scenario_tags_load_custom(path, attempt, done);

	if (*done)
	{
		if (success)
		{
			scenario_tags_fixup();
		}
		else
		{
			error(_error_log, "failed to load custom scenario '%S'", path);
			tag_load_missing_tags_report();
		}
	}

	return success;
}

bool scenario_load_attempt(char const *name, long attempt, bool *done)
{
	bool success = false;

	success = scenario_tags_load(name, attempt, done);

	if (*done)
	{
		if (success)
		{
			scenario_tags_fixup();
		}
		else
		{
			error(_error_log, "failed to load scenario '%s'", name);
			tag_load_missing_tags_report();
		}
	}

	return success;
}

bool scenario_load(char const *name)
{
	bool done = false;
	bool success = false;

	for (long attempt = 0; !done; attempt++)
	{
		success = scenario_load_attempt(name, attempt, &done);
	}

	return success;
}

void scenario_unload(void)
{
	scenario_tags_unload();
	scenario_invalidate_internal();
}

static void scenario_invalidate_internal(void)
{
	global_scenario_index = NONE;
	global_scenario = NULL;
	global_game_globals = NULL;
	scenario_invalidate_structure_bsp_internal();
}

static void scenario_invalidate_structure_bsp_internal(void)
{
	global_structure_bsp_index = NONE;
	global_structure_bsp = NULL;
	global_structure_lightmap = NULL;
	global_collision_bsp = NULL;
	global_bsp3d = NULL;
}

#ifdef DEBUG

scenario *global_scenario_get(void)
{
	match_assert(THIS_FILE, 351, global_scenario);

	return global_scenario;
}

structure_bsp *global_structure_bsp_get(void)
{
	match_assert(THIS_FILE, 365, global_structure_bsp);

	return global_structure_bsp;
}

collision_bsp *global_collision_bsp_get(void)
{
	match_assert(THIS_FILE, 379, global_collision_bsp);

	return global_collision_bsp;
}

bsp3d *global_bsp3d_get(void)
{
	match_assert(THIS_FILE, 387, global_bsp3d);

	return global_bsp3d;
}

s_game_globals *scenario_get_game_globals(void)
{
	match_assert(THIS_FILE, 395, global_game_globals);

	return global_game_globals;
}

s_game_globals *scenario_try_and_get_game_globals(void)
{
	s_game_globals *game_globals = NULL;

	if (global_game_globals)
	{
		game_globals = scenario_get_game_globals();
	}

	return game_globals;
}
#endif

void scenario_location_clear(location *location)
{
	location->leaf_index = NONE;
	location->cluster_index = NONE;
	location->structure_bsp_index = global_structure_bsp_index;
}

bool scenario_location_valid(location *location)
{
	bool valid = false;

	if (global_structure_bsp_index != NONE && location->structure_bsp_index == global_structure_bsp_index)
	{
		if (location->leaf_index != NONE)
		{
			if (IN_RANGE(location->leaf_index, 0, global_collision_bsp->leaves.count - 1) &&
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 447, global_structure_bsp_get())->leaves, location->leaf_index, structure_leaf)->cluster_index == location->cluster_index)
			{
				valid = true;
			}
		}
		else if (location->cluster_index == NONE || IN_RANGE(location->cluster_index, 0, global_structure_bsp->clusters.count - 1))
		{
			valid = true;
		}
	}

	return valid;
}

void scenario_location_from_leaf(location *location, long leaf_index)
{
	match_assert(THIS_FILE, 469, leaf_index==NONE || _tmpl_IN_RANGE<long>(leaf_index, 0, global_structure_bsp_get()->leaves.count-1));

	location->leaf_index = leaf_index;
	location->cluster_index = (short)scenario_cluster_index_from_leaf_index(leaf_index);
	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_cluster(location *location, long cluster_index)
{
	match_assert(THIS_FILE, 482, cluster_index==NONE || _tmpl_IN_RANGE<long>(cluster_index, 0, global_structure_bsp_get()->clusters.count-1));

	location->leaf_index = NONE;
	location->cluster_index = (short)cluster_index;
	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_point(location *location, real_point3d const *point)
{
	if (global_structure_bsp_index == NONE)
	{
		location->leaf_index = NONE;
		location->cluster_index = NONE;
	}
	else
	{
		location->leaf_index = scenario_leaf_index_from_point(point);
		location->cluster_index = (short)scenario_cluster_index_from_leaf_index(location->leaf_index);
	}

	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_line(struct location *location, struct location const *start_location, real_point3d const *start_point, real_point3d const *end_point)
{
	scenario_location_from_point(location, end_point);
}

bool scenario_illumination_at_point(real_point3d const *point, real_vector3d *surface_normal, real_vector3d *radiosity_vector, real_rgb_color *radiosity_color, real_rgb_color *diffuse_color)
{
	bool success = false;

	if (true)
	{
		if (surface_normal)
		{
			*surface_normal = *global_up3d;
		}

		if (radiosity_vector)
		{
			*radiosity_vector = *global_left3d;
		}

		if (radiosity_color)
		{
			*radiosity_color = *global_real_rgb_white;
		}

		if (diffuse_color)
		{
			*diffuse_color = *global_real_rgb_white;
		}

		success = true;
	}

	return success;
}

bool scenario_ensure_point_within_world(real_point3d *point)
{
	short retries = 0;

	while (scenario_leaf_index_from_point(point) == NONE && retries++ < k_maximum_ensure_point_retries)
	{
		point->z += 0.05f;
	}

	return retries == 0;
}

long scenario_leaf_index_from_point(real_point3d const *point)
{
	return bsp3d_test_point(global_bsp3d_get(), 0, point);
}

long scenario_cluster_index_from_leaf_index(long leaf_index)
{
	long cluster_index;

	if (leaf_index != NONE)
	{
		cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 596, global_structure_bsp_get())->leaves, leaf_index, structure_leaf)->cluster_index;
	}
	else
	{
		cluster_index = NONE;
	}

	return cluster_index;
}

long scenario_get_sky_definition_index(short sky_index)
{
	struct scenario const *scenario = global_scenario_get();
	long sky_definition_index = NONE;

	if (sky_index >= 0 && sky_index < scenario->sky_references.count)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 592, scenario)->sky_references, sky_index, tag_reference);

		sky_definition_index = reference->index;
	}

	return sky_definition_index;
}

s_sky_definition *scenario_get_sky_definition(short sky_index, long *out_sky_definition_index)
{
	long sky_definition_index = scenario_get_sky_definition_index(sky_index);
	s_sky_definition *definition = NULL;

	if (sky_definition_index != NONE)
	{
		definition = (s_sky_definition *)tag_get(SKY_DEFINITION_TAG, sky_definition_index);
	}

	if (out_sky_definition_index)
	{
		*out_sky_definition_index = sky_definition_index;
	}

	return definition;
}

bool scenario_test_pvs(short cluster_index0, short cluster_index1)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);

	match_assert(THIS_FILE, 642, cluster_index1>=0 && cluster_index1<structure_bsp->clusters.count);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 644, pvs0), cluster_index1);
}

bool scenario_test_pas(short cluster_index0, short cluster_index1)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);
	unsigned long const *pvs1 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index1);

	match_assert(THIS_FILE, 655, pvs0 && pvs1);

	return bit_vector_and(structure_bsp->clusters.count, pvs0, pvs1, NULL);
}

bool scenario_location_potentially_visible_local(location const *location)
{
	match_assert(THIS_FILE, 662, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 664, game_get_cluster_pvs_local()), location->cluster_index);
}

bool scenario_location_potentially_visible(location const *location)
{
	match_assert(THIS_FILE, 670, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 672, game_get_cluster_pvs()), location->cluster_index);
}

short scenario_object_name_index_from_string(scenario *scenario, char const *name)
{
	for (short object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 668, scenario)->object_names, object_name_index, scenario_object_name);

		if (strcmp_debug(object_name->name, name) == 0)
		{
			return object_name_index;
		}
	}

	return NONE;
}

real scenario_location_water_depth(location const *location, real_point3d const *position)
{
	real result = k_real_min;

	return result;
}

bool scenario_switch_initial_structure_bsp(short structure_bsp_index)
{
	bool result = false;

	match_assert(THIS_FILE, 758, global_scenario_index!=NONE);
	match_assert(THIS_FILE, 759, global_scenario);
	match_assert(THIS_FILE, 764, global_structure_bsp_index==NONE || global_structure_bsp_index==structure_bsp_index);

	if (scenario_switch_structure_bsp_internal(structure_bsp_index, true))
	{
		result = true;
	}
	else
	{
		error(_error_log, "### ERROR unable to load initial structure bsp (maybe scenario has none?)");
	}

	return result;
}

bool scenario_trigger_volume_get_matrix(long trigger_volume_index, real_matrix4x3 *matrix)
{
	bool success = false;
	scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 985, global_scenario_get())->trigger_volumes, trigger_volume_index, scenario_trigger_volume);

	match_assert(THIS_FILE, 987, matrix);
	match_assert(THIS_FILE, 988, volume);

	if (volume->object_name_index != NONE)
	{
		long object_index = object_index_from_name_index(volume->object_name_index);

		if (object_index != NONE)
		{
			object_datum *object = object_get(object_index);
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			long node_index = model_find_node(definition->object.model.index, volume->node_name);

			if (node_index != NONE)
			{
				matrix4x3_from_point_and_vectors(matrix, &volume->position, &volume->forward, &volume->up);
				matrix4x3_multiply(object_get_node_matrix(object_index, (short)node_index), matrix, matrix);
				success = true;
			}
		}
	}
	else
	{
		matrix4x3_from_point_and_vectors(matrix, &volume->position, &volume->forward, &volume->up);
		success = true;
	}

	return success;
}

long scenario_trigger_volume_return_objects(long trigger_volume_index)
{
	return scenario_trigger_volume_return_objects_by_type(trigger_volume_index, NONE);
}

long scenario_trigger_volume_return_objects_by_type(long trigger_volume_index, long type_mask);

void scenario_player_get_position_and_facing(scenario_player const *player, real_point3d *position, real *facing)
{
	match_assert(THIS_FILE, 1135, player);

	if (position)
	{
		*position = player->position;
	}

	if (facing)
	{
		*facing = player->facing;
	}
}

void scenario_netpoint_get_position_and_facing(long netpoint_index, real_point3d *position, real *facing)
{
	scenario *scenario = global_scenario_get();
	scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1149, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

	if (position)
	{
		*position = match_assert_return(THIS_FILE, 1151, netpoint)->position;
	}

	if (facing)
	{
		*facing = match_assert_return(THIS_FILE, 1152, netpoint)->facing;
	}
}

/* Moves the exits of two teleporters that stand in a wall. The names of the function and of its two maps' constants are ours. */

/* Nobody calls these in the game; the names are ours. */
