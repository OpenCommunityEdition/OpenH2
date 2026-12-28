/* ---------- headers */

#include "cseries/cseries.h"
#ifdef OPENH2_NATIVE
/* port: check authored definitions in the existing tag pass. */
#include "ai/ai_dialogue.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/squads.h"
#include "animations/animation_definitions.h"
#include "effects/effect_definitions.h"
#include "interface/first_person_weapons.h"
#include "items/weapons.h"
#endif
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: validate BSP references in the scenario tag pass. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/materials.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "main/level_definitions.h"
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
#include "physics/physics_models.h"
#include "scenario/scenario.h"
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\scenario\\scenario.cpp"

enum
{
	k_maximum_ensure_point_retries = 150
};

/* ---------- prototypes */

static void scenario_invalidate_internal(void);
static void scenario_invalidate_structure_bsp_internal(void);
static bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);
static void scenario_fixup_multiplayer_netpoints(void);
static void scenario_tags_fixup(void);

/* ---------- globals */

long global_scenario_index = NONE;
short global_structure_bsp_index = NONE;

scenario *global_scenario;
s_game_globals *global_game_globals;
structure_bsp *global_structure_bsp;
structure_lightmap *global_structure_lightmap;
collision_bsp *global_collision_bsp;
bsp3d *global_bsp3d;

/* ---------- code */

void scenario_initialize(void)
{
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
		result = tag_get_name(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index);
	}
	else
	{
		result = "";
	}

	return result;
}

#ifdef OPENH2_NATIVE
/* port: check the definitions before scenario_tags_fixup changes them. */
static bool scenario_definitions_valid(void)
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
		if (index != iterator.iterator.absolute_index - 1)
			return false;
		cache_file_tag_instance const *instance = &global_tag_instances[index];
		/* port: validate shared event locations before creating any effects. */
		if (instance->group_tag == EFFECT_DEFINITION_TAG)
		{
			if (!effect_locations_valid((effect_definition const *)instance->base_address, instance->size))
				return false;
			continue;
		}
		if (instance->group_tag == AI_DIALOGUE_DEFINITION_TAG)
		{
			ai_dialogue_definitions const *definition = (ai_dialogue_definitions const *)instance->base_address;
			if (!definition || instance->size < (long)sizeof(*definition) || (unsigned long)definition % alignof(ai_dialogue_definitions) ||
				!ai_dialogue_definitions_valid(definition))
				return false;
			continue;
		}
		if (instance->group_tag == SCENARIO_GROUP_TAG)
		{
			scenario const *definition = (scenario const *)instance->base_address;
			if (!definition || instance->size < (long)sizeof(*definition) || (unsigned long)definition % alignof(scenario) ||
				/* port: the BSP switch indexes this table before calling the loader. */
				definition->structure_bsp_references.count > SHORT_MAX ||
				!cache_file_tag_block_valid<scenario_structure_bsp_reference>(definition->structure_bsp_references) ||
				!squad_definitions_valid(definition) || !mission_dialogue_scenes_valid(definition))
				return false;
			continue;
		}
		/* port: collision_model_fixup binds physics definitions to these BSPs. */
		if (instance->group_tag == COLLISION_MODEL_DEFINITION_TAG)
		{
			if (!collision_model_definition_valid((collision_model_definition const *)instance->base_address, instance->size))
				return false;
			continue;
		}
		if (instance->group_tag == MODEL_ANIMATION_GRAPH_TAG)
		{
			if (!animation_graph_nodes_valid((c_model_animation_graph const *)instance->base_address, instance->size))
				return false;
			continue;
		}
		if (instance->group_tag == WEAPON_DEFINITION_TAG || instance->group_tag == GAME_GLOBALS_DEFINITION_TAG)
		{
			if (!first_person_weapon_nodes_valid(instance))
				return false;
			if (instance->group_tag == WEAPON_DEFINITION_TAG &&
				!weapon_definition_slots_valid((weapon_definition const *)instance->base_address))
				return false;
			continue;
		}
		if (instance->group_tag != VEHICLE_DEFINITION_TAG)
			continue;

		vehicle_definition const *definition = (vehicle_definition const *)instance->base_address;
		if (!definition || (unsigned long)definition % alignof(vehicle_definition) ||
			instance->size < (long)sizeof(*definition) ||
			!havok_vehicle_physics_definition_valid(&definition->vehicle.physics, definition, instance->size))
			return false;
	}
	return true;
}
#endif

bool scenario_load(char const *name)
{
	bool success = false;

	if (scenario_tags_load(name))
	{
#ifdef OPENH2_NATIVE
		/* port: reject the load before any tag has been fixed up. */
		if (!scenario_definitions_valid())
		{
			error(_error_log, "invalid tag definition in scenario '%s'", name);
			scenario_unload();
			return false;
		}
#endif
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
	match_assert(THIS_FILE, 281, global_scenario);

	return global_scenario;
}

scenario *global_scenario_try_and_get(void)
{
	return global_scenario;
}

structure_bsp *global_structure_bsp_get(void)
{
	match_assert(THIS_FILE, 295, global_structure_bsp);

	return global_structure_bsp;
}

structure_lightmap *global_structure_lightmap_get(void)
{
	return global_structure_lightmap;
}

collision_bsp *global_collision_bsp_get(void)
{
	match_assert(THIS_FILE, 309, global_collision_bsp);

	return global_collision_bsp;
}

bsp3d *global_bsp3d_get(void)
{
	match_assert(THIS_FILE, 317, global_bsp3d);

	return global_bsp3d;
}

s_game_globals *scenario_get_game_globals(void)
{
	match_assert(THIS_FILE, 325, global_game_globals);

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
	match_assert(THIS_FILE, 399, leaf_index==NONE || IN_RANGE(leaf_index, 0, global_structure_bsp_get()->leaves.count-1));

	location->leaf_index = leaf_index;
	location->cluster_index = (short)scenario_cluster_index_from_leaf_index(leaf_index);
	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_cluster(location *location, long cluster_index)
{
	match_assert(THIS_FILE, 412, cluster_index==NONE || IN_RANGE(cluster_index, 0, global_structure_bsp_get()->clusters.count-1));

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

	match_assert(THIS_FILE, 570, cluster_index1>=0 && cluster_index1<structure_bsp->clusters.count);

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
	match_assert(THIS_FILE, 589, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(game_get_cluster_pvs_local(), location->cluster_index);
}

bool scenario_location_potentially_visible(location const *location)
{
	match_assert(THIS_FILE, 597, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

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

	match_assert(THIS_FILE, 628, location!=NULL);
	match_assert(THIS_FILE, 629, position);

	if (location->cluster_index != NONE)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, location->cluster_index, structure_cluster);

		if (cluster->planar_fog_designator != NONE)
		{
			long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
			structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, fog_plane_index, structure_fog_plane);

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

	match_assert(THIS_FILE, 731, global_scenario_index!=NONE);
	match_assert(THIS_FILE, 732, global_scenario);
	match_assert(THIS_FILE, 737, global_structure_bsp_index==NONE || global_structure_bsp_index==structure_bsp_index);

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

	match_assert(THIS_FILE, 759, game_structure_bsp_index==NONE || (game_structure_bsp_index>=0 && game_structure_bsp_index<global_scenario->structure_bsp_references.count));
	match_assert(THIS_FILE, 760, global_structure_bsp_index==NONE || (global_structure_bsp_index>=0 && global_structure_bsp_index<global_scenario->structure_bsp_references.count));
	match_assert(THIS_FILE, 764, game_structure_bsp_index==NONE || (global_structure_bsp_index!=NONE && game_structure_bsp_index==global_structure_bsp_index));

	if (structure_bsp_index == NONE || (structure_bsp_index >= 0 && structure_bsp_index < global_scenario->structure_bsp_references.count))
	{
		if (global_structure_bsp_index == structure_bsp_index && game_structure_bsp_index == structure_bsp_index)
		{
			success = true;
		}
		else
		{
			match_assert(THIS_FILE, 776, global_scenario);

			game_prepare_to_switch_structure_bsp(structure_bsp_index);

			if (game_structure_bsp_index != NONE && game_structure_bsp_index != structure_bsp_index)
			{
				game_dispose_from_old_structure_bsp();
				game_structure_bsp_index = game_get_active_structure_bsp_index();

				match_assert(THIS_FILE, 788, game_structure_bsp_index==NONE);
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
			match_assert(THIS_FILE, 810, game_structure_bsp_index==NONE || game_structure_bsp_index==structure_bsp_index);

			success = true;

			if (success && global_structure_bsp_index != structure_bsp_index)
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

				scenario_invalidate_structure_bsp_internal();
				global_structure_bsp_index = structure_bsp_index;

				if (scenario_structure_bsp_load(structure_bsp_index, reference))
				{
					structure_bsp_fixup(reference->structure_bsp.index);

					global_structure_lightmap = reference->structure_lightmap.index != NONE ? (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index) : NULL;
					global_structure_bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
					global_collision_bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp);
					global_bsp3d = &TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp)->bsp3d;
				}
				else
				{
					error(_error_log, "failed to load structure bsp #%d", structure_bsp_index);
					match_vassert(THIS_FILE, 843, false, "failed to load structure bsp");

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

	match_assert(THIS_FILE, 867, success || structure_bsp_index!=NONE);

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

	match_assert(THIS_FILE, 926, matrix);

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
	match_assert(THIS_FILE, 1067, player);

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

static void scenario_fixup_multiplayer_netpoints(void)
{
	scenario *current_scenario = global_scenario_get();
	if (current_scenario->type == _scenario_type_multiplayer)
	{
		long const beavercreek_map_id = 100;
		long const dune_map_id = 1200;

		s_ui_levels_definition *level_data = TAG_BLOCK_GET_ELEMENT(&current_scenario->level_data, 0, s_ui_levels_definition);
		match_assert(THIS_FILE, 1536, level_data);

		s_multiplayer_ui_level_definition *mp_level_info = TAG_BLOCK_GET_ELEMENT(&level_data->multiplayer_levels, 0, s_multiplayer_ui_level_definition);
		match_assert(THIS_FILE, 1538, mp_level_info);

		if (mp_level_info->map_id == beavercreek_map_id)
		{
			long const netpoint_bytes = current_scenario->netgame_flags.count * sizeof(scenario_netpoint);
			XPhysicalProtect(current_scenario->netgame_flags.address, netpoint_bytes, PAGE_READWRITE);

			for (long netpoint_index = 5; netpoint_index <= 6; netpoint_index++)
			{
				scenario_netpoint *netpoint = (scenario_netpoint *)current_scenario->netgame_flags.address + netpoint_index;
				real_point3d const first_destination = { 18.3941f, -0.0493806f, 0.15f };
				real_point3d const second_destination = { -16.4427f, -0.0644966f, 0.15f };
				real_point3d const *destination = netpoint_index == 5 ? &first_destination : &second_destination;

				if (netpoint->type == _netpoint_type_teleporter_destination &&
					distance_squared3d(&netpoint->position, destination) < 0.0001f)
				{
					real const offset_x = 0.75f;
					real const fraction = 1.0f;
					real_vector3d offset;
					offset.i = (netpoint_index == 5) ? offset_x : -offset_x;
					offset.j = offset.k = 0.0f;
					point_from_line3d(&netpoint->position, &offset, fraction, &netpoint->position);
				}
				else
				{
					error(_error_silent, "failed to fixup teleporter exit netpoint on Beavercreek!");
				}
			}

			XPhysicalProtect(current_scenario->netgame_flags.address, netpoint_bytes, PAGE_READONLY);
		}
		else if (mp_level_info->map_id == dune_map_id)
		{
			long const netpoint_bytes = current_scenario->netgame_flags.count * sizeof(scenario_netpoint);
			XPhysicalProtect(current_scenario->netgame_flags.address, netpoint_bytes, PAGE_READWRITE);

			for (long netpoint_index = 2; netpoint_index <= 3; netpoint_index++)
			{
				scenario_netpoint *netpoint = (scenario_netpoint *)current_scenario->netgame_flags.address + netpoint_index;
				real_point3d const first_source = { 54.9392f, -186.854f, -1.3436091f };
				real_point3d const second_source = { 64.3922f, -135.0f, -2.1597109f };
				real_point3d const *source = netpoint_index == 2 ? &first_source : &second_source;

				if (netpoint->type == _netpoint_type_teleporter_source &&
					distance_squared3d(&netpoint->position, source) < 0.0001f)
				{
					real const offset_z = -0.1f;
					real const fraction = 1.0f;
					real_vector3d offset = { 0.0f };
					offset.k = offset_z;
					point_from_line3d(&netpoint->position, &offset, fraction, &netpoint->position);
				}
				else
				{
					error(_error_silent, "failed to fixup teleporter exit netpoint on Dune!");
				}
			}

			XPhysicalProtect(current_scenario->netgame_flags.address, netpoint_bytes, PAGE_READONLY);
		}
	}
}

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

	scenario_fixup_multiplayer_netpoints();
	game_engine_fixup_multiplayer_tags();
}
