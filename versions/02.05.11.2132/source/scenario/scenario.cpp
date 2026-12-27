/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_resource_definitions.h"
#include "scenario/sky_definitions.h"
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\scenario.cpp"

enum
{
	k_maximum_ensure_point_retries = 150
};

/* ---------- types */

struct scenario_fog_interpolator
{
	bool valid;
	real_point3d point;
	real atmospheric_fog_z_near;
	real atmospheric_fog_z_far;
	real atmospheric_fog_maximum_density;
	real_rgb_color atmospheric_fog_color;
	real_rgb_color ambient_color;
	real screen_external_intensity;
};

struct scenario_global_data
{
	short structure_bsp_index;
	scenario_fog_interpolator local_players[k_number_of_users];
	bool sound_environment_underwater;
	sound_environment sound_environment_interpolator;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void scenario_set_name_on_reload(char const *name);
#endif
static void scenario_invalidate_internal(void);
static bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);
static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed);
static bool scenario_lightmap_is_valid(void);
static void scenario_tags_fixup(void);

/* ---------- globals */

long global_scenario_index = NONE;
short global_structure_bsp_index = NONE;

scenario *global_scenario;
structure_bsp *global_structure_bsp;
structure_lightmap *global_structure_lightmap;
collision_bsp *global_collision_bsp;
bsp3d *global_bsp3d;
bool global_caches_open;
s_game_globals *global_game_globals;
scenario_global_data *scenario_globals;

#ifdef TAG_BUILD

/* the scenario gets this name when it is loaded, if it is not empty */
static char scenario_new_name[TAG_FILE_NAME_LENGTH + 1];
#endif
bool debug_sound_environment;

/* ---------- code */

void scenario_initialize(void)
{
	scenario_globals = (scenario_global_data *)game_state_malloc("scenario globals", NULL, sizeof(scenario_global_data));
	csmemset(scenario_globals, 0, sizeof(scenario_global_data));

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
	csmemset(scenario_globals->local_players, 0, sizeof(scenario_globals->local_players));
	scenario_globals->sound_environment_interpolator = *sound_environment_get(NONE);
	scenario_globals->sound_environment_underwater = false;
}

void scenario_dispose_from_old_map(void)
{
	wind_dispose_from_old_map();
}

void scenario_frame_update(real dt)
{
	wind_update();
}

bool scenario_load(char const *name)
{
#if defined(_XBOX) && defined(DEBUG)
	static memory_status status = { UNSIGNED_LONG_MAX, 0 };
#endif
	bool success = false;
#if defined(_XBOX) && defined(DEBUG)
	s_system_memory_information info;
	long physical_memory_remaining;

	check_memory_status(&status, "scenario_load");
#endif

	if (!global_caches_open)
	{
		physical_memory_stage_push(_memory_stage_level_initialize);
	}

#ifdef TAG_BUILD
	global_lightmap_tag_index_HACK = NONE;
#endif

	scenario_tags_load(name);

	scenario_tags_fixup();

	if (!global_caches_open)
	{
		geometry_cache_open();
		texture_cache_open();
		sound_cache_open();
		global_caches_open = true;
	}

	if (global_scenario_index != NONE)
	{
		success = true;
	}
	else
	{
		tag_load_missing_tags_report();
		error(_error_delayed, "failed to load scenario '%s'", name);
	}

#if defined(_XBOX) && defined(DEBUG)
	system_memory_information_get(&info);
	physical_memory_remaining = physical_memory_get_remaining();
	error(_error_silent, "free physical memory= %d", physical_memory_remaining);
	error(_error_silent, "system memory info: free= %d, total= %d, tracked heap= %d, tracked nonheap= %d", info.free, info.total, info.tracked_heap_size, info.tracked_nonheap_size);
#endif

	return success;
}

void scenario_unload(void)
{
	match_assert(THIS_FILE, 220, !bink_playback_active());

	if (global_caches_open)
	{
		sound_cache_close();
		texture_cache_close();
		geometry_cache_close();
	}

	scenario_tags_unload();
	scenario_globals->structure_bsp_index = NONE;
	scenario_invalidate_internal();

	if (global_caches_open)
	{
		physical_memory_stage_pop(_memory_stage_level_initialize);
		global_caches_open = false;
	}
}

#ifdef TAG_BUILD
void scenario_unload_level_only(void)
{
	if (global_structure_bsp_index != NONE)
	{
		scenario_structure_bsp_unload(TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference));
	}

	tag_unload(global_scenario_index);
	scenario_invalidate_internal();
}
#endif

static void scenario_invalidate_internal(void)
{
	global_structure_bsp_index = NONE;
	global_scenario_index = NONE;
	global_scenario = NULL;
	global_structure_bsp = NULL;
	global_structure_lightmap = NULL;
	global_collision_bsp = NULL;
	global_bsp3d = NULL;
	global_game_globals = NULL;
}

#ifdef TAG_BUILD
void scenario_set_name_on_reload(char const *name)
{
	csstrnzcpy(scenario_new_name, name, sizeof(scenario_new_name));
}
#endif

void scenario_force_structure_bsp_index_on_reload(short structure_bsp_index)
{
	scenario_globals->structure_bsp_index = structure_bsp_index;
}

#ifdef DEBUG

scenario *global_scenario_get(void)
{
	match_assert(THIS_FILE, 285, global_scenario);

	return global_scenario;
}

scenario *global_scenario_try_and_get(void)
{
	return global_scenario;
}

structure_bsp *global_structure_bsp_get(void)
{
	match_assert(THIS_FILE, 299, global_structure_bsp);

	return global_structure_bsp;
}

structure_lightmap *global_structure_lightmap_get(void)
{
	return global_structure_lightmap;
}

collision_bsp *global_collision_bsp_get(void)
{
	match_assert(THIS_FILE, 313, global_collision_bsp);

	return global_collision_bsp;
}

bsp3d *global_bsp3d_get(void)
{
	match_assert(THIS_FILE, 321, global_bsp3d);

	return global_bsp3d;
}

s_game_globals *scenario_get_game_globals(void)
{
	match_assert(THIS_FILE, 329, global_game_globals);

	return global_game_globals;
}

#endif

long global_structure_bsp_tag_index_get(void)
{
	return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index;
}

void scenario_location_from_point(location *location, real_point3d const *point)
{
	if (global_structure_bsp_index == NONE)
	{
		location->leaf_index = NONE;
		location->cluster_index = NONE;
		scenario_location_award_bonus(location);
	}
	else
	{
		location->leaf_index = scenario_leaf_index_from_point(point);
		location->cluster_index = (short)scenario_cluster_index_from_leaf_index(location->leaf_index);
	}
}

void scenario_location_from_line(struct location *location, struct location const *start_location, real_point3d const *start_point, real_point3d const *end_point)
{
	scenario_location_from_point(location, end_point);
}

void scenario_location_award_bonus(location *location)
{
	word const bonus = (word)NONE;

	location->bonus = bonus;
}

material_definition *default_material_definition_get(void)
{
	static material_definition default_material_definition;
	static bool initialized;

	if (!initialized)
	{
		default_material_definition.melee_hit_sound.index = NONE;
		initialized = true;
	}

	return &default_material_definition;
}

material_definition *scenario_material_definition_get(short material_type)
{
	material_definition *definition;
	s_game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 407, material_type==NONE || (material_type>=0 && material_type<NUMBER_OF_MATERIAL_TYPES));

	if (material_type >= 0 && material_type < game_globals->old_materials.count)
	{
		definition = TAG_BLOCK_GET_ELEMENT(&game_globals->old_materials, material_type, material_definition);
	}
	else
	{
		definition = default_material_definition_get();
	}

	return definition;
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
			looping_sound_definition *looping_sound_definition = (struct looping_sound_definition *)tag_get(LOOPING_SOUND_DEFINITION_TAG, entry->background_sound.index);

			deafening = TEST_FLAG(looping_sound_definition->flags, _looping_sound_deafening_bit);
		}
	}

	return deafening;
}

real scenario_fog_at_point(location const *viewer_location, real_point3d const *viewer_point, real_point3d const *point)
{
	return 0.0f;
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
	return small_bsp3d_test_point(global_bsp3d_get(), 0, point);
}

long scenario_cluster_index_from_leaf_index(long leaf_index)
{
	if (leaf_index == NONE)
	{
		return NONE;
	}
	else
	{
		structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index, structure_leaf);

		return leaf->cluster_index;
	}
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

sky *scenario_get_sky(short sky_index)
{
	long sky_definition_index = scenario_get_sky_definition_index(sky_index);
	sky *definition = NULL;

	if (sky_definition_index != NONE)
	{
		definition = sky_definition_get(sky_definition_index);
	}

	return definition;
}

void scenario_get_atmospheric_fog(long user_index, short sky_index, real_point3d *camera_point, render_fog *render_fog, real_rgb_color *out_ambient_color)
{
	scenario_fog_interpolator fake_interpolator;
	scenario_fog_interpolator *interpolator;
	sky *sky = sky_index == NONE ? scenario_get_sky(0) : scenario_get_sky(sky_index);
	bool interpolator_is_fake = false;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 549, user_index>=0 && user_index<k_number_of_users);

		interpolator = &scenario_globals->local_players[user_index];
	}
	else
	{
		interpolator = &fake_interpolator;
		csmemset(interpolator, 0, sizeof(*interpolator));
		interpolator_is_fake = true;
	}

	if (sky)
	{
		sky_atmospheric_fog *fog = sky_index == NONE ? &sky->indoor_fog : &sky->outdoor_fog;
		real_rgb_color ambient_color = sky_index == NONE ? sky->radiosity_indoor_ambient_color : sky->radiosity_outdoor_ambient_color;
		real screen_external_intensity = sky_index == NONE && scenario_get_sky(0)->indoor_fog_plane.index != NONE ? 1.0f : 0.0f;
		real distance = distance3d(&interpolator->point, camera_point);

		if (distance < 15.0f &&
			fog->z_far != 0.0f &&
			interpolator->atmospheric_fog_z_far != 0.0f &&
			interpolator->valid &&
			!interpolator_is_fake)
		{
			interpolate_scalar(&interpolator->atmospheric_fog_z_near, fog->z_near, distance);
			interpolate_scalar(&interpolator->atmospheric_fog_z_far, fog->z_far, distance);
			interpolate_scalar(&interpolator->atmospheric_fog_maximum_density, fog->maximum_density, 0.05f * distance);
			interpolate_real_rgb_color(&interpolator->atmospheric_fog_color, &fog->color, 0.05f * distance);
			interpolate_real_rgb_color(&interpolator->ambient_color, &ambient_color, 0.05f * distance);
			interpolate_scalar(&interpolator->screen_external_intensity, screen_external_intensity, 0.05f * distance);
		}
		else
		{
			interpolator->atmospheric_fog_z_near = fog->z_near;
			interpolator->atmospheric_fog_z_far = fog->z_far;
			interpolator->atmospheric_fog_maximum_density = fog->maximum_density;
			interpolator->atmospheric_fog_color = fog->color;
			interpolator->ambient_color = ambient_color;
			interpolator->screen_external_intensity = screen_external_intensity;
		}

		interpolator->point = *camera_point;
		interpolator->valid = true;
	}

	match_assert(THIS_FILE, 595, render_fog);

	if (render_fog_enabled)
	{
		render_fog->atmospheric_color = interpolator->atmospheric_fog_color;
		render_fog->atmospheric_maximum_density = interpolator->atmospheric_fog_maximum_density;
		render_fog->atmospheric_minimum_distance = interpolator->atmospheric_fog_z_near;
		render_fog->atmospheric_maximum_distance = interpolator->atmospheric_fog_z_far != 0.0f ? MAX(interpolator->atmospheric_fog_z_far, interpolator->atmospheric_fog_z_near + _real_epsilon) : 0.0f;
		render_fog->screen_external_intensity = PIN(interpolator->screen_external_intensity, 0.0f, 1.0f);
	}
	else
	{
		render_fog->atmospheric_color = *global_real_rgb_black;
		render_fog->atmospheric_maximum_density = 0.0f;
		render_fog->screen_external_intensity = 0.0f;
	}

	match_assert(THIS_FILE, 611, out_ambient_color);

	*out_ambient_color = interpolator->ambient_color;
}

bool scenario_test_pvs(short cluster_index0, short cluster_index1)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);

	match_assert(THIS_FILE, 624, cluster_index1>=0 && cluster_index1<structure_bsp->clusters.count);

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
	match_assert(THIS_FILE, 643, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(players_get_combined_pvs_local(), location->cluster_index);
}

bool scenario_location_potentially_visible(location const *location)
{
	match_assert(THIS_FILE, 651, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(players_get_combined_pvs(), location->cluster_index);
}

short scenario_object_name_index_from_string(scenario *scenario, char const *name)
{
	for (short object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, object_name_index, scenario_object_name);

		if (strcmp(object_name->name, name) == 0)
		{
			return object_name_index;
		}
	}

	return NONE;
}

short scenario_get_fog_region_index(location const *location, real_point3d const *position)
{
	short fog_region_index = NONE;

	if (location->cluster_index != NONE)
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, location->cluster_index, structure_cluster);

		match_assert(THIS_FILE, 686, location);

		if (cluster->fog_designator != NONE)
		{
			if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
			{
				structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane);
				long fog_index = scenario_fog_region_get_fog_index(fog_plane->region_index);
				real water_plane_distance = 0.0f;

				if (fog_index != NONE)
				{
					fog_definition *fog = fog_definition_get(fog_index);

					if (TEST_FLAG(fog->flags, _fog_definition_is_water_bit))
					{
						water_plane_distance = fog->distance_to_water_plane;
					}
				}

				if (!position || plane3d_distance_to_point(&fog_plane->plane, position) + water_plane_distance < 0.0f)
				{
					fog_region_index = fog_plane->region_index;
				}
			}
			else
			{
				fog_region_index = cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit);
			}
		}
	}

	return fog_region_index;
}

long scenario_fog_region_get_fog_index(short fog_region_index)
{
	long fog_index = NONE;
	structure_bsp *structure_bsp = global_structure_bsp_get();

	if (fog_region_index != NONE)
	{
		structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, fog_region_index, structure_fog_region);

		if (fog_region->fog_palette_index != NONE)
		{
			structure_fog_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_palette, fog_region->fog_palette_index, structure_fog_palette_entry);

			if (entry->fog.index != NONE)
			{
				return entry->fog.index;
			}
		}
	}

	return fog_index;
}

bool scenario_location_underwater(location const *location, real_point3d const *position, short *optional_weather_palette_index)
{
	bool underwater = false;
	structure_bsp *bsp = global_structure_bsp_get();
	short fog_region_index = scenario_get_fog_region_index(location, position);
	short weather_palette_index = NONE;

	match_assert(THIS_FILE, 756, location);
	match_assert(THIS_FILE, 757, position);

	if (fog_region_index != NONE)
	{
		structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&bsp->fog_regions, fog_region_index, structure_fog_region);
		long fog_index = scenario_fog_region_get_fog_index(fog_region_index);

		if (fog_index != NONE)
		{
			fog_definition *fog = fog_definition_get(fog_index);

			underwater = TEST_FLAG(fog->flags, _fog_definition_is_water_bit);
		}

		weather_palette_index = fog_region->weather_palette_index;
	}

	if (weather_palette_index == NONE && location->cluster_index != NONE)
	{
		weather_palette_index = TAG_BLOCK_GET_ELEMENT(&bsp->clusters, location->cluster_index, structure_cluster)->weather_palette_index;
	}

	if (optional_weather_palette_index)
	{
		*optional_weather_palette_index = weather_palette_index;
	}

	return underwater;
}

real scenario_location_water_depth(location const *location, real_point3d const *position)
{
	real depth = REAL_MIN;

	if (location->cluster_index != NONE)
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, location->cluster_index, structure_cluster);

		if (cluster->fog_designator != NONE)
		{
			short fog_region_index;
			real_plane3d *plane;
			long fog_index;

			if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
			{
				structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane);

				fog_region_index = fog_plane->region_index;
				plane = &fog_plane->plane;
			}
			else
			{
				fog_region_index = cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit);
				plane = NULL;
			}

			fog_index = scenario_fog_region_get_fog_index(fog_region_index);

			if (fog_index != NONE)
			{
				fog_definition *fog = fog_definition_get(fog_index);

				if (TEST_FLAG(fog->flags, _fog_definition_is_water_bit))
				{
					if (plane)
					{
						depth = -(plane3d_distance_to_point(plane, position) + fog->distance_to_water_plane);
					}
					else
					{
						depth = REAL_MAX;
					}
				}
			}
		}
	}

	return depth;
}

bool scenario_switch_initial_structure_bsp(void)
{
	bool success = false;
	short structure_bsp_index = 0;

	match_assert(THIS_FILE, 846, global_scenario_index!=NONE);
	match_assert(THIS_FILE, 847, global_scenario);

	if (scenario_globals->structure_bsp_index >= 0 && scenario_globals->structure_bsp_index < global_scenario->structure_bsp_references.count)
	{
		structure_bsp_index = scenario_globals->structure_bsp_index;
	}
	else
	{
		structure_bsp_index = 0;
	}

	if (global_structure_bsp_index == structure_bsp_index)
	{
		game_initialize_for_new_structure_bsp();
		success = true;
	}
	else if (scenario_switch_structure_bsp(structure_bsp_index))
	{
		success = true;
	}
	else
	{
		error(_error_delayed, "### ERROR unable to load initial structure bsp (maybe scenario has none?)");
	}

	return success;
}

bool scenario_prepare_structure_bsp(short structure_bsp_index)
{
	return scenario_switch_structure_bsp_internal(structure_bsp_index, false);
}

static bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp)
{
	bool success = false;

	if (structure_bsp_index == global_structure_bsp_index)
	{
		success = true;
	}
	else if (structure_bsp_index == NONE || (structure_bsp_index >= 0 && structure_bsp_index < global_scenario->structure_bsp_references.count))
	{
		scenario_structure_bsp_reference *reference = structure_bsp_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

		match_assert(THIS_FILE, 894, global_scenario);

		main_stop_time();
		collision_log_enable(false);

		if (global_structure_bsp_index != NONE)
		{
			game_dispose_from_old_structure_bsp();

			if (unload_old_structure_bsp)
			{
				scenario_structure_bsp_unload(TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference));
			}

			scenario_globals->structure_bsp_index = NONE;
			global_structure_bsp_index = NONE;
		}

		if (reference)
		{
			if (scenario_structure_bsp_load(reference))
			{
				global_structure_lightmap = reference->structure_lightmap.index != NONE ? (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index) : NULL;
				global_structure_bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
				global_collision_bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp);
				global_bsp3d = &TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, collision_bsp)->bsp3d;

				if (global_structure_lightmap && !scenario_lightmap_is_valid())
				{
					/* the lightmap belongs to another version of the structure */
				}

				scenario_globals->structure_bsp_index = structure_bsp_index;
				global_structure_bsp_index = structure_bsp_index;
				game_initialize_for_new_structure_bsp();
				success = true;
			}
			else
			{
				error(_error_immediate, "failed to load structure bsp '%s'", reference->structure_bsp.name);
			}
		}

		collision_log_enable(true);
		main_start_time();
	}

	return success;
}

bool scenario_switch_structure_bsp(short structure_bsp_index)
{
	return scenario_switch_structure_bsp_internal(structure_bsp_index, true);
}

void scenario_reload_structure_bsp_if_necessary(void)
{
	if (scenario_globals->structure_bsp_index != global_structure_bsp_index)
	{
		scenario_structure_bsp_unload(TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference));
		global_structure_bsp_index = NONE;
		scenario_switch_structure_bsp(scenario_globals->structure_bsp_index);
	}
}

short scenario_get_structure_reference_index_from_tag_index(scenario *scenario, long structure_bsp_index)
{
	char const *structure_bsp_name = tag_get_name(structure_bsp_index);
	short reference_index = NONE;

	for (short i = 0; i < scenario->structure_bsp_references.count; i++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, i, scenario_structure_bsp_reference);

		if (strcmp(structure_bsp_name, reference->structure_bsp.name) == 0)
		{
			reference_index = i;
			break;
		}
	}

	return reference_index;
}

bool scenario_trigger_volume_test_point(short trigger_volume_index, real_point3d const *position)
{
	scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->trigger_volumes, trigger_volume_index, scenario_trigger_volume);

	switch (volume->type)
	{
	case _trigger_volume_type_world_aligned_bounding_box:
		return position->x > volume->world_aligned_bounding_box.rectangle.x0 &&
			position->y > volume->world_aligned_bounding_box.rectangle.y0 &&
			position->z > volume->world_aligned_bounding_box.rectangle.z0 &&
			position->x < volume->world_aligned_bounding_box.rectangle.x1 &&
			position->y < volume->world_aligned_bounding_box.rectangle.y1 &&
			position->z < volume->world_aligned_bounding_box.rectangle.z1;
	case _trigger_volume_type_bounding_box:
	{
		real_matrix4x3 matrix;
		real_point3d transformed_point;

		matrix4x3_from_point_and_vectors(&matrix, &volume->bounding_box.position, &volume->bounding_box.forward, &volume->bounding_box.up);
		matrix4x3_inverse_transform_point(&matrix, position, &transformed_point);

		return transformed_point.x > 0.0f &&
			transformed_point.y > 0.0f &&
			transformed_point.z > 0.0f &&
			transformed_point.x < volume->bounding_box.extents.i &&
			transformed_point.y < volume->bounding_box.extents.j &&
			transformed_point.z < volume->bounding_box.extents.k;
	}
	default:
		match_vassert(THIS_FILE, 1044, false, NULL);
	}

	return false;
}

bool scenario_trigger_volume_test_object(short trigger_volume_index, long object_index)
{
	bool object_in_volume = false;

	if (object_index != NONE)
	{
		real_point3d const *object_center = &object_get(object_index)->object.bounding_sphere_center;

		object_in_volume = scenario_trigger_volume_test_point(trigger_volume_index, object_center);
	}

	return object_in_volume;
}

void scenario_get_active_sound_environment(sound_environment const **sound_environment)
{
	*sound_environment = &scenario_globals->sound_environment_interpolator;
}

void scenario_get_sound_environment(long *background_sound_index, sound_environment const **sound_environment, bool *crossed_water_boundary)
{
	long best_sound_environment_index = NONE;
	long best_background_sound_index = NONE;
	short best_priority = SHORT_MIN;
	bool underwater = false;
	struct sound_environment const *best_sound_environment;
	struct sound_environment *interpolator;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			observer_result const *camera = observer_get_camera(user_index);

			if (camera->location.cluster_index != NONE)
			{
				structure_bsp *structure_bsp = global_structure_bsp_get();
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, camera->location.cluster_index, structure_cluster);
				long fog_index = scenario_fog_region_get_fog_index(scenario_get_fog_region_index(&camera->location, &camera->position));

				if (fog_index != NONE)
				{
					fog_definition *definition = fog_definition_get(fog_index);
					long sound_environment_index = definition->sound_environment.index;

					if (sound_environment_index != NONE && sound_environment_get(sound_environment_index)->priority > best_priority)
					{
						best_priority = sound_environment_get(sound_environment_index)->priority;
						best_sound_environment_index = sound_environment_index;
						best_background_sound_index = definition->background_sound.index;
						underwater = TEST_FLAG(fog_definition_get(fog_index)->flags, _fog_definition_is_water_bit);
					}
				}

				if (cluster->sound_environment_palette_index != NONE)
				{
					structure_sound_environment_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure_bsp->sound_environment_palette, cluster->sound_environment_palette_index, structure_sound_environment_palette_entry);
					long sound_environment_index = entry->sound_environment.index;

					if (sound_environment_index != NONE && sound_environment_get(sound_environment_index)->priority > best_priority)
					{
						best_sound_environment_index = sound_environment_index;
						best_priority = sound_environment_get(sound_environment_index)->priority;
						underwater = false;

						if (cluster->background_sound_palette_index != NONE &&
							cluster->background_sound_palette_index < structure_bsp->background_sound_palette.count)
						{
							best_background_sound_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->background_sound_palette, cluster->background_sound_palette_index, structure_background_sound_palette_entry)->background_sound.index;
						}
						else
						{
							best_background_sound_index = NONE;
						}
					}
				}
			}
		}
	}

#ifdef DEBUG
	if (debug_sound_environment)
	{
		sprintf(temporary, "|n|n|n|n%s", best_sound_environment_index == NONE ? "no sound environment" : tag_get_name(best_sound_environment_index));
		OLD_render_debug_string(temporary);
	}
#endif

	best_sound_environment = sound_environment_get(best_sound_environment_index);
	interpolator = &scenario_globals->sound_environment_interpolator;

	if (underwater != scenario_globals->sound_environment_underwater)
	{
		*interpolator = *best_sound_environment;
		scenario_globals->sound_environment_underwater = underwater;
		*crossed_water_boundary = true;
	}
	else
	{
		interpolate_scalar(&interpolator->room_intensity, best_sound_environment->room_intensity, 0.03f);
		interpolate_scalar(&interpolator->room_intensity_hf, best_sound_environment->room_intensity_hf, 0.03f);
		interpolate_scalar(&interpolator->room_rolloff_factor, best_sound_environment->room_rolloff_factor, 0.3f);
		interpolate_scalar(&interpolator->decay_time, best_sound_environment->decay_time, 0.1f);
		interpolate_scalar(&interpolator->decay_hf_ratio, best_sound_environment->decay_hf_ratio, 0.03f);
		interpolate_scalar(&interpolator->reflections_intensity, best_sound_environment->reflections_intensity, 0.03f);
		interpolate_scalar(&interpolator->reflections_delay, best_sound_environment->reflections_delay, 0.09f);
		interpolate_scalar(&interpolator->reverb_intensity, best_sound_environment->reverb_intensity, 0.03f);
		interpolate_scalar(&interpolator->reverb_delay, best_sound_environment->reverb_delay, 0.003f);
		interpolate_scalar(&interpolator->diffusion, best_sound_environment->diffusion, 0.03f);
		interpolate_scalar(&interpolator->density, best_sound_environment->density, 0.03f);
		interpolate_scalar(&interpolator->hf_reference, best_sound_environment->hf_reference, 600.0f);
		*crossed_water_boundary = false;
	}

	*background_sound_index = best_background_sound_index;
	*sound_environment = interpolator;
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

static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed)
{
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);
}

char const *scenario_get_name(void)
{
	char const *name = NULL;

	if (global_scenario_index != NONE)
	{
		name = tag_get_name(global_scenario_index);

		if (name)
		{
			name = tag_name_strip_path(name);
		}
	}

	if (!name)
	{
		name = "";
	}

	return name;
}

static bool scenario_lightmap_is_valid(void)
{
	bool valid = true;

	match_assert(THIS_FILE, 1405, global_structure_lightmap);

	if (global_structure_lightmap->groups.count < 1)
	{
		valid = false;
	}
	else
	{
		structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap->groups, 0, structure_lightmap_group);

		if (lightmap_group->sections.count != global_structure_bsp->clusters.count)
		{
			valid = false;
		}
		else
		{
			for (long cluster_index = 0; cluster_index < lightmap_group->sections.count; cluster_index++)
			{
				structure_lightmap_section *section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->clusters, cluster_index, structure_cluster);

				if (section->bitmap_index == NONE && cluster->section_info.opaque_vertex_count_OLD > 0)
				{
					valid = false;
				}
			}
		}
	}

	return valid;
}

static void scenario_tags_fixup(void)
{
#ifdef _XBOX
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
		}
	}
#endif
}

#ifdef TAG_BUILD

/* the tags come from their own files, not from a map */

void scenario_tags_load(char const *name)
{
	long game_globals_index;

	global_scenario_index = NONE;
	global_scenario = NULL;
	global_game_globals = NULL;

	game_globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_without_children_bit));

	if (game_globals_index == NONE)
	{
		error(_error_delayed, "unable to load game globals '%s', cannot load scenario", "globals\\globals");
	}
	else
	{
		long scenario_index;

		global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, game_globals_index);
		scenario_index = tag_load(SCENARIO_GROUP_TAG, name, 0);

		if (scenario_index == NONE)
		{
			global_game_globals = NULL;
			tag_unload(game_globals_index);
		}
		else
		{
			scenario *scenario;

			global_scenario_index = scenario_index;
			global_scenario = scenario_get(scenario_index);

			if (strlen(scenario_new_name))
			{
				tag_rename(scenario_index, scenario_new_name);
			}

			scenario = scenario_get(scenario_index);
			game_globals_discard_unused_resources(scenario->type, (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, game_globals_index));
			tag_load_children(game_globals_index);
			user_interface_load_tags_for_scenario(scenario_index);
		}
	}

	scenario_new_name[0] = '\0';
}

void scenario_tags_unload(void)
{
	if (global_scenario_index != NONE)
	{
		tag_groups_dispose_from_old_map();
		user_interface_unload_tags();
	}
}

bool scenario_structure_bsp_load(scenario_structure_bsp_reference *reference)
{
	rasterizer_flush_palettes_for_bsp_load();
	resolve_tag_reference(&reference->structure_lightmap);

	return resolve_tag_reference(&reference->structure_bsp);
}

void scenario_structure_bsp_unload(scenario_structure_bsp_reference *reference)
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

#endif // TAG_BUILD
