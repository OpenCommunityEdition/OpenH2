/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "visibility/visibility.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\object_lights.cpp"

#define _one_over_root2 0.70710677f

static long const k_vertices_per_quadrilateral_count = 4;

enum
{
	MAXIMUM_LIGHTS_PER_POINT = 2,
	NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS = 4
};

/* ---------- types */

struct lights_game_globals_definition
{
	bool render_lights;
	byte pad[3];
};

/* ---------- prototypes */

static long light_place(long scenario_light_index, bool create_lightmap_lights);
static long light_new_from_scenario(long definition_index, long scenario_light_index, bool create_lightmap_lights, s_scenario_light const *scenario_light_object);
static void light_update_state(long light_index);
static void light_submit_lens_flares(long light_index);
static void lights_submit_cluster_lens_flares(long cluster_index);
static void find_point_lights_for_object_in_cluster(long object_index, long cluster_index, real_point3d const *point, real radius, long *light_indices, real *light_brightness, real *light_attenuations, long *light_count, long maximum_count);
static real light_attenuation(real radius, real distance);
static void brighten_real_rgb_color(real_rgb_color *color, real fraction);
static void light_update_bounding_sphere(long light_index);
static void lightmap_sample_debug_spray_proc(collision_result *collision, void *userdata);

/* ---------- globals */

static real const k_light_illumination_fade_distances[k_number_of_light_distance_fadings] = { 20.0f, 15.0f, 12.0f, 9.0f, 5.0f };
static real const k_light_shadow_fade_distances[k_number_of_light_distance_fadings] = { 10.0f, 8.0f, 6.0f, 4.0f, 2.0f };

static render_radiosity const default_radiosity =
{
	{ -0.577f, -0.577f, 0.577f },
	{ 0.0f, 0.0f, 1.0f },
	0x004D4D4D,
	0x005C5C5C,
	0x00000000
};

render_lighting const default_object_lighting =
{
	{ 0.2f, 0.2f, 0.2f },
	2,
	{ 0, 0 },
	{
		{ { 1.0f, 1.0f, 1.0f }, { -0.577f, -0.577f, -0.577f } },
		{ { 0.4f, 0.4f, 0.5f }, { 0.0f, 0.0f, 1.0f } }
	},
	{ 0.0f, 0.0f, -1.0f },
	{ 0.0f, 0.0f, 0.0f }
};

static real_vector3d const lightmap_sample_raycast_down = { 0.0f, 0.0f, -10.0f };

static real_vector3d const lightmap_sample_raycast_sideways[NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS] =
{
	{ -10.0f, 0.0f, 0.0f },
	{ 10.0f, 0.0f, 0.0f },
	{ 0.0f, -10.0f, 0.0f },
	{ 0.0f, 10.0f, 0.0f }
};

real object_light_ambient_base = 0.03f;
real object_light_distant_light_base = 0.5f / 255.0f;
real object_light_ambient_scale = 0.8f;
real object_light_secondary_scale = 2.0f;
real object_light_secondary_direction_lerp = 0.5f;
real object_light_accuracy_lower_bound = 0.05f;
real object_light_accuracy_upper_bound = 0.95f;
real object_light_accuracy_exponent = 0.5f;
bool object_light_interpolate = true;
real_rgb_color object_light_fake_sun_color = { 0.4f, 0.4f, 0.36f };

bool debug_object_lights;
bool debug_lightmap_sampling;
bool object_light_debug_local_light_basis;
struct
{
	bool marker_initialized;
	long marker;
} lights_globals;
cluster_partition light_cluster_partition;
s_data_array *light_data;
lights_game_globals_definition *lights_game_globals;

/* ---------- inline code */

inline bool sample_lightmap(structure_cluster const *cluster, structure_cluster_data const *cluster_data, structure_lightmap_section const *lightmap_section, structure_lightmap_section_data const *lightmap_section_data, bitmap_data const *bitmap, long triangle_index, real s, real t, real_rgb_color *lightmap_sample, real *fake_sun)
{
	bool sampled = true;
	real_point2d triangle_lightmap_uvs[3];
	real_point2d lightmap_uv;
	pixel32 lightmap_pixel;

	match_assert(THIS_FILE, 114, lightmap_sample);
	match_assert(THIS_FILE, 115, fake_sun);

	*lightmap_sample = *global_real_rgb_white;
	*fake_sun = 0.0f;

	match_assert(THIS_FILE, 123, lightmap_section);

	if (triangle_index >= 0 && triangle_index * 3 + 2 < lightmap_section_data->raw_indices.count)
	{
		word const *indices = TAG_BLOCK_GET_ELEMENT(&lightmap_section_data->raw_indices, triangle_index * 3, word);

		sampled = sampled && rasterizer_debug_get_cluster_lightmap_texture_coordinate(cluster, cluster_data, indices[0], &triangle_lightmap_uvs[0]);
		sampled = sampled && rasterizer_debug_get_cluster_lightmap_texture_coordinate(cluster, cluster_data, indices[1], &triangle_lightmap_uvs[1]);
		sampled = sampled && rasterizer_debug_get_cluster_lightmap_texture_coordinate(cluster, cluster_data, indices[2], &triangle_lightmap_uvs[2]);
	}
	else
	{
		match_vwarn(THIS_FILE, 135, false, "### FATAL ERROR sample_lightmap: lightmap triangle index out of bounds");
		sampled = false;
	}

	if (sampled)
	{
		shade_vector2d((real_vector2d const *)&triangle_lightmap_uvs[0], (real_vector2d const *)&triangle_lightmap_uvs[1], (real_vector2d const *)&triangle_lightmap_uvs[2], s, t, (real_vector2d *)&lightmap_uv);
		lightmap_pixel = bitmap_2d_get_pixel(bitmap, &lightmap_uv, 1.0f);
		if (bitmap->format == _bitmap_format_p8)
		{
			lightmap_pixel = rasterizer_sample_hack_palette(lightmap_section->hack_palette_index, lightmap_pixel);
		}
		pixel32_to_real_rgb_color(lightmap_pixel, lightmap_sample);
		if (lightmap_pixel >> 24)
		{
			*fake_sun = 1.0f;
		}
	}

	return sampled;
}

inline void sample_diffuse_texture(structure_cluster const *cluster, structure_cluster_data const *cluster_data, bitmap_data const *bitmap, long part_index, long strip_index, real s, real t, real_rgb_color *diffuse_sample)
{
	real_point2d triangle_diffuse_uvs[3];
	real_point2d diffuse_uv;
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);
	byte reverse_winding = strip_index & 1;
	word const *indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.strip_indices, strip_index + part->strip_start_index, word);

	*diffuse_sample = global_real_argb_white->rgb;

	rasterizer_debug_get_cluster_texture_coordinate(cluster, cluster_data, indices[reverse_winding ? 1 : 0], &triangle_diffuse_uvs[0]);
	rasterizer_debug_get_cluster_texture_coordinate(cluster, cluster_data, indices[reverse_winding ? 0 : 1], &triangle_diffuse_uvs[1]);
	rasterizer_debug_get_cluster_texture_coordinate(cluster, cluster_data, indices[2], &triangle_diffuse_uvs[2]);
	shade_vector2d((real_vector2d const *)&triangle_diffuse_uvs[0], (real_vector2d const *)&triangle_diffuse_uvs[1], (real_vector2d const *)&triangle_diffuse_uvs[2], s, t, (real_vector2d *)&diffuse_uv);
	pixel32_to_real_rgb_color(bitmap_2d_get_pixel(bitmap, &diffuse_uv, 0.3f), diffuse_sample);
}

/* ---------- code */

void lights_initialize(void)
{
	light_data = game_state_data_new("lights", MAXIMUM_LIGHTS_PER_MAP, sizeof(point_light));
	lights_game_globals = (lights_game_globals_definition *)game_state_malloc("lights globals", NULL, sizeof(lights_game_globals_definition));
	match_assert(THIS_FILE, 196, light_data);
	match_assert(THIS_FILE, 197, lights_game_globals);

	lights_game_globals->render_lights = true;

	if (light_data != NULL)
	{
		cluster_partition_new(&light_cluster_partition, "light");
	}
	else
	{
		error(_error_silent, "couldn't allocate memory for object lights.");
	}
}

void lights_dispose(void)
{
	cluster_partition_delete(&light_cluster_partition);
}

void lights_initialize_for_new_map(void)
{
	data_make_valid(light_data);
	lights_game_globals->render_lights = true;
	cluster_partition_make_valid(&light_cluster_partition);
}

void lights_dispose_from_old_map(void)
{
	data_make_invalid(light_data);
	cluster_partition_make_invalid(&light_cluster_partition);
}

s_data_array *lights_get_data_array(void)
{
	match_assert(THIS_FILE, 244, light_data);
	match_assert(THIS_FILE, 245, light_data->valid);

	return light_data;
}

void lights_initialize_for_new_structure_bsp(void)
{
	long light_index;

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		point_light const *light = light_get(light_index);

		if (light->object_index != NONE)
		{
			/* its object connects it */
		}
		else
		{
			light_reconnect_to_map(light_index);
		}
	}
}

void lights_dispose_from_old_structure_bsp(void)
{
	long light_index;

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		point_light const *light = light_get(light_index);

		if (light->object_index != NONE)
		{
			/* its object disconnects it */
		}
		else
		{
			light_disconnect_from_map(light_index);
		}
	}
}

bool lights_enable(bool enable)
{
	lights_game_globals->render_lights = enable;

	return enable;
}

long light_new_attached(long definition_index, long object_index, short object_attachment_index, short object_function_index, short object_change_color_index)
{
	light_definition const *light_definition = light_definition_get(definition_index);
	long light_index = NONE;
	bool place_lightmap_lights = game_mode_get() == _game_mode_tool;
	bool light_is_lightmap_only = light_definition->radiosity.default_lightmap_setting == _light_default_lightmap_setting_static;

	match_assert(THIS_FILE, 313, object_function_index==NONE || (object_function_index>=0 && object_function_index<NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS));
	match_assert(THIS_FILE, 314, object_change_color_index==NONE || (object_change_color_index>=0 && object_change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS));

	if (TEST_FLAG(light_definition->flags, _light_no_illumination_bit) && light_definition->lens_flare.index == NONE)
	{
		/* it does nothing */
	}
	else if (!place_lightmap_lights && light_is_lightmap_only)
	{
		/* it is in the lightmaps already */
	}
	else
	{
		light_index = datum_new(light_data);
		if (light_index != NONE)
		{
			point_light *light = light_get(light_index);

			light->flags = 0;
			light->definition_index = definition_index;
			light->creation_time = NONE;
			light->scenario_light_index = NONE;
			light->object_index = object_index;
			light->object_attachment_index = object_attachment_index;
			light->object_function_index = object_function_index;
			light->object_change_color_index = object_change_color_index;
			light->node_index = NONE;
			light->state.current_scale = 1.0f;
			light->state.maximum_scale = 1.0f;
			SET_FLAG(light->flags, _point_light_dynamic_bit, !TEST_FLAG(light_definition->flags, _light_no_illumination_bit));
			SET_FLAG(light->flags, _point_light_connects_to_map_bit, true);
			SET_FLAG(light->flags, _point_light_has_duration_bit, false);
			light->first_cluster_reference_index = NONE;

			if (objects_can_connect_to_map())
			{
				light_reconnect_to_map(light_index);
			}

			light->marker = lights_globals.marker - 1;
			light->precomputed_structure_visibility_block_index = NONE;
		}
	}

	return light_index;
}

long light_new_unattached(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale)
{
	long light_index = datum_new(light_data);

	if (light_index != NONE)
	{
		point_light *light = light_get(light_index);
		light_definition const *definition = light_definition_get(definition_index);

		light->flags = 0;
		light->definition_index = definition_index;
		light->creation_time = game_time_get();
		light->scenario_light_index = NONE;
		light->object_index = object_index;
		light->object_attachment_index = NONE;
		light->object_function_index = NONE;
		light->object_change_color_index = NONE;
		light->state.current_scale = scale;
		light->state.maximum_scale = scale;
		SET_FLAG(light->flags, _point_light_dynamic_bit, true);
		SET_FLAG(light->flags, _point_light_connects_to_map_bit, true);
		SET_FLAG(light->flags, _point_light_has_duration_bit, definition->effect.duration > 0.0f);
		light->first_cluster_reference_index = NONE;

		if (object_index == NONE)
		{
			match_assert(THIS_FILE, 400, node_index == NONE);

			light->state.position = *position;
			point_from_line3d(position, forward, 1.0f, &light->state.target_position);
			light->state.forward = *forward;
			light->state.up = *up;
			light->node_index = NONE;
		}
		else
		{
			match_assert(THIS_FILE, 410, node_index != NONE);

			light->node_index = node_index;
			light->node_relative_position = *position;
			light->node_relative_forward = *forward;
			light->node_relative_up = *up;
		}

		if (objects_can_connect_to_map())
		{
			light_reconnect_to_map(light_index);
		}

		light->marker = lights_globals.marker - 1;
		light->precomputed_structure_visibility_block_index = NONE;
	}

	return light_index;
}

void light_delete(long light_index)
{
	point_light *light = light_get(light_index);

	cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
	datum_delete(light_data, light_index);
}

bool light_update_from_scenario(long scenario_light_index)
{
	long light_index = NONE;
	c_data_iterator<point_light> point_light_iterator;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		point_light const *light = point_light_iterator.get_datum();

		if (light->scenario_light_index == scenario_light_index)
		{
			light_delete(point_light_iterator.get_index());
		}
	}

	light_index = light_place(scenario_light_index, false);

	return light_index != NONE;
}

void light_deleted_from_scenario(long scenario_light_index)
{
	long deleted_light_index;
	c_data_iterator<point_light> point_light_iterator;

	point_light_iterator.begin(light_data);
	deleted_light_index = NONE;
	while (point_light_iterator.next())
	{
		point_light *light = point_light_iterator.get_datum();

		if (light->scenario_light_index == scenario_light_index)
		{
			deleted_light_index = point_light_iterator.get_index();
		}
		else if (light->scenario_light_index > scenario_light_index)
		{
			light->scenario_light_index--;
		}
	}

	if (deleted_light_index != NONE)
	{
		light_delete(deleted_light_index);
	}
}

static long light_place(long scenario_light_index, bool create_lightmap_lights)
{
	scenario *current_scenario = global_scenario_get();
	s_scenario_light const *scenario_light_object = TAG_BLOCK_GET_ELEMENT(&current_scenario->lights, scenario_light_index, s_scenario_light const);
	long light_index = NONE;

	if (scenario_light_object->header.palette_entry_index != NONE)
	{
		scenario_object_palette_entry const *palette_entry = TAG_BLOCK_GET_ELEMENT(&current_scenario->lights_palette, scenario_light_object->header.palette_entry_index, scenario_object_palette_entry const);

		if (palette_entry->reference.index != NONE)
		{
			light_index = light_new_from_scenario(palette_entry->reference.index, scenario_light_index, create_lightmap_lights, scenario_light_object);
		}
	}

	return light_index;
}

static long light_new_from_scenario(long definition_index, long scenario_light_index, bool create_lightmap_lights, s_scenario_light const *scenario_light_object)
{
	light_definition const *definition = light_definition_get(definition_index);
	long light_index = NONE;
	bool place_light = true;

	if (TEST_FLAG(definition->flags, _light_no_illumination_bit))
	{
		place_light = false;
	}
	else if (scenario_light_object->light.lightmap_type == _scenario_light_lightmap_type_static && !create_lightmap_lights)
	{
		place_light = false;
	}

	if (definition->lens_flare.index != NONE)
	{
		place_light = true;
	}

	match_assert(THIS_FILE, 457, scenario_light_index != NONE);

	if (place_light)
	{
		point_light *light;

		light_index = datum_new(light_data);
		if (light_index != NONE)
		{
			light_geometry geometry;
			real_vector3d target_vector;
			real target_distance;

			light = light_get(light_index);
			light->flags = 0;
			light->definition_index = definition_index;
			light->creation_time = NONE;
			light->scenario_light_index = scenario_light_index;
			light->object_index = NONE;
			light->node_index = NONE;
			light->object_attachment_index = NONE;
			light->object_function_index = NONE;
			light->object_change_color_index = NONE;
			light->state.current_scale = 1.0f;
			light->state.maximum_scale = 1.0f;
			SET_FLAG(light->flags, _point_light_dynamic_bit, true);
			SET_FLAG(light->flags, _point_light_connects_to_map_bit, true);
			SET_FLAG(light->flags, _point_light_uses_ray_stepping_bit, true);
			SET_FLAG(light->flags, _point_light_has_duration_bit, false);
			light->first_cluster_reference_index = NONE;

			light_get_geometry(light_index, &geometry);
			{
				real_matrix4x3 matrix;

				matrix4x3_rotation_from_angles(&matrix, scenario_light_object->object.rotation.yaw, scenario_light_object->object.rotation.pitch, scenario_light_object->object.rotation.roll);
				light->state.position = scenario_light_object->object.position;
				light->state.forward = matrix.up;
				light->state.up = matrix.left;

				vector_from_points3d(&scenario_light_object->object.position, &scenario_light_object->light.target_point, &target_vector);
				if (normalize3d(&target_vector) == 0.0f)
				{
					target_vector = light->state.forward;
				}
				else if (!light_type_is_spherical(geometry.geometry_type) && dot_product3d(&target_vector, &light->state.forward) < 0.5f)
				{
					target_vector = light->state.forward;
				}

				if (light_type_is_spherical(geometry.geometry_type))
				{
					target_distance = MAX(geometry.spherical.diffuse_radius, geometry.spherical.specular_radius);
				}
				else
				{
					target_distance = dot_product3d(&light->state.forward, &target_vector) * geometry.frustum.cutoff_distance;
				}
			}
			point_from_line3d(&light->state.position, &target_vector, target_distance, &light->state.target_position);

			/* keeps a light that casts shadows out of the surface it is on */
			if (!TEST_FLAG(definition->flags, _light_no_illumination_bit) && !TEST_FLAG(definition->flags, _light_no_shadow_bit))
			{
				point_from_line3d(&light->state.position, &target_vector, 0.001f, &light->state.position);
			}

			if (objects_can_connect_to_map())
			{
				light_reconnect_to_map(light_index);
			}

			light->marker = lights_globals.marker - 1;
			light->precomputed_structure_visibility_block_index = NONE;
		}
	}

	return light_index;
}

void lights_place(long game_mode)
{
	scenario *scenario = global_scenario_get();
	bool create_lightmap_lights = game_mode == _game_mode_tool;
	long scenario_light_index;

	for (scenario_light_index = 0; scenario_light_index < scenario->lights.count; scenario_light_index++)
	{
		light_place(scenario_light_index, create_lightmap_lights);
	}
}

real light_get_fade_distance_value(real_point3d const *center, real radius, long light_definition_fade_setting, real fade_range, real const *fade_distances)
{
	real fade_value = 1.0f;
	real_vector3d eye_to_light;
	real distance;
	real fade_distance;

	match_assert(THIS_FILE, 698, fade_distances);
	match_assert(THIS_FILE, 699, light_definition_fade_setting>=0 && light_definition_fade_setting<k_number_of_light_distance_fadings);

	fade_distance = fade_distances[light_definition_fade_setting];
	vector_from_points3d(&render.camera.position, center, &eye_to_light);
	distance = magnitude3d(&eye_to_light);
	distance -= radius;
	if (distance < 0.0f)
	{
		distance = 0.0f;
	}

	if (distance > fade_distance && distance < fade_distance + fade_range)
	{
		fade_value = (fade_range - (distance - fade_distance)) / fade_range;
		fade_value = PIN(fade_value, 0.0f, 1.0f);
	}
	else if (distance >= fade_distance)
	{
		fade_value = 0.0f;
	}

	return fade_value;
}

void lights_update(void)
{
	long light_index;
	long game_time = game_time_get();

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		point_light *light = light_get(light_index);
		light_definition const *light_definition = light_definition_get(light->definition_index);

		light->rasterizer_light_index = NONE;

		if (light->object_index != NONE && !object_try_and_get(light->object_index))
		{
			light_delete(light_index);
			continue;
		}

		if (TEST_FLAG(light->flags, _point_light_connected_to_map_bit))
		{
			light_update_state(light_index);

			if (light->location.cluster_index == NONE)
			{
				light_geometry geometry;

				if (light_build_render_geometry(light_index, &geometry, true))
				{
					SET_FLAG(light->flags, _point_light_connected_to_map_bit, false);
					light_reconnect_to_map(light_index);

					if (light->location.cluster_index == NONE && TEST_FLAG(light_definition->flags, _light_force_inside_world_bit))
					{
						render_debug_light(_debug_light_outside_map, light_index, &light->state, light_definition, &geometry);
					}
				}
			}
		}

		if (TEST_FLAG(light->flags, _point_light_has_duration_bit) && (real)(game_time - light->creation_time) > light_definition->effect.duration)
		{
			light_delete(light_index);
		}
	}

	if (debug_lightmap_sampling)
	{
		render_debug_spray(lightmap_sample_debug_spray_proc, FLAG(_collision_test_structure_bit), 20, 20, NULL);
	}
}

static void light_update_state(long light_index)
{
	point_light *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);
	object_datum const *object = NULL;
	bool attached_to_first_person_weapon = false;

	if (light->object_index != NONE)
	{
		object = object_get(light->object_index);
	}

	if (object)
	{
		if (TEST_FLAG(light_definition->flags, _light_is_first_person_flashlight_bit))
		{
			first_person_weapon_center_flashlight(light->object_index, &light->state.position, &light->state.forward, &light->state.up);
			attached_to_first_person_weapon = true;
		}
		else if (object->object.type == _object_type_weapon && object->object.parent_object_index != NONE)
		{
			attached_to_first_person_weapon = first_person_weapon_adjust_light(light->object_index, object_get_attachment_marker_name(light->object_index, light->object_attachment_index), &light->state.position, &light->state.forward, &light->state.up);
		}

		match_assert(THIS_FILE, 757, TEST_FLAG(light->flags, _point_light_connected_to_map_bit));
		light_disconnect_from_map(light_index);
		light_reconnect_to_map(light_index);
	}

	SET_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit, attached_to_first_person_weapon);

	if (light->object_attachment_index != NONE)
	{
		real_rgb_color change_color = *global_real_rgb_white;
		real_argb_color argb_diffuse_lower_bound;
		real_argb_color argb_diffuse_upper_bound;
		real_argb_color argb_specular_lower_bound;
		real_argb_color argb_specular_upper_bound;

		argb_diffuse_lower_bound.rgb = light_definition->color.diffuse_lower_bound;
		argb_diffuse_upper_bound.rgb = light_definition->color.diffuse_upper_bound;
		argb_diffuse_lower_bound.alpha = argb_diffuse_upper_bound.alpha = 1.0f;
		argb_specular_lower_bound.rgb = light_definition->color.specular_lower_bound;
		argb_specular_upper_bound.rgb = light_definition->color.specular_upper_bound;
		argb_specular_lower_bound.alpha = argb_specular_upper_bound.alpha = 1.0f;

		match_assert(THIS_FILE, 783, object);
		object_get_function_value(light->object_index, light->object_function_index, &light->state.current_scale);
		if (light->object_change_color_index != NONE)
		{
			match_assert(THIS_FILE, 787, light->object_change_color_index>=0 && light->object_change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS);
			change_color = object->object.outgoing_change_colors[light->object_change_color_index];
		}
		rgb_colors_interpolate_and_scale(&light->state.diffuse_color, light_definition->color.interpolation_flags, &argb_diffuse_lower_bound, &argb_diffuse_upper_bound, &change_color, light->state.current_scale);
		rgb_colors_interpolate_and_scale(&light->state.specular_color, light_definition->color.interpolation_flags, &argb_specular_lower_bound, &argb_specular_upper_bound, &change_color, light->state.current_scale);
		scalars_interpolate(light_definition->color.brightness_lower_bound, light_definition->color.brightness_upper_bound, light->state.current_scale, &light->state.brightness);
		scalars_interpolate(light_definition->color.bloom_lower_bound, light_definition->color.bloom_upper_bound, light->state.current_scale, &light->state.bloom);
	}
	else if (TEST_FLAG(light->flags, _point_light_has_duration_bit))
	{
		real elapsed_fraction = (real)(game_time_get() - light->creation_time) / light_definition->effect.duration;

		light->state.current_scale = (1.0f - transition_function_evaluate(light_definition->effect.falloff_function, elapsed_fraction)) * light->state.maximum_scale;
		rgb_colors_interpolate(&light->state.diffuse_color, light_definition->color.interpolation_flags, &light_definition->color.diffuse_lower_bound, &light_definition->color.diffuse_upper_bound, light->state.current_scale);
		rgb_colors_interpolate(&light->state.specular_color, light_definition->color.interpolation_flags, &light_definition->color.specular_lower_bound, &light_definition->color.specular_upper_bound, light->state.current_scale);
		scalars_interpolate(light_definition->color.brightness_lower_bound, light_definition->color.brightness_upper_bound, light->state.current_scale, &light->state.brightness);
		scalars_interpolate(light_definition->color.bloom_lower_bound, light_definition->color.bloom_upper_bound, light->state.current_scale, &light->state.bloom);
	}
	else
	{
		light->state.current_scale = light->state.maximum_scale;
		light->state.diffuse_color = light_definition->color.diffuse_upper_bound;
		light->state.specular_color = light_definition->color.specular_upper_bound;
		light->state.brightness = light_definition->color.brightness_upper_bound;
		light->state.bloom = light_definition->color.bloom_upper_bound;
	}

	light->state.fade = 0.0f;
	if (object)
	{
		long parent_object_index = object_get_ultimate_parent(light->object_index);

		if (TEST_MASK(FLAG(object_get(parent_object_index)->object.type), _object_mask_unit))
		{
			unit_datum const *unit = unit_get(parent_object_index);

			if (unit->unit.active_camouflage > 0.0f && !TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_dont_fade_active_camouflage_bit))
			{
				real one_minus_fade;

				light->state.fade = PIN(unit->unit.active_camouflage, 0.0f, 1.0f);
				one_minus_fade = 1.0f - light->state.fade;
				light->state.diffuse_color.red *= one_minus_fade;
				light->state.diffuse_color.green *= one_minus_fade;
				light->state.diffuse_color.blue *= one_minus_fade;
				light->state.specular_color.red *= one_minus_fade;
				light->state.specular_color.green *= one_minus_fade;
				light->state.specular_color.blue *= one_minus_fade;
			}
		}
	}

	light->state.diffuse_color.red = PIN(light->state.diffuse_color.red, 0.0f, 1.0f);
	light->state.diffuse_color.green = PIN(light->state.diffuse_color.green, 0.0f, 1.0f);
	light->state.diffuse_color.blue = PIN(light->state.diffuse_color.blue, 0.0f, 1.0f);
	light->state.specular_color.red = PIN(light->state.specular_color.red, 0.0f, 1.0f);
	light->state.specular_color.green = PIN(light->state.specular_color.green, 0.0f, 1.0f);
	light->state.specular_color.blue = PIN(light->state.specular_color.blue, 0.0f, 1.0f);
	light->state.brightness = PIN(light->state.brightness * 2.0f, 0.0f, 4.0f);
	light->state.bloom = PIN(light->state.bloom * 0.5f, 0.0f, 1.0f);

	light->state.size_modifier = (1.0f - light->state.current_scale) * light_definition->geometry.size_modifier_lower_bound
		+ light->state.current_scale * light_definition->geometry.size_modifier_upper_bound;

	light->state.illumination_fade = light_get_fade_distance_value(&light->bounding_center, light->bounding_radius, light_definition->distance_fading.illumination_fade, 10.0f, k_light_illumination_fade_distances);
	light->state.shadow_fade = light_get_fade_distance_value(&light->bounding_center, light->bounding_radius, light_definition->distance_fading.shadow_fade, 5.0f, k_light_shadow_fade_distances);
}

bool light_is_static_light(long object_type)
{
	bool static_light = false;

	switch (object_type)
	{
	case _object_type_scenery:
	case _object_type_machine:
	case _object_type_control:
	case _object_type_light_fixture:
		static_light = true;
		break;
	}

	return static_light;
}

long lights_get_static_light_count(void)
{
	c_data_iterator<point_light> point_light_iterator;
	long static_light_count = 0;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		point_light const *light = point_light_iterator.get_datum();

		if (light->scenario_light_index != NONE)
		{
			static_light_count++;
		}
		else if (light->object_index != NONE)
		{
			object_datum const *object = object_try_and_get(light->object_index);

			if (object && light_is_static_light(object->object.type))
			{
				static_light_count++;
			}
		}
	}

	return static_light_count;
}

bool light_build_render_geometry(long light_index, light_geometry *geometry, bool respect_game_engine)
{
	point_light const *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);
	bool render_light = false;
	bool allowed = true;

	if (respect_game_engine)
	{
		allowed = game_engine_allow_dynamic_lighting();
	}

	match_assert(THIS_FILE, 1049, geometry);

	if (lights_game_globals->render_lights && allowed && TEST_FLAG(light->flags, _point_light_dynamic_bit) && light->state.size_modifier > 0.0f &&
		(light->state.diffuse_color.red != 0.0f || light->state.diffuse_color.green != 0.0f || light->state.diffuse_color.blue != 0.0f ||
		light->state.specular_color.red != 0.0f || light->state.specular_color.green != 0.0f || light->state.specular_color.blue != 0.0f))
	{
		light_get_geometry(light_index, geometry);
		light_build_intermediate_geometry(&light->state, light_definition, geometry);

		if (light_type_is_spherical(geometry->geometry_type))
		{
			render_light = geometry->intermediate.spherical.maximum_radius > _real_epsilon;
		}
		else
		{
			render_light = geometry->intermediate.frustum.cutoff_distance > _real_epsilon
				&& magnitude_squared2d(&geometry->intermediate.frustum.cutoff_size) > _real_epsilon * _real_epsilon;
		}
	}

	return render_light;
}

void light_get_geometry_from_definition(light_definition const *definition, light_geometry *geometry)
{
	match_assert(THIS_FILE, 1085, definition);
	match_assert(THIS_FILE, 1086, geometry);

	csmemset(geometry, 0, sizeof(light_geometry));

	geometry->geometry_type = definition->geometry.geometry_type;
	if (light_type_is_spherical(geometry->geometry_type))
	{
		geometry->spherical = definition->geometry.spherical;
	}
	else
	{
		geometry->frustum = definition->geometry.frustum;
	}
}

void light_get_geometry_from_scenario(light_definition const *definition, s_scenario_light const *scenario_light, light_geometry *geometry)
{
	match_assert(THIS_FILE, 1108, scenario_light);
	match_assert(THIS_FILE, 1109, geometry);

	csmemset(geometry, 0, sizeof(light_geometry));

	geometry->geometry_type = scenario_light->light.type;
	if (light_type_is_spherical(geometry->geometry_type))
	{
		geometry->spherical.diffuse_radius = scenario_light->light.cutoff_distance;
		geometry->spherical.specular_radius = scenario_light->light.cutoff_distance;
		if (definition->geometry.spherical.specular_radius != 0.0f)
		{
			geometry->spherical.specular_radius *= definition->geometry.spherical.specular_radius / definition->geometry.spherical.diffuse_radius;
		}
	}
	else
	{
		geometry->frustum.near_width = scenario_light->light.width;
		geometry->frustum.height_scale = scenario_light->light.height_scale;
		geometry->frustum.field_of_view = scenario_light->light.field_of_view;
		geometry->frustum.falloff_distance = scenario_light->light.falloff_distance;
		geometry->frustum.cutoff_distance = scenario_light->light.cutoff_distance;
	}
}

void light_get_geometry(long light_index, light_geometry *geometry)
{
	point_light const *light = light_get(light_index);
	light_definition const *definition = light_definition_get(light->definition_index);
	s_scenario_light const *scenario_light = NULL;

	if (light->scenario_light_index != NONE)
	{
		scenario_light = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights, light->scenario_light_index, s_scenario_light const);
		if (!TEST_FLAG(scenario_light->light.flags, _scenario_light_custom_geometry_bit))
		{
			scenario_light = NULL;
		}
	}

	if (!scenario_light)
	{
		light_get_geometry_from_definition(definition, geometry);
	}
	else
	{
		light_get_geometry_from_scenario(definition, scenario_light, geometry);
	}

	switch (geometry->geometry_type)
	{
	case _light_type_orthogonal:
		geometry->frustum.field_of_view = 0.0f;
		break;
	case _light_type_pyramid:
		geometry->frustum.near_width = 0.0f;
		break;
	}
}

bool light_geometry_is_valid(char const *light_name, light_definition const *light_definition, light_geometry const *geometry)
{
	bitmap_data const *gel = NULL;
	char const *error_string = NULL;

	if (light_definition->gel.map.index != NONE)
	{
		bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, light_definition->gel.map.index);

		gel = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data const);
	}

	if (light_type_is_spherical(geometry->geometry_type))
	{
		light_intermediate_spherical_geometry const *spherical = &geometry->intermediate.spherical;

		if (gel && gel->type != _bitmap_type_cube_map)
		{
			error_string = "spherical lights must have cube maps for gels";
		}
		if (spherical->maximum_radius == 0.0f)
		{
			error_string = "spherical lights cannot have a maximum distance of zero";
		}
	}
	else
	{
		light_intermediate_frustum_geometry const *frustum = &geometry->intermediate.frustum;

		if (gel && gel->type != _bitmap_type_2d)
		{
			error_string = "non-spherical lights can only have 2d textures for gels";
		}
		if (geometry->frustum.cutoff_distance - geometry->frustum.falloff_distance == 0.0f)
		{
			error_string = "non-spherical lights cannot have a falloff distance of zero";
		}
		if (geometry->geometry_type != _light_type_orthogonal && (frustum->projection.i == 0.0f || frustum->projection.j == 0.0f))
		{
			error_string = "non-orthogonal lights cannot have a zero projection";
		}
		if (geometry->geometry_type == _light_type_orthogonal && (frustum->size.i == 0.0f || frustum->size.j == 0.0f))
		{
			error_string = "orthogonal lights cannot have a size of zero";
		}
		if (frustum->length == 0.0f)
		{
			error_string = "non-spherical lights cannot have a length of zero";
		}
	}

	if (error_string)
	{
		error(_error_silent, "### ERROR light \"%s\": %s", light_name, error_string);
		return false;
	}

	return true;
}

void light_build_intermediate_geometry(light_state const *state, light_definition const *definition, light_geometry *geometry)
{
	light_intermediate_spherical_geometry *intermediate_spherical = NULL;
	light_intermediate_frustum_geometry *intermediate_frustum = NULL;

	if (light_type_is_spherical(geometry->geometry_type))
	{
		intermediate_spherical = &geometry->intermediate.spherical;
		intermediate_spherical->diffuse_radius = geometry->spherical.diffuse_radius * state->size_modifier;
		intermediate_spherical->specular_radius = geometry->spherical.specular_radius * state->size_modifier;
		intermediate_spherical->maximum_radius = MAX(intermediate_spherical->diffuse_radius, intermediate_spherical->specular_radius);
	}
	else
	{
		intermediate_frustum = &geometry->intermediate.frustum;
		vector_from_points3d(&state->position, &state->target_position, &intermediate_frustum->skew);
		intermediate_frustum->length = dot_product3d(&state->forward, &intermediate_frustum->skew);
		match_assert(THIS_FILE, 1265, intermediate_frustum->length > _real_epsilon);
		scale_vector3d(&intermediate_frustum->skew, 1.0f / intermediate_frustum->length, &intermediate_frustum->skew);

		intermediate_frustum->inverse_aspect = geometry->frustum.height_scale;
		if (definition->gel.map.index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, definition->gel.map.index);
			bitmap_data const *gel = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data const);

			match_assert(THIS_FILE, 1277, gel->width > 0);
			intermediate_frustum->inverse_aspect *= (real)gel->height / (real)gel->width;
		}

		if (geometry->geometry_type == _light_type_orthogonal)
		{
			intermediate_frustum->projection = *global_zero_vector2d;
		}
		else
		{
			match_assert(THIS_FILE, 1289, (geometry->frustum.field_of_view > 0.0f) && (geometry->frustum.field_of_view < _pi));
			intermediate_frustum->projection.i = tangent(geometry->frustum.field_of_view / 2.0f);
			intermediate_frustum->projection.j = intermediate_frustum->projection.i * intermediate_frustum->inverse_aspect;
		}

		intermediate_frustum->size.i = geometry->frustum.near_width;
		intermediate_frustum->size.j = geometry->frustum.near_width * intermediate_frustum->inverse_aspect;
		intermediate_frustum->cutoff_distance = geometry->frustum.cutoff_distance * state->size_modifier;
		intermediate_frustum->falloff_distance = geometry->frustum.falloff_distance * state->size_modifier;
		point_from_line2d(
			(real_point2d const *)&intermediate_frustum->size,
			&intermediate_frustum->projection,
			(intermediate_frustum->cutoff_distance),
			(real_point2d *)&intermediate_frustum->cutoff_size);
		point_from_line3d(
			&state->position,
			&intermediate_frustum->skew,
			(intermediate_frustum->cutoff_distance),
			&intermediate_frustum->cutoff_position);
	}

	cross_product3d(&state->forward, &state->up, &geometry->intermediate.basis_right);
	geometry->intermediate.origin_offset = 0.0f;
	geometry->intermediate.origin = state->position;
	if (geometry->geometry_type == _light_type_projective)
	{
		match_assert(THIS_FILE, 1320, intermediate_frustum);
		if (intermediate_frustum->projection.i > _real_epsilon)
		{
			geometry->intermediate.origin_offset = geometry->frustum.near_width / intermediate_frustum->projection.i / 2.0f;
			point_from_line3d(
				&state->position,
				&intermediate_frustum->skew,
				-geometry->intermediate.origin_offset,
				&geometry->intermediate.origin);
		}
	}
	geometry->intermediate.valid = true;
}

void light_render_debug_projection(visibility_projection *projection, real_argb_color const *color)
{
	long const pyramid_edge_table[][2] =
	{
		{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
		{ 4, 0 }, { 4, 1 }, { 4, 2 }, { 4, 3 }
	};
	long const frustum_edge_table[][2] =
	{
		{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
		{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
		{ 4, 0 }, { 5, 1 }, { 6, 2 }, { 7, 3 }
	};
	real_point3d points[2 * k_vertices_per_quadrilateral_count];
	long edge_count;
	long const (*edge_table)[2];

	if (projection->near_bounded_flag)
	{
		for (long point_index = 0; point_index < k_vertices_per_quadrilateral_count; point_index++)
		{
			real intersection_distance = vector_intersect_plane3d(
				&projection->volume.world_vertices[_pyramid_tip],
				&projection->volume.world_edge_vectors[point_index],
				&projection->near_plane);

			points[point_index] = projection->volume.world_vertices[point_index];
			point_from_line3d(
				&projection->volume.world_vertices[_pyramid_tip],
				&projection->volume.world_edge_vectors[point_index],
				intersection_distance,
				&points[point_index + k_vertices_per_quadrilateral_count]);
		}

		edge_count = NUMBEROF(frustum_edge_table);
		edge_table = frustum_edge_table;
		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			long const *edge = edge_table[edge_index];

			OLD_render_debug_line(true, &points[edge[0]], &points[edge[1]], color);
		}
	}
	else
	{
		csmemcpy(points, projection->volume.world_vertices, sizeof(projection->volume.world_vertices));

		edge_count = NUMBEROF(pyramid_edge_table);
		edge_table = pyramid_edge_table;
		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			long const *edge = edge_table[edge_index];

			OLD_render_debug_line(true, &points[edge[0]], &points[edge[1]], color);
		}
	}
}

void light_build_visibility_projections(light_state const *state, light_geometry const *geometry, visibility_projection *projections, long *projection_count)
{
	long projection_index;

	match_assert(THIS_FILE, 1415, geometry);
	match_assert(THIS_FILE, 1416, geometry->intermediate.valid);
	match_assert(THIS_FILE, 1417, projections);
	match_assert(THIS_FILE, 1418, projection_count);

	if (visibility_debug_region_projections && light_type_is_spherical(geometry->geometry_type))
	{
		OLD_render_debug_sphere(false, &geometry->intermediate.origin, geometry->intermediate.spherical.maximum_radius, global_real_argb_white);
	}

	*projection_count = light_type_is_spherical(geometry->geometry_type) ? k_faces_per_cube_count : 1;

	for (projection_index = 0; projection_index < *projection_count; projection_index++)
	{
		visibility_projection *projection = &projections[projection_index];
		real_rectangle2d projection_bounds = *global_null_rectangle2d;
		bool success;

		csmemset(projection, 0, sizeof(visibility_projection));

		if (light_type_is_spherical(geometry->geometry_type))
		{
			real const r = geometry->intermediate.spherical.maximum_radius;
			real_vector3d const cube_corners[8] =
			{
				{ r, r, -r }, { -r, r, -r }, { -r, -r, -r }, { r, -r, -r },
				{ r, r, r }, { -r, r, r }, { -r, -r, r }, { r, -r, r }
			};
			long const cube_faces[6][4] =
			{
				{ 0, 1, 2, 3 },
				{ 0, 3, 7, 4 },
				{ 0, 4, 5, 1 },
				{ 1, 5, 6, 2 },
				{ 2, 6, 7, 3 },
				{ 4, 7, 6, 5 }
			};
			real_vector3d const cube_face_normals[6] =
			{
				{ 0.0f, 0.0f, -1.0f },
				{ 1.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f },
				{ -1.0f, 0.0f, 0.0f },
				{ 0.0f, -1.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f }
			};
			long face_index = projection_index;
			real_vector3d cross_vector;

			projection->far_distance = geometry->intermediate.spherical.maximum_radius;
			projection->parallel_projection_flag = false;
			projection->near_bounded_flag = false;

			negate_vector3d(&cube_face_normals[face_index], &projection->basis_to_world.up);
			cross_vector = *global_forward3d;
			if (face_index == 1 || face_index == 3)
			{
				cross_vector = *global_left3d;
			}
			cross_product3d(&projection->basis_to_world.up, &cross_vector, &projection->basis_to_world.left);
			normalize3d(&projection->basis_to_world.left);
			cross_product3d(&projection->basis_to_world.left, &projection->basis_to_world.up, &projection->basis_to_world.forward);
			match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1498, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
			projection->basis_to_world.position = geometry->intermediate.origin;
			projection->basis_to_world.scale = 1.0f;
			match_assert_valid_real_matrix4x3(THIS_FILE, 1503, &projection->basis_to_world);

			for (long vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
			{
				real_vector3d const *world_space_corner = &cube_corners[cube_faces[face_index][vertex_index]];
				real_vector3d basis_space_corner;

				matrix4x3_inverse_transform_vector(&projection->basis_to_world, world_space_corner, &basis_space_corner);
				projection->convex_hull_points[vertex_index].x = -basis_space_corner.i / basis_space_corner.k;
				projection->convex_hull_points[vertex_index].y = -basis_space_corner.j / basis_space_corner.k;
			}
			projection->convex_hull_point_count = k_vertices_per_quadrilateral_count;
			real_rectangle2d_enclose_points(&projection_bounds, k_vertices_per_quadrilateral_count, projection->convex_hull_points);
		}
		else
		{
			real_point2d skew_offset;

			projection = projections;
			*projection_count = 1;
			csmemset(projection, 0, sizeof(visibility_projection));

			projection->basis_to_world.forward = geometry->intermediate.basis_right;
			projection->basis_to_world.left = state->up;
			negate_vector3d(&state->forward, &projection->basis_to_world.up);
			match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1648, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
			projection->basis_to_world.position = geometry->intermediate.origin;
			projection->basis_to_world.scale = 1.0f;

			projection->parallel_projection_flag = geometry->geometry_type == _light_type_orthogonal;
			projection->near_bounded_flag = geometry->intermediate.origin_offset > 0.0f;
			projection->near_distance = geometry->intermediate.origin_offset;
			plane3d_from_point_and_normal(&projection->near_plane, &projection->basis_to_world.position, &state->forward);
			projection->far_distance = geometry->intermediate.origin_offset + geometry->intermediate.frustum.cutoff_distance;

			{
				real_vector3d lightspace_skew;

				matrix4x3_inverse_transform_vector(&projection->basis_to_world, &geometry->intermediate.frustum.skew, &lightspace_skew);
				skew_offset.x = -lightspace_skew.i / lightspace_skew.k;
				skew_offset.y = -lightspace_skew.j / lightspace_skew.k;
			}
			projection_bounds.x0 = skew_offset.x - geometry->intermediate.frustum.size.i / geometry->intermediate.origin_offset / 2.0f;
			projection_bounds.y0 = skew_offset.y - geometry->intermediate.frustum.size.j / geometry->intermediate.origin_offset / 2.0f;
			projection_bounds.x1 = geometry->intermediate.frustum.size.i / geometry->intermediate.origin_offset / 2.0f + skew_offset.x;
			projection_bounds.y1 = geometry->intermediate.frustum.size.j / geometry->intermediate.origin_offset / 2.0f + skew_offset.y;
			projection->convex_hull_point_count = polygon2d_from_bounds(&projection_bounds, k_vertices_per_quadrilateral_count, projection->convex_hull_points);
		}

		projection->volume_bounded_flag = true;
		projection->far_bounded_flag = true;
		projection->far_bounded_spherical_flag = false;
		matrix4x3_inverse(&projection->basis_to_world, &projection->world_to_basis);
		success = visibility_volume_build(projection, 0, &projection_bounds, &projection->volume);
		match_assert(THIS_FILE, 1693, success);

		if (visibility_debug_region_projections)
		{
			static int volume_color = 0;

			volume_color = (volume_color + 1) % *projection_count;
			volume_color = PIN(volume_color, 0, global_real_argb_color_table_size - 8);
			light_render_debug_projection(projection, &global_real_argb_color_table[abs(volume_color + 7) % global_real_argb_color_table_size]);
		}
	}
}

void lights_submit_lens_flares(void)
{
	render_visible_lights_iterate(light_submit_lens_flares);
	render_visible_clusters_iterate(lights_submit_cluster_lens_flares);
}

static void light_submit_lens_flares(long light_index)
{
	point_light const *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);

	if (light_definition->lens_flare.index != NONE &&
		(light->state.diffuse_color.red != 0.0f || light->state.diffuse_color.green != 0.0f || light->state.diffuse_color.blue != 0.0f ||
		light->state.specular_color.red != 0.0f || light->state.specular_color.green != 0.0f || light->state.specular_color.blue != 0.0f))
	{
		lens_flare_definition const *lens_flare = (lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, light_definition->lens_flare.index);
		rasterizer_lens_flare_submit_parameters lens_flare_parameters;

		lens_flare_parameters.definition = lens_flare;
		lens_flare_parameters.compressed_light_color = real_a_rgb_color_to_pixel32(1.0f - light->state.fade, &light->state.diffuse_color);
		lens_flare_parameters.compressed_light_scale = compress_real_to_int8_clamp(light->state.current_scale);
		match_assert(THIS_FILE, 1728, (render.player_window_index>=0) && (render.player_window_index<MAXIMUM_PLAYER_WINDOWS));
		lens_flare_parameters.compressed_window_index = (byte)render.player_window_index;
		lens_flare_parameters.light_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index);
		lens_flare_parameters.light_identifier = (short)DATUM_INDEX_TO_IDENTIFIER(light_index);
		match_assert(THIS_FILE, 1733, lens_flare_parameters.light_identifier!=0);
		if (lens_flare_parameters.light_identifier == NONE)
		{
			lens_flare_parameters.light_identifier = 0;
		}

		if (light->object_attachment_index != NONE)
		{
			object_datum const *object = object_get(light->object_index);
			string_id marker_name = object_get_attachment_marker_name(light->object_index, light->object_attachment_index);
			object_marker markers[MAXIMUM_LENS_FLARES_PER_LIGHT];
			long marker_count = 0;
			long marker_index;

			if (object->object.type == _object_type_weapon && object->object.parent_object_index != NONE)
			{
				marker_count = first_person_weapon_get_markers_by_string_id_render(light->object_index, marker_name, markers, MAXIMUM_LENS_FLARES_PER_LIGHT);
				if (marker_count > 0)
				{
					lens_flare_parameters.compressed_window_index |= FLAG(7);
				}
			}
			if (marker_count == 0)
			{
				marker_count = object_get_markers_by_string_id(light->object_index, marker_name, markers, MAXIMUM_LENS_FLARES_PER_LIGHT);
			}

			for (marker_index = 0; marker_index < marker_count; marker_index++)
			{
				lens_flare_parameters.position = markers[marker_index].matrix.position;
				lens_flare_parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&markers[marker_index].matrix.forward);
				lens_flare_parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&markers[marker_index].matrix.up);
				lens_flare_parameters.lens_flare_index = (short)marker_index;
				rasterizer_lens_flare_submit(&lens_flare_parameters);
			}
		}
		else
		{
			lens_flare_parameters.position = light->state.position;
			lens_flare_parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&light->state.forward);
			lens_flare_parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&light->state.up);
			lens_flare_parameters.lens_flare_index = 0;
			rasterizer_lens_flare_submit(&lens_flare_parameters);
		}
	}
}

static void lights_submit_cluster_lens_flares(long cluster_index)
{
	structure_bsp const *structure_bsp = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);

	rasterizer_lens_flare_submit_parameters lens_flare_parameters;
	long i;

	for (i = 0; i < cluster->lens_flare_marker_count; i++)
	{
		long marker_index = i + cluster->first_lens_flare_marker_index;
		structure_lens_flare_marker const *structure_marker = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flare_markers, marker_index, structure_lens_flare_marker);
		structure_lens_flare const *lens_flare_reference = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flares, structure_marker->lens_flare_index, structure_lens_flare);

		{
			real_vector3d direction;
			real_vector3d up;
			real scale = 1.0f / 127.0f;

			set_real_vector3d(&direction, structure_marker->direction[0] * scale, structure_marker->direction[1] * scale, structure_marker->direction[2] * scale);
			perpendicular3d(&direction, &up);
			normalize3d(&direction);
			normalize3d(&up);
			lens_flare_parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&direction);
			lens_flare_parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&up);
		}

		match_assert(THIS_FILE, 1823, (render.player_window_index>=0) && (render.player_window_index<MAXIMUM_PLAYER_WINDOWS));
		lens_flare_parameters.compressed_window_index = (byte)render.player_window_index;
		lens_flare_parameters.definition = (lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_reference->lens_flare.index);
		lens_flare_parameters.position = structure_marker->position;
		lens_flare_parameters.compressed_light_color = 0xFFFFFFFF;
		lens_flare_parameters.compressed_light_scale = 0;
		lens_flare_parameters.light_identifier = NONE;
		lens_flare_parameters.light_index = (short)DATUM_INDEX_TO_IDENTIFIER(marker_index);
		lens_flare_parameters.lens_flare_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(marker_index);
		rasterizer_lens_flare_submit(&lens_flare_parameters);
	}
}

real object_get_self_illumination(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	real self_illumination = 0.0f;

	for (long attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
	{
		if (object->object.attachment_types[attachment_index] == _object_attachment_type_light && object->object.attachment_indices[attachment_index] != NONE)
		{
			point_light *light = light_get(object->object.attachment_indices[attachment_index]);

			self_illumination += real_rgb_color_brightness(&light->state.diffuse_color);
		}
	}

	if (object->object.first_child_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.first_child_object_index);
	}

	if (object->object.next_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.next_object_index);
	}

	return self_illumination;
}

void lights_illumination_at_point(real_point3d const *point, location const *location, real_rgb_color *color)
{
	*color = *global_real_rgb_black;

	{
		real_point3d sample_point;
		long lightmap_index;
		long cluster_index;
		long part_index;
		real fake_sunlight;
		long strip_index;
		long lightmap_triangle_index;
		real s;
		real t;

		if (structure_test_vector(point, &lightmap_sample_raycast_down, &sample_point, true, &lightmap_index, &cluster_index, &part_index, &strip_index, &lightmap_triangle_index, &s, &t))
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster);

			if (structure_bsp_cluster_data_available(cluster))
			{
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
				structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
				structure_lightmap_section const *lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);

				if (structure_lightmap_section_data_available(lightmap_section))
				{
					structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);

					if (lightmap_section->bitmap_index != NONE)
					{
						bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(lightmap_group->bitmap_group.index, (short)lightmap_section->bitmap_index);

						if (texture_cache_bitmap_high_resolution_loaded(bitmap))
						{
							sample_lightmap(cluster, cluster_data, lightmap_section, lightmap_section_data, bitmap, lightmap_triangle_index, s, t, color, &fake_sunlight);
						}
					}
				}
			}
		}
	}

	if (location->cluster_index != NONE)
	{
		long light_indices[MAXIMUM_LIGHTS_PER_POINT];
		real light_brightness[MAXIMUM_LIGHTS_PER_POINT];
		real light_attenuations[MAXIMUM_LIGHTS_PER_POINT];
		long light_number;
		long light_count = 0;

		light_marker_begin();
		find_point_lights_for_object_in_cluster(NONE, location->cluster_index, point, 0.0f, light_indices, light_brightness, light_attenuations, &light_count, MAXIMUM_LIGHTS_PER_POINT);
		light_marker_end();

		for (light_number = 0; light_number < light_count; light_number++)
		{
			point_light const *light = light_get(light_indices[light_number]);

			if (TEST_FLAG(light->flags, _point_light_dynamic_bit))
			{
				color->red += light->state.diffuse_color.red * light_attenuations[light_number];
				color->green += light->state.diffuse_color.green * light_attenuations[light_number];
				color->blue += light->state.diffuse_color.blue * light_attenuations[light_number];
			}
		}
	}

	color->red = PIN(color->red, 0.0f, 1.0f);
	color->green = PIN(color->green, 0.0f, 1.0f);
	color->blue = PIN(color->blue, 0.0f, 1.0f);
}

void light_particle(real_point3d const *point, real_rgb_color *light_color, real_rgb_color *diffuse_color, bool block)
{
	*light_color = *global_real_rgb_grey;
	*diffuse_color = *global_real_rgb_grey;
}

bool lights_prepare_for_object_static(long object_index, render_radiosity *radiosity)
{
	object_datum *object = object_get(object_index);
	unsigned long flags = 0;
	bool failed = false;

	match_assert(THIS_FILE, 2105, radiosity);

	if (TEST_FLAG(object->object.flags, _object_static_lighting_raycast_sideways_bit))
	{
		SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
	}

	if (TEST_FLAG(((object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index))->object.flags, _object_artificially_bright_bit))
	{
		SET_FLAG(flags, _distant_lighting_artificially_bright_bit, true);
	}

	if (lights_distant_lighting_at_point(flags, &object->object.bounding_sphere_center, radiosity) == _distant_lighting_result_temporary_failure)
	{
		failed = true;
	}

	if (!TEST_FLAG(object->object.flags, _object_static_lighting_recompute_bit))
	{
		render_radiosity sample;
		real_rgb_color diffuse_color = *global_real_rgb_black;
		real_rgb_color lightmap_color = *global_real_rgb_black;
		real_rgb_color fake_direct_illumination = *global_real_rgb_black;
		long sample_count = 0;
		long sample_index;

		csmemset(radiosity, 0, sizeof(*radiosity));
		flags |= FLAG(_distant_lighting_block_on_textures_bit);

		for (sample_index = 0; sample_index < 4; sample_index++)
		{
			real_point3d sample_point;
			long result;

			sample_point.x = (TEST_FLAG(sample_index, 0) ? _one_over_root2 : -_one_over_root2) * object->object.bounding_sphere_radius + object->object.bounding_sphere_center.x;
			sample_point.y = (TEST_FLAG(sample_index, 1) ? _one_over_root2 : -_one_over_root2) * object->object.bounding_sphere_radius + object->object.bounding_sphere_center.y;
			sample_point.z = object->object.bounding_sphere_center.z;

			result = lights_distant_lighting_at_point(flags, &sample_point, &sample);
			if (result == _distant_lighting_result_success)
			{
				real_rgb_color color;

				add_vectors3d(&radiosity->normal, &sample.normal, &radiosity->normal);
				add_vectors3d(&radiosity->incident_radiosity_vector, &sample.incident_radiosity_vector, &radiosity->incident_radiosity_vector);
				pixel32_to_real_rgb_color(sample.diffuse_color, &color);
				add_vectors3d((real_vector3d *)&diffuse_color, (real_vector3d *)&color, (real_vector3d *)&diffuse_color);
				pixel32_to_real_rgb_color(sample.lightmap_color, &color);
				add_vectors3d((real_vector3d *)&lightmap_color, (real_vector3d *)&color, (real_vector3d *)&lightmap_color);
				pixel32_to_real_rgb_color(sample.ambient_color, &color);
				add_vectors3d((real_vector3d *)&fake_direct_illumination, (real_vector3d *)&color, (real_vector3d *)&fake_direct_illumination);
				sample_count++;
			}
			else if (result == _distant_lighting_result_temporary_failure)
			{
				failed = true;
			}
		}

		if (sample_count > 1)
		{
			real oo_sample_count = 1.0f / sample_count;

			scale_vector3d(&radiosity->incident_radiosity_vector, oo_sample_count, &radiosity->incident_radiosity_vector);
			scale_vector3d(&radiosity->normal, oo_sample_count, &radiosity->normal);
			scale_vector3d((real_vector3d *)&diffuse_color, oo_sample_count, (real_vector3d *)&diffuse_color);
			scale_vector3d((real_vector3d *)&lightmap_color, oo_sample_count, (real_vector3d *)&lightmap_color);
			scale_vector3d((real_vector3d *)&fake_direct_illumination, oo_sample_count, (real_vector3d *)&fake_direct_illumination);
			radiosity->diffuse_color = real_rgb_color_to_pixel32(&diffuse_color);
			radiosity->lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
			radiosity->ambient_color = real_rgb_color_to_pixel32(&fake_direct_illumination);
			normalize3d(&radiosity->normal);
		}
		else if (sample_count == 0)
		{
			*radiosity = sample;
		}
	}

	return !failed;
}

void lights_prepare_for_object_dynamic(long object_index, render_lighting *lighting)
{
}

long lights_distant_lighting_at_point(long flags, real_point3d const *position, render_radiosity *radiosity)
{
	long lighting_result = _distant_lighting_result_failure;
	real_point3d sample_point;
	real_vector3d const *sample_vectors;
	short vector_count;
	short vector_index;
	real s;
	real t;
	long lightmap_group_index;
	long cluster_index;
	long part_index;
	long part_strip_index;
	long lightmap_triangle_index;

	*radiosity = default_radiosity;

	if (TEST_FLAG(flags, _distant_lighting_raycast_sideways_bit))
	{
		sample_vectors = lightmap_sample_raycast_sideways;
		vector_count = NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS;
	}
	else
	{
		sample_vectors = &lightmap_sample_raycast_down;
		vector_count = 1;
	}

	for (vector_index = 0; vector_index < vector_count; vector_index++)
	{
		real_point3d cast_point;

		point_from_line3d(position, &sample_vectors[vector_index], -0.0001f, &cast_point);

		if (global_structure_lightmap_get() &&
			structure_test_vector(&cast_point, &sample_vectors[vector_index], &sample_point, true, &lightmap_group_index, &cluster_index, &part_index, &part_strip_index, &lightmap_triangle_index, &s, &t))
		{
			structure_bsp *structure_bsp = global_structure_bsp_get();
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);

			if (!structure_bsp_cluster_data_available(cluster))
			{
				geometry_cache_block_precache(&cluster->block_info);
				lighting_result = _distant_lighting_result_temporary_failure;
			}
			else
			{
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
				geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);
				structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);

				if (cluster_index >= 0 && cluster_index < lightmap_group->sections.count)
				{
					structure_lightmap_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);

					if (!structure_lightmap_section_data_available(lightmap_section))
					{
						geometry_cache_block_precache(&lightmap_section->block_info);
						lighting_result = _distant_lighting_result_temporary_failure;
					}
					else if (lightmap_section->bitmap_index != NONE)
					{
						structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);
						geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure_bsp->materials, part->material_index, geometry_material);
						word const *indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.strip_indices, part->strip_start_index + part_strip_index, word);
						word const *lightmap_triangle_indices = TAG_BLOCK_GET_ELEMENT(&lightmap_section_data->raw_indices, lightmap_triangle_index * 3, word);
						long diffuse_map_index = geometry_material_get_diffuse_map_index(material);
						bitmap_data *diffuse_bitmap = diffuse_map_index != NONE ? bitmap_group_try_and_get_bitmap(diffuse_map_index, 0) : NULL;
						bitmap_data *lightmap_bitmap = bitmap_group_try_and_get_bitmap(lightmap_group->bitmap_group.index, (short)lightmap_section->bitmap_index);
						byte reverse_winding = part_strip_index & 1;

						if (lightmap_bitmap)
						{
							lighting_result = _distant_lighting_result_success;

							if (TEST_FLAG(flags, _distant_lighting_block_on_textures_bit))
							{
								if (lightmap_bitmap && !texture_cache_bitmap_high_resolution_loaded(lightmap_bitmap))
								{
									texture_cache_bitmap_high_resolution_load(lightmap_bitmap);
								}
								if (diffuse_bitmap && !texture_cache_bitmap_high_resolution_loaded(diffuse_bitmap))
								{
									texture_cache_bitmap_high_resolution_load(diffuse_bitmap);
								}
							}

							if (lightmap_bitmap && !texture_cache_bitmap_high_resolution_loaded(lightmap_bitmap))
							{
								texture_cache_bitmap_high_resolution_precache(lightmap_bitmap);
								lighting_result = _distant_lighting_result_temporary_failure;
							}
							if (diffuse_bitmap && !texture_cache_bitmap_high_resolution_loaded(diffuse_bitmap))
							{
								texture_cache_bitmap_high_resolution_precache(diffuse_bitmap);
								lighting_result = _distant_lighting_result_temporary_failure;
							}

							if (lighting_result == _distant_lighting_result_success)
							{
								real fake_sunlight;
								real_vector3d normal = *global_up3d;
								real_vector3d radiosity_vector = *global_up3d;
								real_rgb_color fake_direct_illumination = *global_real_rgb_black;
								real_rgb_color diffuse_color = *global_real_rgb_pink;
								real_rgb_color lightmap_color;
								real_point3d triangle_vertices[3];

								if (diffuse_bitmap)
								{
									sample_diffuse_texture(cluster, cluster_data, diffuse_bitmap, part_index, part_strip_index, s, t, &diffuse_color);
								}
								sample_lightmap(cluster, cluster_data, lightmap_section, lightmap_section_data, lightmap_bitmap, lightmap_triangle_index, s, t, &lightmap_color, &fake_sunlight);

								if (debug_object_lights)
								{
									rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, lightmap_triangle_indices[0], &triangle_vertices[0]);
									rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, lightmap_triangle_indices[1], &triangle_vertices[1]);
									rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, lightmap_triangle_indices[2], &triangle_vertices[2]);
									OLD_render_debug_polygon_edges(triangle_vertices, 3, global_real_argb_orange);
								}

								{
									real_vector3d triangle_normals[3];

									rasterizer_debug_get_cluster_vertex_normal(cluster, cluster_data, indices[reverse_winding ? 1 : 0], &triangle_normals[0]);
									rasterizer_debug_get_cluster_vertex_normal(cluster, cluster_data, indices[reverse_winding ? 0 : 1], &triangle_normals[1]);
									rasterizer_debug_get_cluster_vertex_normal(cluster, cluster_data, indices[2], &triangle_normals[2]);
									shade_vector3d(&triangle_normals[0], &triangle_normals[1], &triangle_normals[2], s, t, &normal);
									normalize3d(&normal);
								}

								{
									real_rgb_color triangle_direct_illumination[3];
									pixel32 triangle_pixels[3];
									long vertex_order[3] = { reverse_winding ? 1 : 0, reverse_winding ? 0 : 1, 2 };
									long i;

									for (i = 0; i < 3; i++)
									{
										if (lightmap_triangle_indices[vertex_order[i]] > 0 && lightmap_triangle_indices[vertex_order[i]] < lightmap_section_data->raw_fake_direct_illumination.count)
										{
											rasterizer_debug_get_cluster_fake_direct_illumination(cluster, cluster_data, indices[vertex_order[i]], &triangle_pixels[i]);
											pixel32_to_real_rgb_color(triangle_pixels[i], &triangle_direct_illumination[i]);
										}
										else
										{
											triangle_direct_illumination[i] = *global_real_rgb_black;
										}
									}
									shade_vector3d((real_vector3d *)&triangle_direct_illumination[0], (real_vector3d *)&triangle_direct_illumination[1], (real_vector3d *)&triangle_direct_illumination[2], s, t, (real_vector3d *)&fake_direct_illumination);

									if (debug_object_lights)
									{
										for (long vertex_index = 0; vertex_index < 3; vertex_index++)
										{
											real_argb_color vertex_color;

											vertex_color.alpha = 1.0f;
											vertex_color.rgb = triangle_direct_illumination[vertex_index];
											OLD_render_debug_sphere(true, &triangle_vertices[vertex_index], 0.1f, &vertex_color);
										}
									}
								}

								{
									long i;
									real_vector3d triangle_radiosity_vectors[3];
									long triangle_radiosities[3];

									for (i = 0; i < 3; i++)
									{
										rasterizer_debug_get_cluster_incident_radiosity(cluster, cluster_data, lightmap_triangle_indices[i], &triangle_radiosities[i]);
										uncompress_int32_to_real_vector3d(triangle_radiosities[i], &triangle_radiosity_vectors[i]);
									}
									shade_vector3d(&triangle_radiosity_vectors[0], &triangle_radiosity_vectors[1], &triangle_radiosity_vectors[2], s, t, &radiosity_vector);

									if (debug_object_lights)
									{
										OLD_render_debug_vector(true, &triangle_vertices[0], &triangle_radiosity_vectors[0], 1.0f, global_real_argb_white);
										OLD_render_debug_vector(true, &triangle_vertices[1], &triangle_radiosity_vectors[1], 1.0f, global_real_argb_white);
										OLD_render_debug_vector(true, &triangle_vertices[2], &triangle_radiosity_vectors[2], 1.0f, global_real_argb_white);
									}
								}

								if (debug_object_lights)
								{
									real_argb_color lightmap_color_argb;

									lightmap_color_argb.rgb = lightmap_color;
									lightmap_color_argb.alpha = 1.0f;
									OLD_render_debug_point(true, position, 0.5f, &lightmap_color_argb);
									OLD_render_debug_vector(true, position, &radiosity_vector, 1.0f, &lightmap_color_argb);
								}

								radiosity->diffuse_color = real_rgb_color_to_pixel32(&diffuse_color);
								radiosity->lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
								radiosity->incident_radiosity_vector = radiosity_vector;
								radiosity->normal = normal;
								radiosity->ambient_color = real_rgb_color_to_pixel32(&fake_direct_illumination);
							}
						}
					}
				}

				break;
			}
		}
	}

	return lighting_result;
}

void light_disconnect_from_map(long light_index)
{
	point_light *light = light_get(light_index);

	if (TEST_FLAG(light->flags, _point_light_connects_to_map_bit))
	{
		match_assert(THIS_FILE, 2501, TEST_FLAG(light->flags, _point_light_connected_to_map_bit));
		cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
		SET_FLAG(light->flags, _point_light_connected_to_map_bit, false);
	}
}

void light_reconnect_to_map(long light_index)
{
	point_light *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);
	bool stepped_to_point_inside_world = false;
	object_marker marker;

	match_assert(THIS_FILE, 2518, objects_can_connect_to_map());

	if (TEST_FLAG(light->flags, _point_light_uses_ray_stepping_bit))
	{
		real current_offset = 0.0f;
		real offset_step = 0.001f;
		real_vector3d target_vector;
		real target_distance;

		match_assert(THIS_FILE, 2529, TEST_FLAG(light->flags, _point_light_connects_to_map_bit));

		vector_from_points3d(&light->state.position, &light->state.target_position, &target_vector);
		target_distance = normalize3d(&target_vector);

		while (target_distance > 0.0f && current_offset < target_distance)
		{
			real_point3d test_point;
			location location;

			point_from_line3d(&light->state.position, &target_vector, current_offset, &test_point);
			scenario_location_from_point(&location, &test_point);
			if (location.cluster_index != NONE)
			{
				light->state.offset_origin_distance = current_offset;
				light->state.offset_origin = test_point;
				stepped_to_point_inside_world = true;
				break;
			}

			current_offset += offset_step;
			offset_step = MIN(offset_step * 2.0f, 0.1f);
		}

		if (!stepped_to_point_inside_world)
		{
			error(_error_silent, "### WARNING: scenario light \"%s\" #%d lies outside the BSP", tag_name_strip_path(tag_get_name(light->definition_index)), light->scenario_light_index);
		}
	}

	if (light->object_attachment_index != NONE)
	{
		object_get_markers_by_string_id(light->object_index, object_get_attachment_marker_name(light->object_index, light->object_attachment_index), &marker, 1);
		light->state.position = marker.matrix.position;
		light->state.forward = marker.matrix.forward;
		light->state.up = marker.matrix.up;
		point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
	}
	else if (object_try_and_get(light->object_index))
	{
		real_matrix4x3 const *node_matrix = object_get_node_matrix(light->object_index, light->node_index);

		matrix4x3_transform_point(node_matrix, &light->node_relative_position, &light->state.position);
		matrix4x3_transform_normal(node_matrix, &light->node_relative_forward, &light->state.forward);
		matrix4x3_transform_normal(node_matrix, &light->node_relative_up, &light->state.up);
		point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
	}

	light_update_bounding_sphere(light_index);

	if (!TEST_FLAG(light->flags, _point_light_connected_to_map_bit) &&
		light->location.cluster_index == NONE &&
		TEST_FLAG(light_definition->flags, _light_force_inside_world_bit) &&
		light->bounding_radius > 0.0f)
	{
		real unobstructed_radius;
		unsigned long collision_test_flags =
			FLAG(_collision_test_structure_bit) |
			FLAG(_collision_test_front_facing_surfaces_bit) |
			FLAG(_collision_test_back_facing_surfaces_bit) |
			FLAG(_collision_test_ignore_invisible_surfaces_bit) |
			FLAG(_collision_test_ignore_breakable_surfaces_bit);

		collision_get_unobstructed_point(collision_test_flags, &light->bounding_center, light->bounding_radius, light_index, &light->bounding_center, &unobstructed_radius);
		light->origin = light->bounding_center;
	}

	if (TEST_FLAG(light->flags, _point_light_connects_to_map_bit))
	{
		match_assert(THIS_FILE, 2608, !TEST_FLAG(light->flags, _point_light_connected_to_map_bit));

		scenario_location_from_point(&light->location, &light->origin);
		if (light->location.cluster_index == NONE)
		{
			if (TEST_FLAG(light->flags, _point_light_dynamic_bit) && !TEST_FLAG(light_definition->flags, _light_no_shadow_bit))
			{
				/* a light that casts shadows cannot borrow the location of something else */
			}
			else if (light->object_index != NONE && object_try_and_get(light->object_index))
			{
				object_get_location(light->object_index, &light->location);
			}
			else
			{
				scenario_location_from_point(&light->location, &light->bounding_center);
			}
		}

		cluster_partition_reconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index, &light->bounding_center, light->bounding_radius, &light->location);

		if (stepped_to_point_inside_world)
		{
			match_assert(THIS_FILE, 2643, light->first_cluster_reference_index!=NONE && light->location.cluster_index!=NONE);
		}

		SET_FLAG(light->flags, _point_light_connected_to_map_bit, true);
	}
}

short light_get_first_cluster(light_cluster_iterator *iterator, long light_index)
{
	iterator->cluster_partition = &light_cluster_partition;
	short cluster_index = (short)cluster_partition_get_first_cluster(
		iterator->cluster_partition,
		&iterator->reference_index,
		light_get(light_index)->first_cluster_reference_index);

	return cluster_index;
}

short light_get_next_cluster(light_cluster_iterator *iterator, long light_index)
{
	match_assert(THIS_FILE, 2672, iterator->cluster_partition==&light_cluster_partition);
	short cluster_index = (short)cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

static void find_point_lights_for_object_in_cluster(long object_index, long cluster_index, real_point3d const *point, real radius, long *light_indices, real *light_brightness, real *light_attenuations, long *light_count, long maximum_count)
{
	long light_index;
	long state;

	match_assert(THIS_FILE, 2697, lights_globals.marker_initialized);

	for (light_index = cluster_get_first_light(&state, cluster_index); light_index != NONE; light_index = cluster_get_next_light(&state))
	{
		if (light_unmarked(light_index))
		{
			point_light const *light = light_get(light_index);

			if (light->rasterizer_light_index != NONE &&
				(light->object_index != object_index || !TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_ignore_parent_object_bit)))
			{
				real distance = distance3d(&light->state.position, point);

				if (distance < radius + light->bounding_radius)
				{
					real attenuation = light_attenuation(light->bounding_radius, distance);
					real brightness = real_rgb_color_brightness(&light->state.diffuse_color) * attenuation;
					long slot;

					if (*light_count < maximum_count)
					{
						slot = *light_count;
						*light_count = *light_count + 1;
					}
					else
					{
						long smallest_index = NONE;
						real smallest_brightness = REAL_MAX;

						for (slot = 0; slot < *light_count; slot++)
						{
							if (light_brightness[slot] < smallest_brightness)
							{
								smallest_brightness = light_brightness[slot];
								smallest_index = slot;
							}
						}

						if (smallest_brightness < brightness)
						{
							slot = smallest_index;
						}
					}

					if (slot < maximum_count)
					{
						light_indices[slot] = light_index;
						light_brightness[slot] = brightness;
						light_attenuations[slot] = attenuation;
					}
				}
			}

			light_mark(light_index);
		}
	}
}

static real light_attenuation(real radius, real distance)
{
	return 1.0f - (distance * distance) / (radius * radius);
}

void build_distant_lights(long flags, render_radiosity *radiosity, render_lighting *lighting)
{
	real_vector3d radiosity_normal = radiosity->incident_radiosity_vector;
	real original_accuracy = normalize3d(&radiosity_normal);
	real modified_accuracy = pow(original_accuracy, object_light_accuracy_exponent);
	real direct_scale;
	real ambient_scale;
	real_rgb_color ambient_color;
	real_rgb_color diffuse_color;
	real_rgb_color lightmap_color;
	real_vector3d secondary_light_vector;

	modified_accuracy = PIN(modified_accuracy, object_light_accuracy_lower_bound, object_light_accuracy_upper_bound);
	ambient_scale = (1.0f - modified_accuracy * modified_accuracy) * object_light_ambient_scale;
	direct_scale = modified_accuracy;

	pixel32_to_real_rgb_color(radiosity->ambient_color, &ambient_color);
	pixel32_to_real_rgb_color(radiosity->diffuse_color, &diffuse_color);
	pixel32_to_real_rgb_color(radiosity->lightmap_color, &lightmap_color);

	{
		real cosine_angle = dot_product3d(&radiosity_normal, &radiosity->normal);
		real attenuation;
		real correction;

		cosine_angle = PIN(cosine_angle, 0.1f, 1.0f);
		attenuation = modified_accuracy * cosine_angle + (1.0f - modified_accuracy);
		correction = 1.0f / attenuation;
		lightmap_color.red *= correction;
		lightmap_color.green *= correction;
		lightmap_color.blue *= correction;
	}

	{
		real_vector3d scaled_radiosity_vector;

		scale_vector3d(&radiosity->normal, object_light_secondary_direction_lerp, &secondary_light_vector);
		scale_vector3d(&radiosity_normal, 1.0f - object_light_secondary_direction_lerp, &scaled_radiosity_vector);
		add_vectors3d(&secondary_light_vector, &scaled_radiosity_vector, &secondary_light_vector);
		normalize3d(&secondary_light_vector);
	}

	lighting->ambient_color.red = (lightmap_color.red + ambient_color.red) * ambient_scale + object_light_ambient_base;
	lighting->ambient_color.green = (lightmap_color.green + ambient_color.green) * ambient_scale + object_light_ambient_base;
	lighting->ambient_color.blue = (lightmap_color.blue + ambient_color.blue) * ambient_scale + object_light_ambient_base;
	lighting->ambient_color.red = PIN(lighting->ambient_color.red, 0.0f, 1.0f);
	lighting->ambient_color.green = PIN(lighting->ambient_color.green, 0.0f, 1.0f);
	lighting->ambient_color.blue = PIN(lighting->ambient_color.blue, 0.0f, 1.0f);

	lighting->distant_light_count = 2;

	lighting->distant_lights[0].color.red = direct_scale * lightmap_color.red + object_light_distant_light_base;
	lighting->distant_lights[0].color.green = direct_scale * lightmap_color.green + object_light_distant_light_base;
	lighting->distant_lights[0].color.blue = direct_scale * lightmap_color.blue + object_light_distant_light_base;
	lighting->distant_lights[0].color.red = PIN(lighting->distant_lights[0].color.red, 0.0f, 1.0f);
	lighting->distant_lights[0].color.green = PIN(lighting->distant_lights[0].color.green, 0.0f, 1.0f);
	lighting->distant_lights[0].color.blue = PIN(lighting->distant_lights[0].color.blue, 0.0f, 1.0f);
	negate_vector3d(&radiosity_normal, &lighting->distant_lights[0].direction);

	lighting->distant_lights[1].color.red = direct_scale * object_light_secondary_scale * (lightmap_color.red + ambient_color.red) * diffuse_color.red + object_light_distant_light_base;
	lighting->distant_lights[1].color.green = direct_scale * object_light_secondary_scale * (lightmap_color.green + ambient_color.green) * diffuse_color.green + object_light_distant_light_base;
	lighting->distant_lights[1].color.blue = direct_scale * object_light_secondary_scale * (lightmap_color.blue + ambient_color.blue) * diffuse_color.blue + object_light_distant_light_base;
	lighting->distant_lights[1].color.red = PIN(lighting->distant_lights[1].color.red, 0.0f, 1.0f);
	lighting->distant_lights[1].color.green = PIN(lighting->distant_lights[1].color.green, 0.0f, 1.0f);
	lighting->distant_lights[1].color.blue = PIN(lighting->distant_lights[1].color.blue, 0.0f, 1.0f);
	lighting->distant_lights[1].direction = secondary_light_vector;

	/* shadow */
	{
		real const minimum_shadow_cosine = 0.707f;
		real const maximum_shadow_sine = 0.707f;
		real shadow_scale = pow(original_accuracy, 0.25f);
		real shadow_length;

		lighting->shadow_vector.i = shadow_scale * lighting->distant_lights[0].direction.i;
		lighting->shadow_vector.j = shadow_scale * lighting->distant_lights[0].direction.j;
		shadow_length = magnitude2d((real_vector2d *)&lighting->shadow_vector);

		if (shadow_length < maximum_shadow_sine)
		{
			lighting->shadow_vector.k = -square_root(1.0f - shadow_length * shadow_length);
		}
		else
		{
			real scale = maximum_shadow_sine / shadow_length;

			lighting->shadow_vector.i *= scale;
			lighting->shadow_vector.j *= scale;
			lighting->shadow_vector.k = -minimum_shadow_cosine;
		}
	}

	{
		real ambient = (1.0f - original_accuracy) * 0.5f;
		real shadow_color_scale = 1.3f;

		lighting->shadow_color.red = PIN(1.0f - shadow_color_scale * lighting->distant_lights[0].color.red + ambient, object_light_ambient_base, 1.0f);
		lighting->shadow_color.green = PIN(1.0f - shadow_color_scale * lighting->distant_lights[0].color.green + ambient, object_light_ambient_base, 1.0f);
		lighting->shadow_color.blue = PIN(1.0f - shadow_color_scale * lighting->distant_lights[0].color.blue + ambient, object_light_ambient_base, 1.0f);
	}

	if (TEST_FLAG(flags, _distant_lighting_artificially_bright_bit))
	{
		brighten_real_rgb_color(&lighting->ambient_color, 0.2f);
		brighten_real_rgb_color(&lighting->distant_lights[0].color, 0.3f);
		brighten_real_rgb_color(&lighting->distant_lights[1].color, 0.2f);
	}
}

static void brighten_real_rgb_color(real_rgb_color *color, real fraction)
{
	real maximum_component = MAX(color->red, MAX(color->green, color->blue));
	real color_scale = 1.0f + fraction;

	if (maximum_component * color_scale > 1.0f)
	{
		color_scale = 1.0f / maximum_component;
	}
	else if (maximum_component * color_scale < fraction)
	{
		color_scale = fraction / maximum_component;
	}

	color->red *= color_scale;
	color->green *= color_scale;
	color->blue *= color_scale;
}

static void light_update_bounding_sphere(long light_index)
{
	light_geometry light_geometry;
	point_light *light = light_get(light_index);
	light_definition const *definition = light_definition_get(light->definition_index);

	if (light->state.offset_origin_distance > 0.0f)
	{
		match_assert(THIS_FILE, 2970, !TEST_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit));
		match_assert(THIS_FILE, 2971, light->object_index == NONE);
		match_assert(THIS_FILE, 2972, light->object_attachment_index == NONE);
	}

	light_get_geometry(light_index, &light_geometry);
	if (light_type_is_spherical(light_geometry.geometry_type))
	{
		real bounding_radius;

		if (TEST_FLAG(definition->flags, _light_no_specular_bit))
		{
			bounding_radius = light_geometry.spherical.diffuse_radius;
		}
		else
		{
			bounding_radius = MAX(light_geometry.spherical.diffuse_radius, light_geometry.spherical.specular_radius);
		}
		bounding_radius *= definition->geometry.size_modifier_upper_bound;
		bounding_radius = MAX(bounding_radius, definition->minimum_bounding_radius);

		if (light->state.offset_origin_distance > 0.0f)
		{
			light->bounding_center = light->state.offset_origin;
			light->bounding_radius = light->state.offset_origin_distance + bounding_radius;
		}
		else
		{
			light->bounding_center = light->state.position;
			light->bounding_radius = bounding_radius;
		}
		light->origin = light->bounding_center;
	}
	else
	{
		real bounding_radius;

		light_build_intermediate_geometry(&light->state, definition, &light_geometry);
		{
			real cutoff_d = light_geometry.frustum.cutoff_distance;
			real cutoff_w = light_geometry.intermediate.frustum.projection.i * 2.0f * light_geometry.frustum.cutoff_distance + light_geometry.intermediate.frustum.size.i;
			real cutoff_h = light_geometry.intermediate.frustum.inverse_aspect * cutoff_w;
			real sign_w = dot_product3d(&light_geometry.intermediate.basis_right, &light_geometry.intermediate.frustum.skew) >= 0.0f ? 1.0f : -1.0f;
			real sign_h = dot_product3d(&light->state.up, &light_geometry.intermediate.frustum.skew) >= 0.0f ? 1.0f : -1.0f;
			real_vector3d normalized_skew = light_geometry.intermediate.frustum.skew;
			real_point3d farthest_point;

			normalize3d(&normalized_skew);
			point_from_line3d(global_origin3d, &normalized_skew, cutoff_d, &farthest_point);
			point_from_line3d(&farthest_point, &light_geometry.intermediate.basis_right, 0.5f * sign_w * cutoff_w, &farthest_point);
			point_from_line3d(&farthest_point, &light->state.up, 0.5f * sign_h * cutoff_h, &farthest_point);
			bounding_radius = magnitude3d((real_vector3d const *)&farthest_point);
		}
		bounding_radius *= definition->geometry.size_modifier_upper_bound;
		bounding_radius = MAX(bounding_radius, definition->minimum_bounding_radius);

		if (light->state.offset_origin_distance > 0.0f)
		{
			light->bounding_center = light->state.offset_origin;
			light->bounding_radius = bounding_radius;
		}
		else
		{
			light->bounding_center = light->state.position;
			light->bounding_radius = bounding_radius;
		}
		light->origin = light->bounding_center;
	}
}

long cluster_get_first_light(long *state, long cluster_index)
{
	return cluster_partition_get_first_datum(&light_cluster_partition, state, (short)cluster_index);
}

long cluster_get_next_light(long *state)
{
	return cluster_partition_get_next_datum(&light_cluster_partition, state);
}

long lights_iterate_first_index(void)
{
	return data_next_index(light_data, NONE);
}

long lights_iterate_next_index(long light_index)
{
	return data_next_index(light_data, light_index);
}

void light_get_bounding_sphere(long light_index, real_point3d *position, real *radius)
{
	point_light const *light = light_get(light_index);

	*position = light->bounding_center;
	*radius = light->bounding_radius;
}

void light_marker_begin(void)
{
	match_assert(THIS_FILE, 3102, !lights_globals.marker_initialized);
	lights_globals.marker++;
	lights_globals.marker_initialized = true;
}

bool light_unmarked(long light_index)
{
	point_light const *light = light_get(light_index);

	match_assert(THIS_FILE, 3113, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		return true;
	}

	return false;
}

bool light_mark(long light_index)
{
	point_light *light = light_get(light_index);

	match_assert(THIS_FILE, 3129, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		light->marker = lights_globals.marker;
		return true;
	}

	return false;
}

void light_marker_end(void)
{
	match_assert(THIS_FILE, 3144, lights_globals.marker_initialized);
	lights_globals.marker_initialized = false;
}

void render_debug_light(long debug_light_type, long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry)
{
	point_light const *light = light_get(light_index);
	real_argb_color const *primary_color = global_real_argb_yellow;
	real_argb_color const *secondary_color = global_real_argb_orange;
	bool inactive = state->illumination_fade == 0.0f && state->shadow_fade == 0.0f;

	if (debug_light_type == _debug_light_simple)
	{
		primary_color = global_real_argb_lightblue;
		secondary_color = global_real_argb_blue;
	}
	else if (debug_light_type == _debug_light_outside_map)
	{
		primary_color = global_real_argb_red;
		secondary_color = global_real_argb_red;
	}

	OLD_render_debug_sphere(true, &light->bounding_center, light->bounding_radius,
		inactive ? global_real_argb_red : (light->precomputed_structure_visibility_block_index != NONE ? global_real_argb_pink : global_real_argb_green));

	if (definition->minimum_bounding_radius > 0.0f)
	{
		OLD_render_debug_sphere(true, &state->position, definition->minimum_bounding_radius, global_real_argb_white);
	}

	OLD_render_debug_vector(true, &state->position, &state->forward, 0.1f, global_real_argb_yellow);
	OLD_render_debug_vector(true, &state->position, &state->up, 0.1f, global_real_argb_orange);
	OLD_render_debug_vector(true, &state->position, &geometry->intermediate.basis_right, 0.1f, global_real_argb_purple);

	if (light_type_is_spherical(geometry->geometry_type))
	{
		OLD_render_debug_sphere(true, &state->position, geometry->intermediate.spherical.diffuse_radius, inactive ? global_real_argb_red : primary_color);
		if (!TEST_FLAG(definition->flags, _light_no_specular_bit) &&
			geometry->intermediate.spherical.specular_radius > 0.0f &&
			geometry->intermediate.spherical.specular_radius != geometry->intermediate.spherical.diffuse_radius)
		{
			OLD_render_debug_sphere(true, &state->position, geometry->intermediate.spherical.specular_radius, secondary_color);
		}
	}
	else
	{
		bitmap_data const *gel = NULL;
		real gel_aspect = 1.0f;
		real near_d = 0.0f;
		real near_w = geometry->intermediate.frustum.size.i;
		real near_h = geometry->intermediate.frustum.size.j;
		real falloff_d = geometry->frustum.falloff_distance;
		real falloff_w = geometry->intermediate.frustum.projection.i * 2.0f * geometry->frustum.falloff_distance + geometry->intermediate.frustum.size.i;
		real falloff_h = geometry->intermediate.frustum.inverse_aspect * falloff_w;
		real cutoff_d = geometry->frustum.cutoff_distance;
		real cutoff_w = geometry->intermediate.frustum.projection.i * 2.0f * geometry->frustum.cutoff_distance + geometry->intermediate.frustum.size.i;
		real cutoff_h = geometry->intermediate.frustum.inverse_aspect * cutoff_w;
		real_point3d near_v[k_vertices_per_quadrilateral_count];
		real_point3d falloff_v[k_vertices_per_quadrilateral_count];
		real_point3d cutoff_v[k_vertices_per_quadrilateral_count];
		real_vector3d unit_skew_vector;
		long i;

		if (definition->gel.map.index != NONE)
		{
			gel = TAG_BLOCK_GET_ELEMENT(&((bitmap_group *)tag_get(BITMAP_GROUP_TAG, definition->gel.map.index))->bitmaps, 0, bitmap_data);
			gel_aspect = (real)gel->width / (real)gel->height;
		}

		unit_skew_vector = geometry->intermediate.frustum.skew;
		normalize3d(&unit_skew_vector);

		for (i = 0; i < k_vertices_per_quadrilateral_count; i++)
		{
			long const itab[k_vertices_per_quadrilateral_count] = { 0, 1, 3, 2 };
			real const dx = 0.5f * (TEST_FLAG(itab[i], 0) ? 1.0f : -1.0f);
			real const dy = 0.5f * (TEST_FLAG(itab[i], 1) ? 1.0f : -1.0f);

			point_from_line3d(&state->position, &unit_skew_vector, near_d, &near_v[i]);
			point_from_line3d(&state->position, &unit_skew_vector, falloff_d, &falloff_v[i]);
			point_from_line3d(&state->position, &unit_skew_vector, cutoff_d, &cutoff_v[i]);
			point_from_line3d(&near_v[i], &geometry->intermediate.basis_right, (dx * near_w), &near_v[i]);
			point_from_line3d(&falloff_v[i], &geometry->intermediate.basis_right, (dx * falloff_w), &falloff_v[i]);
			point_from_line3d(&cutoff_v[i], &geometry->intermediate.basis_right, (dx * cutoff_w), &cutoff_v[i]);
			point_from_line3d(&near_v[i], &state->up, (dy * near_h), &near_v[i]);
			point_from_line3d(&falloff_v[i], &state->up, (dy * falloff_h), &falloff_v[i]);
			point_from_line3d(&cutoff_v[i], &state->up, (dy * cutoff_h), &cutoff_v[i]);
		}

		OLD_render_debug_polygon_edges(near_v, NUMBEROF(near_v), primary_color);
		OLD_render_debug_polygon_edges(falloff_v, NUMBEROF(falloff_v), secondary_color);
		OLD_render_debug_polygon_edges(cutoff_v, NUMBEROF(cutoff_v), primary_color);
		for (i = 0; i < k_vertices_per_quadrilateral_count; i++)
		{
			OLD_render_debug_line(true, &near_v[i], &cutoff_v[i], primary_color);
		}
	}
}

static void lightmap_sample_debug_spray_proc(collision_result *collision, void *userdata)
{
	real_point3d position;
	real_vector3d const *sample_vectors;
	real_point3d sample_point;
	real s;
	real t;
	long lightmap_group_index;
	long cluster_index;
	long part_index;
	long part_strip_index;
	long lightmap_triangle_index;

	if (collision->type == _collision_result_structure)
	{
		collision->object_index = NONE;
	}

	point_from_line3d(&collision->point, global_up3d, 0.1f, &position);
	sample_vectors = &lightmap_sample_raycast_down;

	if (global_structure_lightmap_get() && structure_test_vector(&position, &lightmap_sample_raycast_down, &sample_point, true, &lightmap_group_index, &cluster_index, &part_index, &part_strip_index, &lightmap_triangle_index, &s, &t))
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);

		if (structure_bsp_cluster_data_available(cluster))
		{
			structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);
			structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
			structure_lightmap_section const *lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);

			if (lightmap_section->bitmap_index != NONE && structure_lightmap_section_data_available(lightmap_section))
			{
				geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure_bsp->materials, part->material_index, geometry_material);
				long diffuse_map_index = geometry_material_get_diffuse_map_index(material);
				bitmap_data *diffuse_bitmap = diffuse_map_index != NONE ? bitmap_group_try_and_get_bitmap(diffuse_map_index, 0) : NULL;

				if (lightmap_section->bitmap_index != NONE)
				{
					structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);
					bitmap_data *lightmap_bitmap = bitmap_group_try_and_get_bitmap(lightmap_group->bitmap_group.index, (short)lightmap_section->bitmap_index);
					real_rgb_color diffuse_color = *global_real_rgb_pink;
					real fake_sunlight;

					if (lightmap_bitmap && texture_cache_bitmap_high_resolution_loaded(lightmap_bitmap))
					{
						real_argb_color lightmap_color;

						if (diffuse_bitmap && texture_cache_bitmap_high_resolution_loaded(diffuse_bitmap))
						{
							sample_diffuse_texture(cluster, cluster_data, diffuse_bitmap, part_index, part_strip_index, s, t, &diffuse_color);
						}
						else if (diffuse_bitmap)
						{
							texture_cache_bitmap_high_resolution_load(diffuse_bitmap);
						}

						sample_lightmap(cluster, cluster_data, lightmap_section, lightmap_section_data, lightmap_bitmap, lightmap_triangle_index, s, t, &lightmap_color.rgb, &fake_sunlight);
						lightmap_color.alpha = 1.0f;
						{
							real distance = distance3d(&render.camera.position, &collision->point);
							real scale = distance * 0.01;

							OLD_render_debug_point(true, &collision->point, scale, &lightmap_color);
						}
					}
				}
			}
		}
	}
}
