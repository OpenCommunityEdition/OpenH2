/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "game/game.h"
#include "game/game_options.h"
#include "geometry/geometry_definitions_new.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_datum.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/photon_map.h"
#include "tool/lightmaps/sample_octree.h"
#include "tool/tool.h"

#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

/* ---------- constants */

#define THIS_FILE "lightmaps\\lightmaps.cpp"

enum
{
	k_lightmap_name_length = 1024,

	k_sky_light_count = 100,

	/* the first bounces decide which clusters a light is tested for */
	k_maximum_light_visibility_bounce_count = 1
};

static real const k_maximum_photon_survival_probability = 0.95f;

/* ---------- types */

struct s_lightmap_quality_setting
{
	char const *name;
	byte pixel_sample_count;
	long monte_carlo_sample_count;
	bool store_direct_photons;
	long photon_count;
};

/* ---------- prototypes */

static void initialize_lightmap_globals(bool verbose);
static void build_sky_lights(bool upper_hemisphere_only);
static void process_sky(long sky_index);
static void get_parameters_from_scenario(scenario_structure_bsp_reference const *reference);
static void sample_diffuse_reflectance(collision_result const *collision, unsigned long *pixel);
static bool cast_photon(real_point3d const *point, real_vector3d const *vector, real_rgb_color const *power, c_lightmap_light *light);
static void cast_photons();
static void gather_lights();
static void build_final_bitmap();

/* ---------- globals */

real_point3d g_relevant_point = { 16.95f, 19.68f, -0.22f };

s_lightmap_quality_setting g_quality_settings[] =
{
	{ "draft_low", 1, NONE, true, 500000 },
	{ "draft_medium", 2, NONE, true, 1000000 },
	{ "draft_high", 2, NONE, true, 2000000 },
	{ "draft_super", 2, NONE, true, 4000000 },
	{ "debug_radiance", 1, NONE, false, 2000000 },
	{ "cuban_debug", 1, 0, false, 100000 },
	{ "low", 1, 3, false, 1000000 },
	{ "medium", 2, 5, false, 2000000 },
	{ "high", 2, 8, false, 4000000 },
	{ "super", 3, 10, false, 8000000 }
};

s_lightmap_control global_lightmap_control;

std::vector<real_point3d> texture_samples;
std::vector<real_point3d> g_sample_lines;

/* ---------- code */

inline void sky_radiance_along_vector(real_vector3d const *vector, real_rgb_color *radiance)
{
	if (global_lightmap_control.sky_cube_map)
	{
		unsigned long pixel = bitmap_cube_map_get_pixel(global_lightmap_control.sky_cube_map, vector);

		pixel32_to_real_rgb_color(pixel, radiance);
		radiance->red *= 0.5f;
		radiance->green *= 0.5f;
		radiance->blue *= 0.5f;
		color_to_radiance(radiance, radiance);
	}
	else
	{
		*radiance = *global_real_rgb_black;
	}
}

static void initialize_lightmap_globals(bool verbose)
{
	global_lightmap_control.photon_count = 0;
	global_lightmap_control.monte_carlo_theta_sample_count = 0;
	global_lightmap_control.monte_carlo_phi_sample_count = 0;
	global_lightmap_control.global_diffuse_reflection = 0.6f;
	global_lightmap_control.radiance_estimate_search_distance = 1.0f;
	global_lightmap_control.radiance_estimate_photon_count = 250;
	global_lightmap_control.unknown_2c = 0;
	global_lightmap_control.unknown_28 = 1;
	global_lightmap_control.minimum_photon_count_per_light = 10;
	global_lightmap_control.radiance_estimate_minimum_photon_count = 4;
	global_lightmap_control.sample_octree = NULL;
	global_lightmap_control.current_light = NULL;
	global_lightmap_control.unknown_44 = 0;
	global_lightmap_control.store_direct_photons = false;
	global_lightmap_control.photon_maps = new c_photon_map_group();
	global_lightmap_control.error_report = new error_report_state(verbose);
	global_lightmap_control.sky_cube_map = NULL;
	global_lightmap_control.disable_scenario_lights = false;
	global_lightmap_control.disable_glowing_surfaces = false;
	global_lightmap_control.disable_sky_suns = false;
	global_lightmap_control.disable_scenery = false;
}

static void build_sky_lights(bool upper_hemisphere_only)
{
	long light_index;

	for (light_index = 0; light_index < k_sky_light_count; light_index++)
	{
		c_sky_lightmap_light *light = new c_sky_lightmap_light();
		real_rgb_color radiance = *global_real_rgb_green;
		real_vector3d direction;
		real_vector3d vector;

		do
		{
			direction.i = real_random_range(-1.0f, 1.0f);
			direction.j = real_random_range(-1.0f, 1.0f);
			direction.k = real_random_range(-1.0f, 1.0f);
		}
		while (magnitude_squared3d(&direction) > 1.0f);

		normalize3d(&direction);

		if (upper_hemisphere_only)
		{
			direction.k = -fabs(direction.k);
		}

		negate_vector3d(&direction, &vector);
		sky_radiance_along_vector(&vector, &radiance);

		if (light->submit_sky(&direction, &radiance, 0.02f))
		{
			global_lightmap_control.lights.push_back(light);
		}
		else
		{
			delete light;
		}
	}
}

static void process_sky(long sky_index)
{
	if (sky_index != NONE)
	{
		sky const *definition = sky_definition_get(sky_index);

		if (!TEST_FLAG(definition->flags, _sky_disabled_in_lightmaps_bit) && definition->cube_maps.count > 0)
		{
			long bitmap_group_index = TAG_BLOCK_GET_ELEMENT(&definition->cube_maps, 0, sky_cube_map)->bitmap_group.index;

			if (bitmap_group_index == NONE)
			{
				match_report_warning(THIS_FILE, 154)(global_lightmap_control.error_report, "light generation", "sky tag requested global illumination but no cubemap was specified");
			}
			else
			{
				bitmap_group *cube_map_group = bitmap_group_get(bitmap_group_index);

				global_lightmap_control.sky_cube_map = TAG_BLOCK_GET_ELEMENT(&cube_map_group->bitmaps, 0, bitmap_data);
				build_sky_lights(!TEST_FLAG(definition->flags, _sky_casts_light_from_below_bit));
			}
		}

		if (!global_lightmap_control.disable_sky_suns)
		{
			long light_index;
			long light_count = definition->lights.count;

			for (light_index = 0; light_index < light_count; light_index++)
			{
				sky_light const *sun = TAG_BLOCK_GET_ELEMENT(&definition->lights, light_index, sky_light);

				if (TEST_FLAG(sun->radiosity.flags, _sky_radiosity_light_direct_illumination_in_lightmaps_bit) || TEST_FLAG(sun->radiosity.flags, _sky_radiosity_light_indirect_illumination_in_lightmaps_bit))
				{
					c_sun_lightmap_light *light = new c_sun_lightmap_light();
					real diameter = sun->radiosity.diameter;
					real_rgb_color color = sun->radiosity.color;
					real power = sun->radiosity.power == 0.0f ? 1.0f : sun->radiosity.power;
					real_rgb_color radiance;
					real_vector3d direction;

					color.red *= power;
					color.green *= power;
					color.blue *= power;
					color_to_radiance(&color, &radiance);

					vector3d_from_euler_angles2d(&direction, &sun->radiosity.direction);
					negate_vector3d(&direction, &direction);

					if (light->submit_sky_sun(&direction, &radiance, diameter, TEST_FLAG(sun->radiosity.flags, _sky_radiosity_light_direct_illumination_in_lightmaps_bit), TEST_FLAG(sun->radiosity.flags, _sky_radiosity_light_indirect_illumination_in_lightmaps_bit)))
					{
						global_lightmap_control.lights.push_back(light);
					}
					else
					{
						delete light;
					}
				}
			}
		}
	}
}

static void get_parameters_from_scenario(scenario_structure_bsp_reference const *reference)
{
	global_lightmap_control.radiance_estimate_search_distance = reference->radiance_estimate_search_distance == 0.0f ? 1.0f : reference->radiance_estimate_search_distance;
	global_lightmap_control.global_diffuse_reflection = reference->global_diffuse_reflection == 0.0f ? 0.6f : reference->global_diffuse_reflection;
	global_lightmap_control.luminels_per_world_unit = reference->luminels_per_world_unit == 0.0f ? 3.0f : reference->luminels_per_world_unit;
}

void generate_lightmaps(char **arguments)
{
	bool success = false;
	char const *scenario_name = arguments[0];
	char const *structure_name = arguments[1];
	long quality_index;
	unsigned long start_time;
	unsigned long end_time;
	game_options options;

	initialize_lightmap_globals(false);

	for (quality_index = 0; quality_index < NUMBEROF(g_quality_settings); quality_index++)
	{
		if (strcmp(g_quality_settings[quality_index].name, arguments[2]) == 0)
		{
			break;
		}
	}

	if (quality_index == NUMBEROF(g_quality_settings))
	{
		error(_error_silent, "invalid quality setting!\nmust be one of the following:\n");
		for (quality_index = 0; quality_index < NUMBEROF(g_quality_settings); quality_index++)
		{
			printf("\"%s\"\n", g_quality_settings[quality_index].name);
		}
		exit(0);
	}

	global_lightmap_control.photon_count = g_quality_settings[quality_index].photon_count;
	global_lightmap_control.monte_carlo_theta_sample_count = g_quality_settings[quality_index].monte_carlo_sample_count;
	global_lightmap_control.monte_carlo_phi_sample_count = 2 * g_quality_settings[quality_index].monte_carlo_sample_count;
	global_lightmap_control.pixel_sample_count = g_quality_settings[quality_index].pixel_sample_count;
	global_lightmap_control.store_direct_photons = g_quality_settings[quality_index].store_direct_photons;

	c_compressed_euler_angles2d::build_table();
	game_initialize();
	tag_set_progress_callback(NULL);

	csmemset(&options, 0, sizeof(options));
	strcpy(options.map_name, scenario_name);
	options.game_mode = _game_mode_tool;

	tag_set_progress_callback(NULL);
	start_time = system_milliseconds();

	printf("i'm going to render lightmaps for %s of %s, with %d photons and %d monte carlo samples per pixel.\r\nHit control-c now if this isn't right.",
		structure_name,
		scenario_name,
		global_lightmap_control.photon_count,
		global_lightmap_control.monte_carlo_theta_sample_count == NONE ? 0 :
			global_lightmap_control.pixel_sample_count * global_lightmap_control.pixel_sample_count * global_lightmap_control.monte_carlo_phi_sample_count * global_lightmap_control.monte_carlo_theta_sample_count);

	if (main_game_load_map(1, &options))
	{
		scenario *scenario = global_scenario_get();
		bool scenario_needs_update = false;
		std::map<int, char *> lightmap_names;
		short structure_bsp_index;

		game_initialize_for_new_map(&options);
		game_create_objects();

		for (structure_bsp_index = 0; structure_bsp_index < global_scenario_get()->structure_bsp_references.count; structure_bsp_index++)
		{
			char const *name = strrchr(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.name, '\\');

			if (name)
			{
				name++;
				if (csstricmp(structure_name, "all") == 0 || csstricmp(name, structure_name) == 0)
				{
					scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
					char lightmap_name[k_lightmap_name_length];
					char bitmap_group_name[k_lightmap_name_length];
					char truecolor_bitmap_group_name[k_lightmap_name_length];
					long tag_index;

					sprintf(lightmap_name, "%s_%s_lightmap", scenario_name, name);
					sprintf(bitmap_group_name, "%s_%s_lightmap_bitmaps", scenario_name, name);
					sprintf(truecolor_bitmap_group_name, "%s_%s_lightmap_truecolor_bitmaps", scenario_name, name);

					scenario_switch_structure_bsp(structure_bsp_index);
					get_parameters_from_scenario(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference));

					if (global_structure_bsp_get()->surface_references.count == 0)
					{
						error(_error_immediate, "structure %s has no surface references\n(re-import to fix this)\n", tag_get_name(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index));
					}

					printf("starting %s...\n", tag_get_name(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index));

					tag_index = tag_loaded(BITMAP_GROUP_TAG, bitmap_group_name);
					if (tag_index != NONE)
					{
						tag_orphan(tag_index);
					}
					global_lightmap_control.bitmap_group_index = tag_new(BITMAP_GROUP_TAG, bitmap_group_name);

					tag_index = tag_loaded(BITMAP_GROUP_TAG, truecolor_bitmap_group_name);
					if (tag_index != NONE)
					{
						tag_orphan(tag_index);
					}
					global_lightmap_control.truecolor_bitmap_group_index = tag_new(BITMAP_GROUP_TAG, truecolor_bitmap_group_name);

					tag_index = tag_loaded(STRUCTURE_LIGHTMAP_TAG, lightmap_name);
					if (tag_index != NONE)
					{
						tag_orphan(tag_index);
					}
					global_lightmap_control.structure_lightmap_index = tag_new(STRUCTURE_LIGHTMAP_TAG, lightmap_name);

					if (tool_can_save_tag(global_lightmap_control.bitmap_group_index, false) &&
						tool_can_save_tag(global_lightmap_control.truecolor_bitmap_group_index, false) &&
						tool_can_save_tag(global_lightmap_control.structure_lightmap_index, false))
					{
						unsigned long datum_index;
						real_rectangle3d bounds;

						tag_block_resize(&structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index)->groups, 1);
						global_random_seed_allow_use();

						process_structure();

						progress_new("building lights");
						gather_lights();
						progress_done();

						if (!global_lightmap_control.disable_scenery)
						{
							long scenery_index;
							long scenery_count = global_scenario_get()->scenery.count;

							for (scenery_index = 0; scenery_index < scenery_count; scenery_index++)
							{
								process_scenery_object(scenery_index);
							}
						}

						if (global_lightmap_control.lights.size() == 0)
						{
							error(_error_immediate, "no lights found - no photons to cast - no light to map!\ntalk to cuban if this isn't what you expect");
						}

						assign_photon_counts();
						cast_photons();

						progress_new("setting up sample octree");
						bounds = *global_null_rectangle3d;
						for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
						{
							real_rectangle3d datum_bounds;

							if (global_lightmap_control.lightmap_data[datum_index]->get_bounds(&datum_bounds))
							{
								real_rectangle3d_enclose_rectangle(&bounds, &datum_bounds);
							}
							progress_update(datum_index, global_lightmap_control.lightmap_data.size());
						}
						global_lightmap_control.sample_octree = new c_sample_octree();
						global_lightmap_control.sample_octree->init(&bounds);
						progress_done();

						progress_new("rasterizing");
						{
							long progress = 0;
							long rasterized_pixel_count = 0;

							for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
							{
								rasterized_pixel_count += global_lightmap_control.lightmap_data[datum_index]->compute_rasterized_pixel_count();
							}
							for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
							{
								global_lightmap_control.lightmap_data[datum_index]->rasterize(&progress, rasterized_pixel_count);
							}
						}
						progress_done();

						build_final_bitmap();

						progress_new("writing out to tag");
						for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
						{
							global_lightmap_control.lightmap_data[datum_index]->write_to_tag();
							progress_update(datum_index, global_lightmap_control.lightmap_data.size());
						}
						global_lightmap_control.error_report->write_to_tag(false, &structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index)->errors);
						progress_done();

						{
							long structure_checksum = global_structure_bsp_get()->import_info_checksum;

							TAG_BLOCK_GET_ELEMENT(&structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index)->groups, 0, structure_lightmap_group)->structure_checksum = structure_checksum;
						}

						for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
						{
							delete global_lightmap_control.lightmap_data[datum_index];
							global_lightmap_control.lightmap_data[datum_index] = NULL;
						}

						global_random_seed_disallow_use();

						tag_save(global_lightmap_control.truecolor_bitmap_group_index);
						tag_save(global_lightmap_control.bitmap_group_index);
						{
							structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index)->groups, 0, structure_lightmap_group);

							tag_reference_set(&group->bitmap_group, BITMAP_GROUP_TAG, bitmap_group_name);
						}
						tag_save(global_lightmap_control.structure_lightmap_index);
						success = true;

						if (strcmp(lightmap_name, reference->structure_lightmap.name) != 0)
						{
							scenario_needs_update = true;
							lightmap_names[structure_bsp_index] = (char *)match_malloc(THIS_FILE, 602, k_lightmap_name_length);
							strcpy(lightmap_names[structure_bsp_index], lightmap_name);
						}
					}
					else
					{
						error(_error_silent, "### ERROR : lightmap/lightmap bitmap tags can't be saved!");
					}
				}
			}
		}

		if (scenario_needs_update)
		{
			if (tool_can_save_tag(global_scenario_index, true))
			{
				long scenario_index;
				tag_block *structure_bsp_references;

				tag_orphan(global_scenario_index);
				scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_name, 0);
				scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
				structure_bsp_references = &scenario->structure_bsp_references;

				for (structure_bsp_index = 0; structure_bsp_index < structure_bsp_references->count; structure_bsp_index++)
				{
					if (lightmap_names.find(structure_bsp_index) != lightmap_names.end())
					{
						scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

						tag_reference_set(&reference->structure_lightmap, STRUCTURE_LIGHTMAP_TAG, lightmap_names[structure_bsp_index]);
						match_free(THIS_FILE, 627, lightmap_names[structure_bsp_index]);
					}
				}

				tag_save(scenario_index);
			}
			else
			{
				error(_error_silent, "###WARN: scenario is not writable and has bad lightmap references!");
				error(_error_silent, "###WARN: set the tag references in the scenario or lightmaps won't show up");
			}
		}
	}

	end_time = system_milliseconds();
	if (success)
	{
		long seconds = (end_time - start_time) / 1000;
		long minutes = seconds / 60;
		long hours = minutes / 60;

		printf("done! took %.2d:%.2d:%.2d\n(hours:minutes:seconds)\n", hours, minutes - hours * 60, seconds - minutes * 60);
	}
}

void compute_incident_radiosity_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d *incident_direction, real *incident_intensity)
{
	global_lightmap_control.photon_maps->incident_radiosity_vector(
		global_lightmap_control.radiance_estimate_search_distance,
		global_lightmap_control.radiance_estimate_minimum_photon_count,
		global_lightmap_control.radiance_estimate_photon_count,
		NONE,
		point,
		normal,
		incident_direction,
		incident_intensity);
}

static void sample_diffuse_reflectance(collision_result const *collision, unsigned long *pixel)
{
	*pixel = 0xC0C0C0;

	if (collision->type == _collision_result_structure && collision->location.leaf_index != NONE && collision->plane_designator != NONE)
	{
		long lightmap_index;
		long cluster_index;
		long part_index;
		long part_strip_index;
		long lightmap_triangle_index;
		real s;
		real t;

		if (structure_render_surface_from_point_and_leaf(&collision->point, collision->location.leaf_index, collision->plane_designator & k_bsp3d_plane_designator_index_mask, &lightmap_index, &cluster_index, &part_index, &part_strip_index, &lightmap_triangle_index, &s, &t))
		{
			short material_index = collision->material_index;

			if (material_index != NONE)
			{
				structure_collision_material const *material = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_materials, material_index, structure_collision_material);
				long bitmap_group_index = NONE;

				if (material->shader.index != NONE)
				{
					s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

					shader_get_property(&shader->parameters, shader->shader_template.index, 0, _shader_property_type_diffuse_map, &bitmap_group_index);
				}
				else if (material->old_shader.index != NONE)
				{
					shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

					if (old_shader->base.type == _shader_type_environment)
					{
						bitmap_group_index = ((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment.diffuse.base_map.index;
					}
					else
					{
						debug_break();
					}
				}

				if (bitmap_group_index != NONE)
				{
					bitmap_group const *group = bitmap_group_get(bitmap_group_index);
					bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);
					structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster);
					structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
					geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);
					word const *indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.strip_indices, part->strip_start_index + part_strip_index, word);
					bool backwards = TEST_FLAG(part_strip_index, 0);
					real_point2d texcoord;

					shade_vector2d(
						(real_vector2d const *)&TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.raw_vertices, indices[backwards ? 1 : 0], geometry_vertex)->texcoord,
						(real_vector2d const *)&TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.raw_vertices, indices[backwards ? 0 : 1], geometry_vertex)->texcoord,
						(real_vector2d const *)&TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.raw_vertices, indices[2], geometry_vertex)->texcoord,
						s,
						t,
						(real_vector2d *)&texcoord);
					*pixel = bitmap_2d_get_pixel(bitmap, &texcoord, 0.5f);
				}
			}
		}
	}
}

void indirect_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *shading_normal, real_rgb_color *radiance)
{
	real sample_scale = 1.0f / (global_lightmap_control.monte_carlo_theta_sample_count * global_lightmap_control.monte_carlo_phi_sample_count);
	long phi_index;
	long theta_index;

	*radiance = *global_real_rgb_black;

	for (phi_index = 0; phi_index < global_lightmap_control.monte_carlo_phi_sample_count; phi_index++)
	{
		for (theta_index = 0; theta_index < global_lightmap_control.monte_carlo_theta_sample_count; theta_index++)
		{
			real_point3d origin = *point;
			bool hit_sky = false;
			real_euler_angles2d angles;
			real_vector3d vector;
			real_point3d hit_point;
			real_vector3d hit_normal;
			short cluster_index;

			unit_square_to_real_euler_angles2d(
				real_random_stratified(theta_index, global_lightmap_control.monte_carlo_theta_sample_count),
				real_random_stratified(phi_index, global_lightmap_control.monte_carlo_phi_sample_count),
				&angles);
			vector_from_euler_angles_and_normal(normal, &angles, &vector);

			if (lightmap_test_vector(&origin, &vector, true, &hit_point, &hit_normal, &hit_sky, &cluster_index) && !hit_sky)
			{
				real_rgb_color sample_radiance;

				global_lightmap_control.photon_maps->radiance_estimate(
					global_lightmap_control.radiance_estimate_search_distance,
					global_lightmap_control.radiance_estimate_minimum_photon_count,
					global_lightmap_control.radiance_estimate_photon_count,
					cluster_index,
					&hit_point,
					&hit_normal,
					&sample_radiance);
				radiance->red += sample_radiance.red * sample_scale;
				radiance->green += sample_radiance.green * sample_scale;
				radiance->blue += sample_radiance.blue * sample_scale;
			}
			else if (hit_sky)
			{
				real_rgb_color sky_radiance;

				sky_radiance_along_vector(&vector, &sky_radiance);
				radiance->red += sky_radiance.red * sample_scale;
				radiance->green += sky_radiance.green * sample_scale;
				radiance->blue += sky_radiance.blue * sample_scale;
			}
		}
	}
}

static bool cast_photon(real_point3d const *point, real_vector3d const *vector, real_rgb_color const *power, c_lightmap_light *light)
{
	real_point3d photon_point = *point;
	real_vector3d photon_vector = *vector;
	bool absorbed = false;
	long bounce_count = 0;
	real_rgb_color photon_power = *power;

	while (!absorbed)
	{
		collision_result collision;
		real_point3d hit_point;
		real_vector3d hit_normal;
		bool store_photon;
		unsigned long pixel;
		real_rgb_color reflectance;
		real_rgb_color reflected_power;
		real_rgb_color stored_power;
		real survival_probability;
		real_vector3d incident_vector;
		real_euler_angles2d incident_angles;
		real_euler_angles2d normal_angles;

		if (!lightmap_test_vector_ignore_sky(&photon_point, &photon_vector, true, false, &hit_point, &hit_normal, &collision))
		{
			break;
		}

		store_photon = false;

		if (bounce_count <= k_maximum_light_visibility_bounce_count)
		{
			light->light_sees_cluster(collision.location.cluster_index);
		}

		sample_diffuse_reflectance(&collision, &pixel);
		pixel32_to_real_rgb_color(pixel, &reflectance);
		reflectance.red = global_lightmap_control.global_diffuse_reflection * reflectance.red;
		reflectance.green = global_lightmap_control.global_diffuse_reflection * reflectance.green;
		reflectance.blue = global_lightmap_control.global_diffuse_reflection * reflectance.blue;

		reflected_power.red = photon_power.red * reflectance.red;
		reflected_power.green = photon_power.green * reflectance.green;
		reflected_power.blue = photon_power.blue * reflectance.blue;
		survival_probability = normalize_photon_power(&reflected_power);

		negate_vector3d(&photon_vector, &incident_vector);
		normalize3d(&incident_vector);
		euler_angles2d_from_vector3d(&incident_angles, &incident_vector);
		euler_angles2d_from_vector3d(&normal_angles, &hit_normal);

		if (global_lightmap_control.store_direct_photons)
		{
			stored_power = photon_power;
			store_photon = global_lightmap_control.current_light->m_casts_direct_light || bounce_count != 0;
		}

		if (real_random() < MIN(survival_probability, k_maximum_photon_survival_probability))
		{
			real_vector3d reflected_vector;
			real_euler_angles2d reflected_angles;

			random_diffuse_vector(&hit_normal, &reflected_vector);
			normalize3d(&reflected_vector);
			euler_angles2d_from_vector3d(&reflected_angles, &reflected_vector);

			photon_point = hit_point;
			photon_vector = reflected_vector;

			if (!global_lightmap_control.store_direct_photons)
			{
				stored_power = reflected_power;
				store_photon = true;
			}
		}
		else
		{
			absorbed = true;
		}

		if (store_photon)
		{
			global_lightmap_control.photon_maps->add_photon(&hit_point, &incident_angles, &normal_angles, &stored_power, (byte)bounce_count, collision.location.cluster_index);
		}

		photon_power = reflected_power;
		bounce_count++;
	}

	return bounce_count > 0;
}

static void cast_photons()
{
	long light_count = global_lightmap_control.lights.size();
	long total_photon_count = 0;
	long light_index;

	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = global_lightmap_control.lights[light_index];
		long cast_count = 0;
		long photon_count = light->m_photon_count;
		long photon_index;
		char description[256];

		global_lightmap_control.current_light = light;
		csnzprintf(description, sizeof(description), "casting photons (light %d of %d)", light_index, light_count);
		progress_new(description);

		for (photon_index = 0; photon_index < photon_count; photon_index++)
		{
			real_point3d point;
			real_vector3d direction;
			real_rgb_color power;

			progress_update(total_photon_count, global_lightmap_control.photon_count);

			if (light->get_random_cast_info(&point, &direction, &power))
			{
				cast_photon(&point, &direction, &power, light);
				cast_count++;
				total_photon_count++;
			}
		}

		progress_done();
		error_report_location(_error_report_type_silent, THIS_FILE, 976)(global_lightmap_control.error_report, "light photon casting", "light %d got %d photons and cast %d successfully", light_index, photon_count, cast_count);
		global_lightmap_control.current_light = NULL;
	}

	error_report_location(_error_report_type_silent, THIS_FILE, 982)(global_lightmap_control.error_report, "total photon casting", "total %d lights with %d photons, cast %d successfully", light_count, global_lightmap_control.photon_count, total_photon_count);
	global_lightmap_control.photon_maps->balance();
}

void compute_dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_rgb_color *radiance)
{
	long light_count = global_lightmap_control.lights.size();
	long light_index;

	*radiance = *global_real_rgb_black;

	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = global_lightmap_control.lights[light_index];

		if (light->m_casts_dynamic_direct_light)
		{
			real_rgb_color light_radiance;

			light->dynamic_direct_radiance_at_point(point, normal, normal, NONE, &light_radiance);
			radiance->red += light_radiance.red;
			radiance->green += light_radiance.green;
			radiance->blue += light_radiance.blue;
		}
	}

	radiance->red = global_lightmap_control.global_diffuse_reflection * radiance->red;
	radiance->green = global_lightmap_control.global_diffuse_reflection * radiance->green;
	radiance->blue = global_lightmap_control.global_diffuse_reflection * radiance->blue;
}

void compute_light_value(real_point3d const *point, real_vector3d const *normal, real_vector3d const *shading_normal, real_rgb_color *color)
{
	real_rgb_color out_radiance = *global_real_rgb_black;
	real pixel_size = 1.0f / (global_lightmap_control.pixel_sample_count * global_lightmap_control.luminels_per_world_unit);
	real_rgb_color sample_radiance;

	if (global_lightmap_control.sample_octree->query_sample(point, normal, pixel_size * 0.33f, &sample_radiance))
	{
		out_radiance = sample_radiance;
	}
	else
	{
		if (global_lightmap_control.monte_carlo_theta_sample_count >= 0)
		{
			long light_count = global_lightmap_control.lights.size();
			long light_index;

			for (light_index = 0; light_index < light_count; light_index++)
			{
				c_lightmap_light *light = global_lightmap_control.lights[light_index];

				if (light->m_casts_direct_light)
				{
					real_rgb_color direct_radiance;

					light->direct_radiance_at_point(point, normal, shading_normal, NONE, &direct_radiance);
					out_radiance.red += global_lightmap_control.global_diffuse_reflection * direct_radiance.red;
					out_radiance.green += global_lightmap_control.global_diffuse_reflection * direct_radiance.green;
					out_radiance.blue += global_lightmap_control.global_diffuse_reflection * direct_radiance.blue;
				}
			}

			if (global_lightmap_control.monte_carlo_theta_sample_count > 0)
			{
				real_rgb_color incoming_radiance;

				indirect_radiance_estimate(point, normal, shading_normal, &incoming_radiance);
				out_radiance.red += global_lightmap_control.global_diffuse_reflection * incoming_radiance.red;
				out_radiance.green += global_lightmap_control.global_diffuse_reflection * incoming_radiance.green;
				out_radiance.blue += global_lightmap_control.global_diffuse_reflection * incoming_radiance.blue;
			}
		}
		else
		{
			real_rgb_color photon_radiance;

			global_lightmap_control.photon_maps->radiance_estimate(
				global_lightmap_control.radiance_estimate_search_distance,
				global_lightmap_control.radiance_estimate_minimum_photon_count,
				global_lightmap_control.radiance_estimate_photon_count,
				NONE,
				point,
				normal,
				&photon_radiance);
			out_radiance.red = global_lightmap_control.global_diffuse_reflection * photon_radiance.red;
			out_radiance.green = global_lightmap_control.global_diffuse_reflection * photon_radiance.green;
			out_radiance.blue = global_lightmap_control.global_diffuse_reflection * photon_radiance.blue;
		}

		global_lightmap_control.sample_octree->add_sample(point, normal, &out_radiance);
	}

	radiance_to_color(&out_radiance, color);
}

static void gather_lights()
{
	if (!global_lightmap_control.disable_scenario_lights)
	{
		long light_index;

		for (light_index = lights_iterate_first_index(); light_index != NONE; light_index = lights_iterate_next_index(light_index))
		{
			point_light const *scenario_light = light_get(light_index);

			if (scenario_light->scenario_light_index != NONE ||
				(scenario_light->object_index != NONE && object_get(scenario_light->object_index)->object.type == _object_type_scenery))
			{
				c_point_light_lightmap_light *light = new c_point_light_lightmap_light();

				global_lightmap_control.lights.push_back(light);
				if (!light->submit_scenario_light(light_index))
				{
					global_lightmap_control.lights.pop_back();
					delete light;
				}
			}
		}
	}

	if (global_scenario_get()->sky_references.count != 0)
	{
		if (global_scenario_get()->sky_references.count > 1)
		{
			match_report_warning(THIS_FILE, 1148)(global_lightmap_control.error_report, "lightmaps only support one sky, using sky 0 to cast photons", "");
		}
		process_sky(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->sky_references, 0, tag_reference)->index);
	}
}

void assign_photon_counts()
{
	long light_count = global_lightmap_control.lights.size();
	long light_index;
	real total_power = 0.0f;

	for (light_index = 0; light_index < light_count; light_index++)
	{
		total_power += global_lightmap_control.lights[light_index]->m_power;
	}

	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = global_lightmap_control.lights[light_index];

		real power_fraction = 1.0f / total_power * light->m_power;

		light->m_photon_count = (long)MAX(power_fraction * global_lightmap_control.photon_count, (real)global_lightmap_control.minimum_photon_count_per_light);
		error_report_location(_error_report_type_silent, THIS_FILE, 1240)(global_lightmap_control.error_report, "light generation", "light %d gets %d photons\n", light_index, light->m_photon_count);
	}

	global_lightmap_control.power_per_photon = total_power / global_lightmap_control.photon_count;
}

static void build_final_bitmap()
{
	bitmap_group *source_bitmap_group = bitmap_group_get(global_lightmap_control.truecolor_bitmap_group_index);
	bitmap_group *destination_bitmap_group = bitmap_group_get(global_lightmap_control.bitmap_group_index);
	long bitmap_count = source_bitmap_group->bitmaps.count;
	long bitmap_index;
	unsigned long datum_index;

	for (bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&source_bitmap_group->bitmaps, bitmap_index, bitmap_data);
		long output_data_index = bitmap_group_add_bitmap(destination_bitmap_group, bitmap->width, bitmap->height, 1, _bitmap_type_2d, _bitmap_format_p8, 0);

		match_assert(THIS_FILE, 1297, output_data_index==bitmap_index);
	}

	for (datum_index = 0; datum_index < global_lightmap_control.lightmap_data.size(); datum_index++)
	{
		c_lightmap_datum *datum = global_lightmap_control.lightmap_data[datum_index];

		if (datum->has_texture())
		{
			datum->convert_texture(source_bitmap_group, destination_bitmap_group, _bitmap_format_p8);
		}
	}
}
