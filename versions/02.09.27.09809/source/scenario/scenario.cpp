/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/materials.h"
#include "game/players.h"
#include "hs/object_lists.h"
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
#include "scenario/scenario_load_parameters.h"
#ifdef TAG_BUILD
#include "scenario/scenario_resource_definitions.h"
#endif
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\scenario\\scenario.cpp"

enum
{
	k_maximum_ensure_point_retries = 150
};

/* ---------- prototypes */

static void scenario_invalidate_internal(void);
static void scenario_invalidate_structure_bsp_internal(void);
static bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);
#ifdef TAG_BUILD
void scenario_tags_fixup(void);
static bool scenario_structure_bsp_move_lightmap_geometry(long structure_bsp_index, long structure_lightmap_index);
static void geometry_section_info_move(geometry_section_info *dest, geometry_section_info *src);
static void geometry_block_info_move(geometry_block_info *dest, geometry_block_info *src);
#else
static void scenario_tags_fixup(void);
#endif

/* ---------- globals */

long global_scenario_index = NONE;
#ifdef DEBUG
e_scenario_type global_scenario_type = _scenario_type_invalid;
#endif
#ifdef TAG_BUILD
static long g_scenario_globals_index = NONE;
#endif
short global_structure_bsp_index = NONE;

scenario *global_scenario;
s_game_globals *global_game_globals;
structure_bsp *global_structure_bsp;
structure_lightmap *global_structure_lightmap;
collision_bsp *global_collision_bsp;
bsp3d *global_bsp3d;

#ifdef TAG_BUILD
/* which player characters the scenario needs */
bool global_scenario_load_masterchief;
bool global_scenario_load_dervish;
bool global_scenario_load_multiplayer_characters;

/* the scenario gets this name when it is loaded, if it is not empty */
static char scenario_new_name[TAG_FILE_NAME_LENGTH + 1];

static bool global_scenario_quick_load;
#endif

/* ---------- code */

void scenario_initialize(void)
{
#ifdef TAG_BUILD
	scenario_resources_initialize();
#endif
}

void scenario_dispose(void)
{
}

void scenario_initialize_for_new_map(void)
{
	wind_initialize_for_new_map();
}

void scenario_dispose_from_old_map(void)
{
	wind_dispose_from_old_map();
}

void scenario_frame_update(real dt)
{
	wind_update();
}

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

char const *scenario_get_structure_bsp_path(short structure_bsp_index)
{
	char const *result;

	if (structure_bsp_index != NONE)
	{
#ifdef TAG_BUILD
		result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.name;
#else
		result = tag_get_name(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index);
#endif
	}
	else
	{
		result = "";
	}

	return result;
}

bool scenario_load(char const *name)
{
	bool success = false;

	if (scenario_tags_load(name))
	{
		scenario_tags_fixup();
		success = true;
	}
	else
	{
		error(_error_log, "failed to load scenario '%s'", name);
		tag_load_missing_tags_report();
	}

	return success;
}

void scenario_unload(void)
{
	scenario_tags_unload();
	scenario_invalidate_internal();
}

#ifdef TAG_BUILD
void scenario_unload_level_only(void)
{
	if (global_structure_bsp_index != NONE)
	{
		scenario_structure_bsp_unload(global_structure_bsp_index, TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference));
	}

	tag_unload(global_scenario_index);
	scenario_invalidate_internal();
}
#endif

static void scenario_invalidate_internal(void)
{
	global_scenario_index = NONE;
	global_scenario = NULL;
#ifdef TAG_BUILD
	g_scenario_globals_index = NONE;
#endif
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

#ifdef TAG_BUILD
void scenario_set_name_on_reload(char const *name)
{
	csstrnzcpy(scenario_new_name, name, sizeof(scenario_new_name));
}

bool global_scenario_quick_load_get(void)
{
	return global_scenario_quick_load;
}
#endif

#ifdef DEBUG
e_scenario_type global_scenario_type_get(void)
{
	match_assert(THIS_FILE, 260, global_scenario_type != _scenario_type_invalid);

	return global_scenario_type;
}

e_scenario_type global_scenario_type_try_and_get(void)
{
	return global_scenario_type;
}

scenario *global_scenario_get(void)
{
	match_assert(THIS_FILE, 278, global_scenario);

	return global_scenario;
}

scenario *global_scenario_try_and_get(void)
{
	return global_scenario;
}

structure_bsp *global_structure_bsp_get(void)
{
	match_assert(THIS_FILE, 292, global_structure_bsp);

	return global_structure_bsp;
}

structure_lightmap *global_structure_lightmap_get(void)
{
	return global_structure_lightmap;
}

collision_bsp *global_collision_bsp_get(void)
{
	match_assert(THIS_FILE, 306, global_collision_bsp);

	return global_collision_bsp;
}

bsp3d *global_bsp3d_get(void)
{
	match_assert(THIS_FILE, 314, global_bsp3d);

	return global_bsp3d;
}

s_game_globals *scenario_get_game_globals(void)
{
	match_assert(THIS_FILE, 322, global_game_globals);
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 325, g_scenario_globals_index!=NONE);

	tag_group_dependencies_register_tag_get(g_scenario_globals_index);
#endif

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

long global_structure_bsp_tag_index_get(void)
{
	return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index;
}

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
				TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, location->leaf_index, structure_leaf)->cluster_index == location->cluster_index)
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
	match_assert(THIS_FILE, 396, leaf_index==NONE || IN_RANGE(leaf_index, 0, global_structure_bsp_get()->leaves.count-1));

	location->leaf_index = leaf_index;
	location->cluster_index = (short)scenario_cluster_index_from_leaf_index(leaf_index);
	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_cluster(location *location, long cluster_index)
{
	match_assert(THIS_FILE, 409, cluster_index==NONE || IN_RANGE(cluster_index, 0, global_structure_bsp_get()->clusters.count-1));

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

bool scenario_location_deafening(location const *location)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, location->cluster_index, structure_cluster);
	bool deafening = false;

	if (cluster->background_sound_palette_index != NONE &&
		cluster->background_sound_palette_index < global_structure_bsp_get()->background_sound_palette.count)
	{
		structure_background_sound_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->background_sound_palette, cluster->background_sound_palette_index, structure_background_sound_palette_entry);

		if (entry->background_sound.index != NONE)
		{
			struct looping_sound_definition *looping_sound_definition = (struct looping_sound_definition *)tag_get(LOOPING_SOUND_DEFINITION_TAG, entry->background_sound.index);

			deafening = TEST_FLAG(looping_sound_definition->flags, _looping_sound_deafening_bit);
		}
	}

	return deafening;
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
		cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index, structure_leaf)->cluster_index;
	}
	else
	{
		cluster_index = NONE;
	}

	return cluster_index;
}

long scenario_get_sky_definition_index(short sky_index)
{
	scenario *scenario = global_scenario_get();
	long sky_definition_index = NONE;

	if (sky_index >= 0 && sky_index < scenario->sky_references.count)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->sky_references, sky_index, tag_reference);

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
	unsigned long const *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);

	match_assert(THIS_FILE, 567, cluster_index1>=0 && cluster_index1<structure_bsp->clusters.count);

	return BIT_VECTOR_TEST_FLAG(pvs0, cluster_index1);
}

bool scenario_test_pas(short cluster_index0, short cluster_index1)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);
	unsigned long const *pvs1 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index1);

	return bit_vector_and(structure_bsp->clusters.count, pvs0, pvs1, NULL);
}

bool scenario_location_potentially_visible_local(location const *location)
{
	match_assert(THIS_FILE, 586, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(game_get_cluster_pvs_local(), location->cluster_index);
}

bool scenario_location_potentially_visible(location const *location)
{
	match_assert(THIS_FILE, 594, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(game_get_cluster_pvs(), location->cluster_index);
}

short scenario_object_name_index_from_string(scenario *scenario, char const *name)
{
	for (short object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, object_name_index, scenario_object_name);

		if (strcmp_debug(object_name->name, name) == 0)
		{
			return object_name_index;
		}
	}

	return NONE;
}

bool scenario_location_underwater(location const *location, real_point3d const *position, c_global_material_type *optional_material_type)
{
	bool underwater = false;

	match_assert(THIS_FILE, 625, location!=NULL);
	match_assert(THIS_FILE, 626, position);

	if (location->cluster_index != NONE)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, location->cluster_index, structure_cluster);

		if (cluster->planar_fog_designator != NONE)
		{
			long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
			s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, fog_plane_index, s_structure_fog_plane);

			if (fog_plane->runtime_global_material_type.valid())
			{
				if (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag)
				{
					real distance = plane3d_distance_to_point(&fog_plane->plane, position);

					if (distance < 0.0f)
					{
						underwater = true;
					}
				}
				else
				{
					underwater = true;
				}
			}

			if (underwater)
			{
				if (optional_material_type)
				{
					*optional_material_type = fog_plane->runtime_global_material_type;
				}
			}
		}
	}

	return underwater;
}

real scenario_location_water_depth(location const *location, real_point3d const *position)
{
	real result = k_real_min;

	return result;
}

bool scenario_switch_initial_structure_bsp(short structure_bsp_index)
{
	bool result = false;

	match_assert(THIS_FILE, 728, global_scenario_index!=NONE);
	match_assert(THIS_FILE, 729, global_scenario);
	match_assert(THIS_FILE, 734, global_structure_bsp_index==NONE || global_structure_bsp_index==structure_bsp_index);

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

static bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp)
{
	short game_structure_bsp_index = game_get_active_structure_bsp_index();
	bool success = false;

	match_assert(THIS_FILE, 756, game_structure_bsp_index==NONE || (game_structure_bsp_index>=0 && game_structure_bsp_index<global_scenario->structure_bsp_references.count));
	match_assert(THIS_FILE, 757, global_structure_bsp_index==NONE || (global_structure_bsp_index>=0 && global_structure_bsp_index<global_scenario->structure_bsp_references.count));
	match_assert(THIS_FILE, 761, game_structure_bsp_index==NONE || (global_structure_bsp_index!=NONE && game_structure_bsp_index==global_structure_bsp_index));

	if (structure_bsp_index == NONE || (structure_bsp_index >= 0 && structure_bsp_index < global_scenario->structure_bsp_references.count))
	{
		if (global_structure_bsp_index == structure_bsp_index && game_structure_bsp_index == structure_bsp_index)
		{
			success = true;
		}
		else
		{
			match_assert(THIS_FILE, 773, global_scenario);

			game_prepare_to_switch_structure_bsp(structure_bsp_index);

			if (game_structure_bsp_index != NONE && game_structure_bsp_index != structure_bsp_index)
			{
				game_dispose_from_old_structure_bsp();
				game_structure_bsp_index = game_get_active_structure_bsp_index();

				match_assert(THIS_FILE, 785, game_structure_bsp_index==NONE);
			}

			if (global_structure_bsp_index != NONE && global_structure_bsp_index != structure_bsp_index)
			{
				if (unload_old_structure_bsp)
				{
					scenario_structure_bsp_unload(global_structure_bsp_index, TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference));
				}

				scenario_invalidate_structure_bsp_internal();
			}

			match_assert(THIS_FILE, 809, global_structure_bsp_index==NONE || global_structure_bsp_index==structure_bsp_index);
			match_assert(THIS_FILE, 807, game_structure_bsp_index==NONE || game_structure_bsp_index==structure_bsp_index);

			success = true;

			if (success && global_structure_bsp_index != structure_bsp_index)
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

				scenario_invalidate_structure_bsp_internal();
				global_structure_bsp_index = structure_bsp_index;

				if (scenario_structure_bsp_load(structure_bsp_index, reference))
				{
#ifndef TAG_BUILD
					structure_bsp_fixup(reference->structure_bsp.index);

#endif
					global_structure_lightmap = reference->structure_lightmap.index != NONE ? (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index) : NULL;
					global_structure_bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
					global_collision_bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp);
					global_bsp3d = &TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp)->bsp3d;
				}
				else
				{
#ifdef TAG_BUILD
					error(_error_log, "failed to load structure bsp #%d (%s)", structure_bsp_index, reference->structure_bsp.name);
					error(_error_log, "(your disk may be full or you may be out of memory)");
#else
					error(_error_log, "failed to load structure bsp #%d", structure_bsp_index);
					match_vassert(THIS_FILE, 843, false, "failed to load structure bsp");
#endif

					global_structure_bsp_index = NONE;
					success = false;
				}
			}

			if (success && game_structure_bsp_index != structure_bsp_index)
			{
				game_initialize_for_new_structure_bsp();
			}

			main_time_reset();
		}
	}
	else
	{
		error(_error_silent, "tried to load structure bsp #%d out of range [0, %d)", structure_bsp_index, global_scenario->structure_bsp_references.count);
	}

	match_assert(THIS_FILE, 864, success || structure_bsp_index!=NONE);

	return success;
}

bool scenario_prepare_structure_bsp(short structure_bsp_index)
{
	return scenario_switch_structure_bsp_internal(structure_bsp_index, false);
}

bool scenario_switch_structure_bsp(short structure_bsp_index)
{
	return scenario_switch_structure_bsp_internal(structure_bsp_index, true);
}

short scenario_get_structure_bsp_reference_index_by_name(scenario const *scenario, char const *structure_bsp_name, bool strip_path)
{
	short result_structure_bsp_index = NONE;

	for (short structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		char const *bsp_path = scenario_get_structure_bsp_path(structure_bsp_index);
		char const *scenario_structure_bsp_name = strip_path ? tag_name_strip_path(bsp_path) : bsp_path;

		if (strcmp_debug(scenario_structure_bsp_name, structure_bsp_name) == 0)
		{
			result_structure_bsp_index = structure_bsp_index;
			break;
		}
	}

	return result_structure_bsp_index;
}

bool scenario_trigger_volume_get_matrix(long trigger_volume_index, real_matrix4x3 *matrix)
{
	bool success = false;
	scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->trigger_volumes, trigger_volume_index, scenario_trigger_volume);

	match_assert(THIS_FILE, 923, matrix);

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

bool scenario_trigger_volume_test_point(long trigger_volume_index, real_point3d const *position)
{
	bool point_in_volume = false;
	real_matrix4x3 matrix;

	if (scenario_trigger_volume_get_matrix(trigger_volume_index, &matrix))
	{
		scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->trigger_volumes, trigger_volume_index, scenario_trigger_volume);
		real_point3d transformed_point;

		matrix4x3_inverse_transform_point(&matrix, position, &transformed_point);

		if (transformed_point.x > 0.0f &&
			transformed_point.y > 0.0f &&
			transformed_point.z > 0.0f &&
			transformed_point.x < volume->extents.i &&
			transformed_point.y < volume->extents.j &&
			transformed_point.z < volume->extents.k)
		{
			point_in_volume = true;
		}
	}

	return point_in_volume;
}

bool scenario_trigger_volume_test_object(long trigger_volume_index, long object_index)
{
	bool objeect_in_volume = false;

	if (object_index != NONE)
	{
		real_point3d const *object_center = &object_get(object_index)->object.bounding_sphere_center;

		if (scenario_trigger_volume_test_point(trigger_volume_index, object_center))
		{
			objeect_in_volume = true;
		}
	}

	return objeect_in_volume;
}

long scenario_trigger_volume_return_objects(long trigger_volume_index)
{
	return scenario_trigger_volume_return_objects_by_type(trigger_volume_index, NONE);
}

long scenario_trigger_volume_return_objects_by_type(long trigger_volume_index, long type_mask)
{
	long object_list_index = object_list_new();
	real_matrix4x3 matrix;

	if (scenario_trigger_volume_get_matrix(trigger_volume_index, &matrix))
	{
		scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->trigger_volumes, trigger_volume_index, scenario_trigger_volume);
		location location;
		real_point3d center;

		scale_vector3d(&volume->extents, 0.5f, (real_vector3d *)&center);
		matrix4x3_transform_point(&matrix, &center, &center);
		scenario_location_from_point(&location, &center);

		if (location.cluster_index != NONE)
		{
			long const k_maximum_objects_per_trigger_volume = 128;
			long found_objects[k_maximum_objects_per_trigger_volume];
			long found_count = objects_in_sphere(0, type_mask, &location, &center, volume->runtime_radius, found_objects, k_maximum_objects_per_trigger_volume);

			for (long found_index = 0; found_index < found_count; found_index++)
			{
				long found_object_index = found_objects[found_index];

				if (scenario_trigger_volume_test_object(trigger_volume_index, found_object_index))
				{
					object_list_add(object_list_index, found_object_index);
				}
			}
		}
		else
		{
			error(_error_silent, "trigger_volume_return_objects: center of trigger volume was outside BSP!");
		}
	}

	return object_list_index;
}

void scenario_player_get_position_and_facing(scenario_player const *player, real_point3d *position, real *facing)
{
	match_assert(THIS_FILE, 1064, player);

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
	scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netpoint_index, scenario_netpoint);

	if (position)
	{
		*position = netpoint->position;
	}

	if (facing)
	{
		*facing = netpoint->facing;
	}
}

void scenario_debug_to_file(FILE *file)
{
	if (global_scenario_index != NONE)
	{
		c_data_iterator<player_datum> player_iterator;

		fprintf(file, "\"%s\" bsp \"%s\" (#%d)\n",
			tag_get_name(global_scenario_index),
			tag_get_name(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index),
			global_structure_bsp_index);

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.m_datum;

			fprintf(file, "player 0x%08x", player_iterator.get_index());

			if (player->unit_index != NONE)
			{
				unit_datum *unit = unit_get(player->unit_index);

				fprintf(file, " at (%.2f,%.2f,%.2f) (leaf#%d,cluster#%d)\n",
					unit->object.bounding_sphere_center.x,
					unit->object.bounding_sphere_center.y,
					unit->object.bounding_sphere_center.z,
					unit->object.location.leaf_index,
					unit->object.location.cluster_index);
			}
			else
			{
				fprintf(file, " dead\n");
			}
		}
	}
	else
	{
		fprintf(file, "<no scenario loaded>\n");
	}
}

short global_structure_bsp_index_get(void)
{
	return global_structure_bsp_index;
}

#ifndef TAG_BUILD

static void scenario_tags_fixup(void)
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		switch (tag_get_group_tag(tag_index))
		{
		case PHYSICS_MODEL_DEFINITION_TAG:
			physics_model_fixup(tag_index, false);
			break;
		case BIPED_DEFINITION_TAG:
			biped_definitions_fixup(tag_index);
			break;
		case COLLISION_MODEL_DEFINITION_TAG:
			collision_model_fixup(tag_index);
			break;
		case CREATURE_DEFINITION_TAG:
			creature_definitions_fixup(tag_index);
			break;
		case VEHICLE_DEFINITION_TAG:
			vehicle_definition_fixup(tag_index);
			break;
		}
	}
}

#else

/* a tag is fixed up when its file is loaded */
void scenario_tags_fixup(void)
{
}

/* the tags come from their own files, not from a map */

bool scenario_tags_load(char const *name)
{
	bool success = false;
	long game_globals_index;

	scenario_invalidate_internal();
	scenario_load_parameters_begin(name);

	game_globals_index = tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals");

	if (game_globals_index != NONE)
	{
		tag_unload(game_globals_index);
	}

	game_globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_without_children_bit));

	if (game_globals_index == NONE)
	{
		error(_error_log, "unable to load game globals '%s', cannot load scenario", "globals\\globals");
	}
	else
	{
		long scenario_index;

		g_scenario_globals_index = game_globals_index;
		global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, game_globals_index);
		tag_group_dependencies_reload_changed_tags(_tag_reload_stage_all_groups);

		/* a first look at the scenario alone: what it needs decides what is loaded with it */
		scenario_index = tag_load(SCENARIO_GROUP_TAG, name, FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_postprocess_bit));

		if (scenario_index != NONE)
		{
			scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

			global_scenario_type = scenario->type;
			global_scenario_quick_load = TEST_FLAG(scenario->flags, _scenario_quick_load_bit);

			switch (global_scenario_type)
			{
			case _scenario_type_solo:
			{
				long player_count = scenario->players.count;

				for (long player_index = 0; player_index < player_count; player_index++)
				{
					scenario_player *player = TAG_BLOCK_GET_ELEMENT(&scenario->players, player_index, scenario_player);

					if (player->campaign_player_type == _player_character_type_dervish)
					{
						global_scenario_load_dervish = true;
					}

					if (player->campaign_player_type == _player_character_type_masterchief)
					{
						global_scenario_load_masterchief = true;
					}
				}

				error(_error_silent, "solo map, players are [%s/%s]\n",
					global_scenario_load_dervish ? "dervish" : "",
					global_scenario_load_masterchief ? "chief" : "");
				break;
			}
			case _scenario_type_multiplayer:
			case _scenario_type_main_menu:
				error(_error_silent, "multiplayer/mainmenu map - loading dervish and chief animations, mp models");
				global_scenario_load_masterchief = false;
				global_scenario_load_dervish = false;
				global_scenario_load_multiplayer_characters = true;
				break;
			case _scenario_type_multiplayer_shared:
			case _scenario_type_single_player_shared:
				error(_error_silent, "shared map - loading fucking everything");
				global_scenario_load_masterchief = true;
				global_scenario_load_dervish = true;
				global_scenario_load_multiplayer_characters = true;
				break;
			}

			tag_unload(scenario_index);
		}

		scenario_index = tag_load(SCENARIO_GROUP_TAG, name, 0);

		if (scenario_index == NONE)
		{
			global_game_globals = NULL;
			g_scenario_globals_index = NONE;
			tag_unload(game_globals_index);
		}
		else
		{
			scenario *scenario;
			s_game_globals *game_globals;

			global_scenario_index = scenario_index;
			global_scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

			if (strlen_debug(scenario_new_name))
			{
				tag_rename(scenario_index, scenario_new_name);
			}

			scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
			game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, game_globals_index);
			game_globals_discard_unused_resources(scenario->type, game_globals);
			tag_load_children(game_globals_index);

			if (game_globals->multiplayer_globals.index != NONE)
			{
				tag_load_children(game_globals->multiplayer_globals.index);
			}

			success = true;
		}
	}

	scenario_load_parameters_end();
	scenario_new_name[0] = '\0';

	return success;
}

void scenario_tags_unload(void)
{
	if (global_scenario_index != NONE)
	{
		tag_groups_dispose_from_old_map();
	}

	global_scenario_type = _scenario_type_invalid;
	global_scenario_quick_load = false;
}

bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	game_options const *options = game_options_get();
	bool success;

	main_tag_load_begin(options->game_mode, structure_bsp_index, reference->structure_bsp.name);
	rasterizer_flush_palettes_for_bsp_load();
	resolve_tag_reference(&reference->structure_lightmap);
	success = resolve_tag_reference(&reference->structure_bsp);

	if (options->game_mode != _game_mode_tool)
	{
		success = success && scenario_structure_bsp_move_lightmap_geometry(reference->structure_bsp.index, reference->structure_lightmap.index);
	}

	main_tag_load_end();

	return success;
}

void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	if (reference->structure_lightmap.index != NONE)
	{
		tag_unload(reference->structure_lightmap.index);
		reference->structure_lightmap.index = NONE;
	}

	if (reference->structure_bsp.index != NONE)
	{
		tag_unload(reference->structure_bsp.index);
		reference->structure_bsp.index = NONE;
	}
}

/* ---------- private code */

/* the lightmap has the geometry of the clusters and instances with its texture coordinates: it takes the place of the one in the structure bsp */
static bool scenario_structure_bsp_move_lightmap_geometry(long structure_bsp_index, long structure_lightmap_index)
{
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);

	if (structure_lightmap_index != NONE)
	{
		structure_lightmap *structure_lightmap = (struct structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, structure_lightmap_index);

		if (structure_lightmap->groups.count > 0)
		{
			structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&structure_lightmap->groups, 0, structure_lightmap_group);

			if (!group->flags.test(_structure_lightmap_group_geometry_moved_bit) && structure->import_info_checksum == group->structure_checksum)
			{
				for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
					lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->clusters, cluster_index, lightmap_geometry_section);

					geometry_section_info_move(&cluster->section_info, &section->section_info);
					geometry_block_info_move(&cluster->block_info, &section->block_info);
					tag_block_resize(&cluster->cluster_data, 0);
					tag_block_move(&cluster->cluster_data, &section->section_data);
				}

				for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
				{
					lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->poop_definitions, definition_index, lightmap_geometry_section);
					structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

					geometry_section_info_move(&definition->section_info, &section->section_info);
					geometry_block_info_move(&definition->block_info, &section->block_info);
					tag_block_resize(&definition->render_data, 0);
					tag_block_move(&definition->render_data, &section->section_data);
				}

				group->flags.set(_structure_lightmap_group_geometry_moved_bit, true);
			}
		}
	}

	return true;
}

static void geometry_section_info_move(geometry_section_info *dest, geometry_section_info *src)
{
	dest->total_vertex_count = src->total_vertex_count;
	dest->total_triangle_count = src->total_triangle_count;
	dest->total_part_count = src->total_part_count;
	dest->shadow_casting_triangle_count = src->shadow_casting_triangle_count;
	dest->shadow_casting_part_count = src->shadow_casting_part_count;
	dest->opaque_point_count = src->opaque_point_count;
	dest->opaque_vertex_count = src->opaque_vertex_count;
	dest->opaque_part_count = src->opaque_part_count;
	dest->opaque_maximum_nodes_per_vertex = src->opaque_maximum_nodes_per_vertex;
	dest->transparent_maximum_nodes_per_vertex = src->transparent_maximum_nodes_per_vertex;
	dest->shadow_casting_rigid_triangle_count = src->shadow_casting_rigid_triangle_count;
	dest->geometry_classification_OLD = src->geometry_classification_OLD;
	dest->geometry_compression_flags = src->geometry_compression_flags;
	tag_block_resize(&dest->compression_info, 0);
	tag_block_move(&dest->compression_info, &src->compression_info);
	dest->hardware_node_count = src->hardware_node_count;
	dest->node_map_size = src->node_map_size;
	dest->software_plane_count = src->software_plane_count;
	dest->total_subpart_count = src->total_subpart_count;
	dest->section_lighting_flags = src->section_lighting_flags;
}

static void geometry_block_info_move(geometry_block_info *dest, geometry_block_info *src)
{
	dest->geometry_block_offset = src->geometry_block_offset;
	dest->geometry_block_size = src->geometry_block_size;
	dest->section_data_size = src->section_data_size;
	dest->resource_data_size = src->resource_data_size;
	tag_block_delete_all_elements(&dest->resources);
	tag_block_move(&dest->resources, &src->resources);
	dest->owner_tag_index = src->owner_tag_index;
	match_assert(THIS_FILE, 1455, dest->owner_tag_section_offset==src->owner_tag_section_offset);
	dest->geometry_block_offset = src->geometry_block_offset;
	dest->runtime_cache_block_index = NONE;
}

#endif // TAG_BUILD
