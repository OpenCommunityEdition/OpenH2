/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_lights.h"
#include "render/render_objects.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_lights.h"
#include "structures/cluster_partitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "visibility/visibility.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"
#ifndef TAG_BUILD
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\objects\\lights.cpp"

/* Whether debug_light_passes shows the text of the rasterizer. */
#define DEBUG_LIGHT_RASTERIZER_STRING true

enum
{
	MAXIMUM_LENS_FLARES_PER_LIGHT = 1
};

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct lights_game_globals_definition
{
	bool can_use_flashlight;
	long game_time_at_last_flashlight_change;
	bool render_lights;
};

/* ---------- prototypes */

static long light_place(long scenario_light_index, bool create_lightmap_lights);
static long light_new_from_scenario(long definition_index, long scenario_light_index, bool create_lightmap_lights, s_scenario_light const *scenario_light_object);
static void light_update_state(long light_index);
static void light_prepare_for_window(long light_index);
static void light_update_bounding_sphere(long light_index);
static void light_calculate_lod_bounding_sphere(long light_index);
static void light_delete_internal(long light_index, bool maintain_unattached_list);
static void light_submit_lens_flares(long light_index, short flags);
static bool light_get_frustum_points(long light_index, real_point3d *out_points, long max_points);

/* ---------- globals */

extern unsigned long g_invalid_scenario_lights[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIGHTS_PER_MAP)];

static real const k_light_illumination_fade_distances[k_number_of_light_distance_fadings] = { 20.0f, 15.0f, 10.0f, 5.0f, 0.0f };
static real const k_light_shadow_fade_distances[k_number_of_light_distance_fadings] = { 15.0f, 10.0f, 7.0f, 3.0f, 0.0f };
static real const k_light_shadow_quality_fade_distances[k_number_of_light_distance_fadings] = { 2.5f, 2.0f, 1.5f, 1.0f, 0.5f };
static real const k_light_specular_fade_distances[k_number_of_light_distance_fadings] = { 2.5f, 2.0f, 1.5f, 1.0f, 0.5f };
static real const k_light_shadow_tap_fade_distances[k_number_of_light_distance_fadings] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

unsigned long g_invalid_scenario_lights[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIGHTS_PER_MAP)];
bool light_debug_local_light_basis = false;
struct
{
	bool marker_initialized;
	long marker;
} lights_globals;
s_data_array *light_data;
cluster_partition light_cluster_partition;
lights_game_globals_definition *lights_game_globals;

/* ---------- code */

void lights_initialize(void)
{
	light_data = data_new("lights", MAXIMUM_LIGHTS_PER_MAP, sizeof(light_datum), 0, THIS_FILE, 103, g_gamestate_allocation);
	lights_game_globals = (lights_game_globals_definition *)game_state_malloc("lights globals", NULL, sizeof(lights_game_globals_definition));
	match_malloc_assert(THIS_FILE, 106, light_data);
	match_malloc_assert(THIS_FILE, 107, lights_game_globals);

	lights_game_globals->render_lights = true;

	if (light_data != NULL)
	{
		cluster_partition_new(&light_cluster_partition, "light", 0);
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
	lights_game_globals->can_use_flashlight = false;
	lights_game_globals->game_time_at_last_flashlight_change = 0;
}

void lights_dispose_from_old_map(void)
{
	data_make_invalid(light_data);
	cluster_partition_make_invalid(&light_cluster_partition);
}

s_data_array *lights_get_data_array(void)
{
	match_assert(THIS_FILE, 158, light_data);
	match_assert(THIS_FILE, 159, light_data->valid);

	return light_data;
}

void lights_initialize_for_new_structure_bsp(void)
{
	c_data_iterator<light_datum> light_iterator;

	csmemset(g_invalid_scenario_lights, 0, sizeof(g_invalid_scenario_lights));

	light_iterator.begin(light_data);
	while (light_iterator.next())
	{
		long light_index = light_iterator.get_index();
		light_datum const *light = light_iterator.get_datum();

		if (light->attached_object_index != NONE || light->unattached_object_index != NONE)
		{
			/* its object connects it */
		}
		else
		{
			match_assert(THIS_FILE, 186, !TEST_BIT(light->flags, _light_connected_to_map_bit));
			light_reconnect_to_map(light_index);
		}
	}
}

void lights_dispose_from_old_structure_bsp(void)
{
	c_data_iterator<light_datum> light_iterator;

	light_iterator.begin(light_data);
	while (light_iterator.next())
	{
		long light_index = light_iterator.get_index();
		light_datum const *light = light_iterator.get_datum();

		if (light->attached_object_index != NONE || light->unattached_object_index != NONE)
		{
			/* its object disconnects it */
		}
		else
		{
			if (TEST_BIT(light->flags, _light_connected_to_map_bit))
			{
				light_disconnect_from_map(light_index);
			}
			match_assert(THIS_FILE, 219, !TEST_BIT(light->flags, _light_connected_to_map_bit));
		}
	}
}

void lights_delete_all(void)
{
	c_data_iterator<light_datum> light_iterator;

	light_iterator.begin(light_data);
	while (light_iterator.next())
	{
		long light_index = light_iterator.get_index();
		light_datum const *light = light_iterator.get_datum();

		if (light->attached_object_index != NONE)
		{
			/* its object deletes it */
		}
		else
		{
			light_delete(light_index);
		}
	}
}

bool lights_enable(bool enable)
{
	lights_game_globals->render_lights = enable;

	return enable;
}

long light_new_attached(long definition_index, long object_index, short object_attachment_index, string_id object_function_reference, short object_change_color_reference)
{
	light_definition const *light_definition = light_definition_get(definition_index);
	match_assert(THIS_FILE, 267, light_definition);
	long light_index = NONE;
	bool place_lightmap_lights = game_mode_get() == _game_mode_tool || game_mode_get() == _game_mode_editor;
	bool light_is_lightmap_only = light_definition->radiosity.default_lightmap_setting == _light_default_lightmap_setting_static;

	match_assert(THIS_FILE, 273, object_change_color_reference>=0 && object_change_color_reference<NUMBER_OF_CHANGE_COLOR_REFERENCES);

	if (TEST_BIT(light_definition->flags, _light_no_illumination_bit) && light_definition->lens_flare.index == NONE)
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
			light_datum *light = light_get(light_index);

			light->flags = 0;
			light->definition_index = definition_index;
			light->creation_time = NONE;
			light->scenario_light_index = NONE;
			light->attached_object_index = object_index;
			light->object_attachment_index = object_attachment_index;
			light->object_function_reference = object_function_reference;
			light->object_change_color_reference = object_change_color_reference;
			light->unattached_object_index = NONE;
			light->object_node_index = NONE;
			light->state.current_scale = 1.0f;
			light->state.maximum_scale = 1.0f;
			SET_FLAG(light->flags, _light_dynamic_bit, !TEST_BIT(light_definition->flags, _light_no_illumination_bit));
			SET_FLAG(light->flags, _light_has_duration_bit, false);
			light->first_cluster_reference_index = NONE;

			light_update_state(light_index);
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
		light_datum *light = light_get(light_index);
		light_definition const *definition = light_definition_get(definition_index);

		light->flags = 0;
		light->definition_index = definition_index;
		light->creation_time = game_time_get();
		light->scenario_light_index = NONE;
		light->attached_object_index = NONE;
		light->object_attachment_index = NONE;
		light->object_function_reference = _string_id_empty_string;
		light->object_change_color_reference = 0;
		light->state.current_scale = scale;
		light->state.maximum_scale = scale;
		SET_FLAG(light->flags, _light_dynamic_bit, true);
		SET_FLAG(light->flags, _light_has_duration_bit, definition->effect.duration > 0.0f);
		light->first_cluster_reference_index = NONE;

		if (object_index == NONE)
		{
			match_assert(THIS_FILE, 356, node_index == NONE);

			light->state.position = *position;
			point_from_line3d(position, forward, 1.0f, &light->state.target_position);
			light->state.forward = *forward;
			light->state.up = *up;
			light->unattached_object_index = NONE;
			light->object_node_index = NONE;
		}
		else
		{
			object_datum *object = object_get(object_index);

			match_assert(THIS_FILE, 369, node_index != NONE);

			light->node_relative_position = *position;
			light->node_relative_forward = *forward;
			light->node_relative_up = *up;
			light->unattached_object_index = object_index;
			light->object_node_index = node_index;
			object->object.flags.set(_object_has_unattached_lights_bit, true);
		}

		light_update_state(light_index);
		light->marker = lights_globals.marker - 1;
		light->precomputed_structure_visibility_block_index = NONE;
	}

	return light_index;
}

static long light_new_from_scenario(long definition_index, long scenario_light_index, bool create_lightmap_lights, s_scenario_light const *scenario_light_object)
{
	light_definition const *definition = light_definition_get(definition_index);
	match_assert(THIS_FILE, 399, definition);
	long light_index = NONE;
	bool place_light = true;

	if (TEST_BIT(definition->flags, _light_no_illumination_bit))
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

	match_assert(THIS_FILE, 420, scenario_light_index != NONE);

	if (place_light)
	{
		light_datum *light;

		light_index = datum_new(light_data);
		if (light_index != NONE)
		{
			light_geometry geometry;

			light = light_get(light_index);
			light->flags = 0;
			light->definition_index = definition_index;
			light->creation_time = NONE;
			light->scenario_light_index = scenario_light_index;
			light->attached_object_index = NONE;
			light->object_attachment_index = NONE;
			light->unattached_object_index = NONE;
			light->object_node_index = NONE;
			light->object_function_reference = _string_id_empty_string;
			light->object_change_color_reference = 0;
			light->state.current_scale = 1.0f;
			light->state.maximum_scale = 1.0f;
			SET_FLAG(light->flags, _light_dynamic_bit, true);
			SET_FLAG(light->flags, _light_uses_ray_stepping_bit, true);
			SET_FLAG(light->flags, _light_has_duration_bit, false);
			SET_FLAG(light->flags, _light_cinematic_only_bit, TEST_BIT(scenario_light_object->light.flags, _scenario_light_cinematic_only_bit));
			light->first_cluster_reference_index = NONE;

			light_get_geometry(light_index, &geometry);
			{
				real_matrix4x3 matrix;
				real_vector3d target_vector;
				real target_distance;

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
				point_from_line3d(&light->state.position, &target_vector, target_distance, &light->state.target_position);

				/* keeps a light that casts shadows out of the surface it is on */
				if (!TEST_BIT(definition->flags, _light_no_illumination_bit) && !TEST_BIT(definition->flags, _light_no_shadow_bit))
				{
					point_from_line3d(&light->state.position, &target_vector, 0.001f, &light->state.position);
				}
			}

			light_update_state(light_index);
			light->marker = lights_globals.marker - 1;
			light->precomputed_structure_visibility_block_index = NONE;
		}
	}

	return light_index;
}

static long light_place(long scenario_light_index, bool create_lightmap_lights)
{
	scenario const *current_scenario = global_scenario_get();
	s_scenario_light const *scenario_light_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 643, current_scenario)->lights, scenario_light_index, s_scenario_light const);
	long light_index = NONE;

	match_assert(THIS_FILE, 645, scenario_light_object);

	long palette_entry_index = scenario_light_object->header.palette_entry_index;

	if (palette_entry_index != NONE && palette_entry_index >= 0 && palette_entry_index < current_scenario->lights_palette.count)
	{
		scenario_object_palette_entry const *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 652, current_scenario)->lights_palette, palette_entry_index, scenario_object_palette_entry const);

		if (palette_entry->reference.index != NONE)
		{
			light_index = light_new_from_scenario(palette_entry->reference.index, scenario_light_index, create_lightmap_lights, scenario_light_object);
		}
	}

	return light_index;
}

void light_delete(long light_index)
{
	light_delete_internal(light_index, true);
}

bool light_find_valid_point(real_point3d const *position, real_point3d const *target_position, real_point3d *out_valid_position, real *out_offset_distance)
{
	match_assert(THIS_FILE, 540, out_valid_position);
	match_assert(THIS_FILE, 541, out_offset_distance);

	bool inside_world = false;
	real_vector3d target_vector;
	real target_distance;
	real current_offset = 0.0f;
	real offset_step = 0.001f;

	vector_from_points3d(position, target_position, &target_vector);
	target_distance = normalize3d(&target_vector);

	while (target_distance > 0.0f && current_offset < target_distance)
	{
		real_point3d test_point;
		location location;

		point_from_line3d(position, &target_vector, current_offset, &test_point);
		scenario_location_from_point(&location, &test_point);
		if (location.cluster_index != NONE)
		{
			*out_offset_distance = current_offset;
			*out_valid_position = test_point;
			inside_world = true;
			break;
		}
		else
		{
			current_offset += offset_step;
			offset_step = MIN(offset_step * 2.0f, 0.1f);
		}
	}

	return inside_world;
}

bool light_update_from_scenario(long scenario_light_index)
{
	long light_index = NONE;
	c_data_iterator<light_datum> point_light_iterator;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		light_datum const *light = point_light_iterator.get_datum();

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
	c_data_iterator<light_datum> iterator;
	long deleted_light_index;

	iterator.begin(light_data);
	deleted_light_index = NONE;
	while (iterator.next())
	{
		light_datum *light = iterator.get_datum();

		if (light->scenario_light_index == scenario_light_index)
		{
			deleted_light_index = iterator.get_index();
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

void lights_place(long game_mode)
{
	scenario *scenario = global_scenario_get();
	long scenario_light_index;
	bool create_lightmap_lights = game_mode == _game_mode_tool || game_mode == _game_mode_editor;

	for (scenario_light_index = 0; scenario_light_index < scenario->lights.count; scenario_light_index++)
	{
		light_place(scenario_light_index, create_lightmap_lights);
	}
}

real light_get_fade_distance_value(real_point3d const *center, real radius, long light_definition_fade_setting, real fade_range, real const *fade_distances)
{
	match_assert(THIS_FILE, 740, fade_distances);
	match_assert(THIS_FILE, 741, light_definition_fade_setting>=0 && light_definition_fade_setting<k_number_of_light_distance_fadings);

	real_vector3d eye_to_light;
	real distance;

	vector_from_points3d(&render.camera.position, center, &eye_to_light);
	distance = magnitude3d(&eye_to_light) - radius - fade_distances[light_definition_fade_setting];

	return 1.0f - PIN(distance / MAX(fade_range, 0.1f), 0.0f, 1.0f);
}

void light_compute_animation(unsigned long seed, light_animation_parameters const *animation_parameters, real scale, real *animation_brightness, real_rgb_color *animation_color, real_vector2d *animation_gel_translation)
{
	real time;

	match_assert(THIS_FILE, 760, animation_parameters);
	match_assert(THIS_FILE, 761, animation_color);

	if (TEST_BIT(animation_parameters->flags, _light_animation_synchronized_bit))
	{
		time = (real)game_time_get() * game_tick_length();
	}
	else
	{
		long time_offset = (seed * 4999) & LONG_MAX;

		time_offset %= 60 * game_tick_rate();
		time = (real)(game_time_get() + time_offset) * game_tick_length();
	}

	if (animation_parameters->brightness_animations.count > 0)
	{
		light_brightness_animation_parameters const *brightness_animation = TAG_BLOCK_GET_ELEMENT(&animation_parameters->brightness_animations, 0, light_brightness_animation_parameters const);
		real brightness = brightness_animation->function.map_to_output_range(brightness_animation->function.evaluate(time, scale));

		*animation_brightness = *animation_brightness * brightness;
	}

	if (animation_parameters->color_animations.count > 0)
	{
		light_color_animation_parameters const *color_animation = TAG_BLOCK_GET_ELEMENT(&animation_parameters->color_animations, 0, light_color_animation_parameters const);
		pixel32 color = color_animation->function.evaluate_color(color_animation->function.evaluate(time, scale));

		animation_color->red = ((color >> 16) & 0xFF) / 255.0f * animation_color->red;
		animation_color->green = ((color >> 8) & 0xFF) / 255.0f * animation_color->green;
		animation_color->blue = (color & 0xFF) / 255.0f * animation_color->blue;
	}

	if (animation_parameters->gel_animations.count > 0)
	{
		light_gel_animation_parameters const *gel_animation = TAG_BLOCK_GET_ELEMENT(&animation_parameters->gel_animations, 0, light_gel_animation_parameters const);

		animation_gel_translation->i = gel_animation->x_function.evaluate_and_map_to_output_range(time, scale);
		animation_gel_translation->j = gel_animation->y_function.evaluate_and_map_to_output_range(time, scale);
	}
}

static void light_update_state(long light_index)
{
	light_datum *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);
	match_assert(THIS_FILE, 814, light_definition);
	long object_index = NONE;
	object_datum const *object = NULL;

	if (light->attached_object_index != NONE)
	{
		object_index = light->attached_object_index;
		object = object_get(object_index);
	}
	else if (light->unattached_object_index != NONE)
	{
		object_index = light->unattached_object_index;
		object = object_get(object_index);
	}

	if (light->object_attachment_index != NONE)
	{
		real_argb_color argb_diffuse_lower_bound;
		real_argb_color argb_diffuse_upper_bound;
		real_argb_color argb_specular_lower_bound;
		real_argb_color argb_specular_upper_bound;
		real_rgb_color light_change_color = *global_real_rgb_white;

		argb_diffuse_lower_bound.rgb = light_definition->color.diffuse_lower_bound;
		argb_diffuse_upper_bound.rgb = light_definition->color.diffuse_upper_bound;
		argb_diffuse_lower_bound.alpha = argb_diffuse_upper_bound.alpha = 1.0f;
		argb_specular_lower_bound.rgb = light_definition->color.specular_lower_bound;
		argb_specular_upper_bound.rgb = light_definition->color.specular_upper_bound;
		argb_specular_lower_bound.alpha = argb_specular_upper_bound.alpha = 1.0f;

		object_get_function_value(object_index, light->object_function_reference, &light->state.current_scale);
		object_get_change_color(object_index, light->object_change_color_reference, &light_change_color);
		rgb_colors_interpolate_and_scale(&light->state.diffuse_color, light_definition->color.interpolation_flags, &argb_diffuse_lower_bound, &argb_diffuse_upper_bound, &light_change_color, light->state.current_scale);
		rgb_colors_interpolate_and_scale(&light->state.specular_color, light_definition->color.interpolation_flags, &argb_specular_lower_bound, &argb_specular_upper_bound, &light_change_color, light->state.current_scale);
		scalars_interpolate(light_definition->color.brightness_lower_bound, light_definition->color.brightness_upper_bound, light->state.current_scale, &light->state.brightness);
	}
	else if (TEST_BIT(light->flags, _light_has_duration_bit))
	{
		real elapsed_fraction;

		match_assert(THIS_FILE, 881, light_definition->effect.duration>0.0f);

		elapsed_fraction = (real)(game_time_get() - light->creation_time) / game_seconds_to_ticks_real(light_definition->effect.duration);
		light->state.current_scale = (1.0f - transition_function_evaluate(light_definition->effect.falloff_function, elapsed_fraction)) * light->state.maximum_scale;
		rgb_colors_interpolate(&light->state.diffuse_color, light_definition->color.interpolation_flags, &light_definition->color.diffuse_lower_bound, &light_definition->color.diffuse_upper_bound, light->state.current_scale);
		rgb_colors_interpolate(&light->state.specular_color, light_definition->color.interpolation_flags, &light_definition->color.specular_lower_bound, &light_definition->color.specular_upper_bound, light->state.current_scale);
		scalars_interpolate(light_definition->color.brightness_lower_bound, light_definition->color.brightness_upper_bound, light->state.current_scale, &light->state.brightness);
	}
	else
	{
		light->state.current_scale = light->state.maximum_scale;
		light->state.diffuse_color = light_definition->color.diffuse_upper_bound;
		light->state.specular_color = light_definition->color.specular_upper_bound;
		light->state.brightness = light_definition->color.brightness_upper_bound;
	}

	light_compute_animation(light_index, &light_definition->animation, light->state.current_scale, &light->state.brightness, &light->state.diffuse_color, &light->state.gel_translation);

	light->state.fade = 0.0f;
	if (object != NULL)
	{
		long parent_object_index = object_get_ultimate_parent(object_index);

		if (FLAG(object_get(parent_object_index)->object.object_identifier.get_type()) & _object_mask_unit)
		{
			unit_datum const *unit = unit_get(parent_object_index);

			if (unit->unit.active_camouflage > 0.0f && !TEST_BIT(light_definition_get(light->definition_index)->flags, _light_dont_fade_active_camouflage_bit))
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

	light->state.size_modifier = (1.0f - light->state.current_scale) * light_definition->geometry.size_modifier_lower_bound
		+ light->state.current_scale * light_definition->geometry.size_modifier_upper_bound;

	{
		bool active = false;

		if (TEST_BIT(light->flags, _light_dynamic_bit) && light->state.size_modifier > 0.0f)
		{
			active = light->state.diffuse_color.red != 0.0f || light->state.diffuse_color.green != 0.0f || light->state.diffuse_color.blue != 0.0f
				|| light->state.specular_color.red != 0.0f || light->state.specular_color.green != 0.0f || light->state.specular_color.blue != 0.0f;
		}

		if (active && !TEST_BIT(light->flags, _light_active_bit))
		{
			bool connect_to_map = true;

			SET_FLAG(light->flags, _light_active_bit, true);
			if (object_index != NONE)
			{
				if (object_is_hidden(object_index))
				{
					connect_to_map = false;
				}
				else
				{
					connect_to_map = object_is_connected_to_map(object_index);
				}
			}

			if (connect_to_map && objects_can_connect_to_map())
			{
				light_reconnect_to_map(light_index);
			}
		}
		else if (!active && TEST_BIT(light->flags, _light_active_bit))
		{
			if (TEST_BIT(light->flags, _light_connected_to_map_bit))
			{
				light_disconnect_from_map(light_index);
			}
			SET_FLAG(light->flags, _light_active_bit, false);
		}
	}
}

void lights_update(void)
{
	static long maximum_light_count = 32;
	long game_time = game_time_get();
	long light_index;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_lights);

	if (light_data->actual_count > maximum_light_count)
	{
		maximum_light_count = light_data->actual_count + 10;
		data_mine_insert_memory_usage("LIGHT COUNT", light_data->actual_count);
	}

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		light_datum const *light = light_get(light_index);
		light_definition const *light_definition = light_definition_get(light->definition_index);

		if (light->attached_object_index != NONE)
		{
			object_datum const *object = object_get(light->attached_object_index);

			match_assert(THIS_FILE, 1098, TEST_FLAG(object->object.flags, _object_has_attached_lights_bit));
		}
		else if (light->unattached_object_index != NONE)
		{
			object_datum const *object = object_get(light->unattached_object_index);

			match_assert(THIS_FILE, 1105, TEST_FLAG(object->object.flags, _object_has_unattached_lights_bit));
		}

		light_update_state(light_index);

		if (TEST_BIT(light->flags, _light_connected_to_map_bit))
		{
			bool requires_motion = false;

			if (light->attached_object_index != NONE)
			{
				object_header_datum const *object_header = DATUM_GET(object_header_data, light->attached_object_index, object_header_datum const);

				requires_motion = TEST_BIT(object_header->flags, _object_header_requires_motion_bit);
			}
			else if (light->unattached_object_index != NONE)
			{
				object_header_datum const *object_header = DATUM_GET(object_header_data, light->unattached_object_index, object_header_datum const);

				requires_motion = TEST_BIT(object_header->flags, _object_header_requires_motion_bit);
			}

			if (requires_motion)
			{
				light_disconnect_from_map(light_index);
				light_reconnect_to_map(light_index);
			}
		}

		if (TEST_BIT(light->flags, _light_active_bit) && light->location.cluster_index == NONE && TEST_BIT(light_definition->flags, _light_force_inside_world_bit))
		{
			light_geometry geometry;
			bool geometry_initialized = false;

			if (light_build_render_geometry(light_index, &geometry, true, &geometry_initialized))
			{
				match_assert(THIS_FILE, 1151, geometry_initialized);
				render_debug_light(_debug_light_outside_map, light_index, &light->state, light_definition, &geometry);
			}
		}

		if (TEST_BIT(light->flags, _light_has_duration_bit) && (real)(game_time - light->creation_time) > game_seconds_to_ticks_real(light_definition->effect.duration))
		{
			light_delete(light_index);
		}
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_lights);
}

static void light_prepare_for_window(long light_index)
{
	light_datum *light = light_get(light_index);
	light_definition const *light_definition = light_definition_get(light->definition_index);
	match_assert(THIS_FILE, 1037, light_definition);

	light->state.illumination_fade = light_get_fade_distance_value(&light->lod_sphere_center, light->lod_sphere_radius, light_definition->distance_fading.illumination_fade, 10.0f, k_light_illumination_fade_distances);
	light->state.shadow_fade = light_get_fade_distance_value(&light->lod_sphere_center, light->lod_sphere_radius, light_definition->distance_fading.shadow_fade, 5.0f, k_light_shadow_fade_distances);
	light->state.shadow_quality_fade = light_get_fade_distance_value(&light->lod_sphere_center, light->lod_sphere_radius, light_definition->distance_fading.shadow_fade, light->lod_sphere_radius, k_light_shadow_quality_fade_distances);
	light->state.specular_fade = light_get_fade_distance_value(&light->lod_sphere_center, light->lod_sphere_radius, light_definition->distance_fading.specular_fade, 1.0f, k_light_specular_fade_distances);
	light->state.shadow_tap_fade = light_get_fade_distance_value(&light->lod_sphere_center, light->lod_sphere_radius, _light_distance_fading_very_far, light->lod_sphere_radius * 0.5f, k_light_shadow_tap_fade_distances);

	if (light->state.shadow_fade > light->state.illumination_fade)
	{
		light->state.shadow_fade = light->state.illumination_fade;
	}
	if (light->state.specular_fade > light->state.shadow_fade)
	{
		light->state.specular_fade = light->state.shadow_fade;
	}
	if (render_lights_specular_fade_disable)
	{
		light->state.specular_fade = 1.0f;
	}
}

void lights_prepare_for_window(void)
{
	for (long light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		light_datum const *light = light_get(light_index);

		if (TEST_BIT(light->flags, _light_active_bit))
		{
			light_prepare_for_window(light_index);
		}
	}
}

bool light_is_static_light(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool static_light = false;

	if (light->scenario_light_index != NONE)
	{
		static_light = true;
	}
	else if (light->object_attachment_index != NONE)
	{
		object_datum const *object = object_get(light->attached_object_index);

		switch (object->object.object_identifier.get_type())
		{
		case _object_type_scenery:
		case _object_type_machine:
		case _object_type_control:
		case _object_type_light_fixture:
			static_light = true;
			break;
		}
	}

	return static_light;
}

long lights_get_static_light_count(void)
{
	c_data_iterator<light_datum> point_light_iterator;
	long static_light_count = 0;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		if (light_is_static_light(point_light_iterator.get_index()))
		{
			static_light_count++;
		}
	}

	return static_light_count;
}

void lights_handle_deleted_object(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.flags.test(_object_has_unattached_lights_bit))
	{
		c_data_iterator<light_datum> point_light_iterator;

		point_light_iterator.begin(light_data);
		while (point_light_iterator.next())
		{
			light_datum const *light = point_light_iterator.get_datum();

			if (light->unattached_object_index == object_index)
			{
				light_delete_internal(point_light_iterator.get_index(), false);
			}
		}
	}

#ifdef DEBUG
	{
		c_data_iterator<light_datum> point_light_iterator;

		point_light_iterator.begin(light_data);
		while (point_light_iterator.next())
		{
			match_assert(THIS_FILE, 1268, point_light_iterator.get_datum()->unattached_object_index!=object_index);
		}
	}
#endif

	object->object.flags.set(_object_has_unattached_lights_bit, false);
}

long lights_unattached_connect_to_object(long object_index, bool disconnect, bool reconnect)
{
	c_data_iterator<light_datum> point_light_iterator;
	long light_count = 0;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		light_datum const *light = point_light_iterator.get_datum();

		if (light->unattached_object_index == object_index)
		{
			if (disconnect)
			{
				light_disconnect_from_map(point_light_iterator.get_index());
			}
			if (reconnect)
			{
				light_reconnect_to_map(point_light_iterator.get_index());
			}
			light_count++;
		}
	}

	return light_count;
}

bool light_build_render_geometry(long light_index, light_geometry *geometry, bool respect_game_engine, bool *geometry_initialized)
{
	light_datum const *light = light_get(light_index);
	struct light_definition const *light_definition = light_definition_get(light->definition_index);
	match_assert(THIS_FILE, 1321, light_definition);
	bool render_light = false;
	bool allowed = true;

	if (geometry_initialized)
	{
		*geometry_initialized = false;
	}

	if (!TEST_BIT(light_definition->flags, _light_render_in_multiplayer_override_bit) && respect_game_engine)
	{
		allowed = game_engine_allow_dynamic_lighting();
	}

	match_assert(THIS_FILE, 1336, geometry);

	if (lights_game_globals->render_lights && allowed && TEST_BIT(light->flags, _light_active_bit))
	{
		light_get_geometry(light_index, geometry);
		light_build_intermediate_geometry(&light->state, light_definition, geometry);

		if (geometry_initialized)
		{
			*geometry_initialized = true;
		}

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

bool game_can_use_flashlights(void)
{
	return lights_game_globals->can_use_flashlight;
}

real game_flashlight_magnitude(void)
{
	real const FLASHLIGHT_MAGNITUDE_INTERPOLATION_TIME = 1.0f;
	real dt = game_ticks_to_seconds((real)(game_time_get() - lights_game_globals->game_time_at_last_flashlight_change));
	real magnitude = dt / FLASHLIGHT_MAGNITUDE_INTERPOLATION_TIME;

	magnitude = transition_function_evaluate(_transition_function_cosine, MIN(1.0f, magnitude));

	return lights_game_globals->can_use_flashlight ? magnitude : 1.0f - magnitude;
}

void game_can_use_flashlights_set(bool state)
{
	if (lights_game_globals->can_use_flashlight != state)
	{
		lights_game_globals->can_use_flashlight = state;
		lights_game_globals->game_time_at_last_flashlight_change = game_in_progress() ? game_time_get() : 0;
	}
}

void light_get_geometry_from_definition(light_definition const *definition, light_geometry *geometry)
{
	match_assert(THIS_FILE, 1405, definition);
	match_assert(THIS_FILE, 1406, geometry);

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
	match_assert(THIS_FILE, 1428, scenario_light);
	match_assert(THIS_FILE, 1429, geometry);

	csmemset(geometry, 0, sizeof(light_geometry));

	geometry->geometry_type = scenario_light->light.type;
	if (light_type_is_spherical(geometry->geometry_type))
	{
		geometry->spherical.diffuse_radius = scenario_light->light.cutoff_distance;
		geometry->spherical.specular_radius = scenario_light->light.cutoff_distance;
		match_assert(THIS_FILE, 1439, definition);
		if (definition->geometry.spherical.specular_radius != 0.0f)
		{
			geometry->spherical.specular_radius *= (definition->geometry.spherical.specular_radius / definition->geometry.spherical.diffuse_radius);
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
	light_datum const *light = light_get(light_index);
	light_definition const *definition = light_definition_get(light->definition_index);
	s_scenario_light const *scenario_light = NULL;

	if (light->scenario_light_index != NONE)
	{
		scenario_light = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1470, global_scenario_get())->lights, light->scenario_light_index, s_scenario_light const);
		match_assert(THIS_FILE, 1472, scenario_light);
		if (!TEST_BIT(scenario_light->light.flags, _scenario_light_custom_geometry_bit))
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

	if (!light_definition)
	{
		error_string = "light definition is NULL";
		match_vassert(THIS_FILE, 1517, false, error_string);
	}
	else
	{
		if (light_definition->gel.map.index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, light_definition->gel.map.index);

			gel = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1527, group)->bitmaps, 0, bitmap_data const);
		}

		if (light_type_is_spherical(geometry->geometry_type))
		{
			light_intermediate_spherical_geometry const *spherical = &geometry->intermediate.spherical;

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
	}

	if (error_string)
	{
		error(_error_silent, "### ERROR light \"%s\": %s", light_name, error_string);
		return false;
	}
	else
	{
		return true;
	}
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
		if (realcmp(intermediate_frustum->length, 0.0f) || intermediate_frustum->length < 0.0f)
		{
			intermediate_frustum->skew = state->forward;
			intermediate_frustum->length = 1.0f;
		}
		match_assert(THIS_FILE, 1605, intermediate_frustum->length > _real_epsilon);
		scale_vector3d(&intermediate_frustum->skew, 1.0f / intermediate_frustum->length, &intermediate_frustum->skew);

		intermediate_frustum->inverse_aspect = geometry->frustum.height_scale;
		if (definition->gel.map.index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, definition->gel.map.index);
			bitmap_data const *gel = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1615, group)->bitmaps, 0, bitmap_data const);
			match_assert(THIS_FILE, 1617, gel);

			match_assert(THIS_FILE, 1618, gel->width > 0);
			intermediate_frustum->inverse_aspect *= (real)gel->height / (real)gel->width;
		}

		if (geometry->geometry_type == _light_type_orthogonal)
		{
			intermediate_frustum->projection = *global_zero_vector2d;
		}
		else
		{
			match_assert(THIS_FILE, 1630, (geometry->frustum.field_of_view > 0.0f) && (geometry->frustum.field_of_view < _pi));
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
		match_assert(THIS_FILE, 1661, intermediate_frustum);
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
	real_point3d points[2 * k_vertices_per_quadrilateral_count];
	long edge_count;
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

			render_debug_line(true, &points[edge[0]], &points[edge[1]], color);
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

			render_debug_line(true, &points[edge[0]], &points[edge[1]], color);
		}
	}
}

void light_build_visibility_projections(light_state const *state, light_geometry const *geometry, visibility_projection *projections, short *projection_count)
{
	long projection_index;

	match_assert(THIS_FILE, 1756, geometry);
	match_assert(THIS_FILE, 1757, geometry->intermediate.valid);
	match_assert(THIS_FILE, 1758, projections);
	match_assert(THIS_FILE, 1759, projection_count);

	if (visibility_debug_region_projections)
	{
		if (light_type_is_spherical(geometry->geometry_type))
		{
			render_debug_sphere(false, &geometry->intermediate.origin, geometry->intermediate.spherical.maximum_radius, global_real_argb_white);
		}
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
			match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1840, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
			projection->basis_to_world.position = geometry->intermediate.origin;
			projection->basis_to_world.scale = 1.0f;
			match_assert_valid_real_matrix4x3(THIS_FILE, 1845, &projection->basis_to_world);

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
			real_point3d forward_on_near_plane;

			projection = projections;
			*projection_count = 1;
			csmemset(projection, 0, sizeof(visibility_projection));

			projection->basis_to_world.forward = geometry->intermediate.basis_right;
			projection->basis_to_world.left = state->up;
			negate_vector3d(&state->forward, &projection->basis_to_world.up);
			match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1990, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
			projection->basis_to_world.position = geometry->intermediate.origin;
			projection->basis_to_world.scale = 1.0f;

			projection->parallel_projection_flag = geometry->geometry_type == _light_type_orthogonal;
			projection->near_bounded_flag = geometry->intermediate.origin_offset > 0.0f;
			projection->near_distance = geometry->intermediate.origin_offset;
			point_from_line3d(&projection->basis_to_world.position, &state->forward, (projection->near_distance), &forward_on_near_plane);
			plane3d_from_point_and_normal(&projection->near_plane, &forward_on_near_plane, &state->forward);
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
		match_assert(THIS_FILE, 2038, success);

		if (visibility_debug_region_projections)
		{
			static int volume_color = 0;

			volume_color = (volume_color + 1) % *projection_count;
			volume_color = PIN(volume_color, 0, global_real_argb_color_table_size - 8);
			light_render_debug_projection(projection, &global_real_argb_color_table[abs(volume_color + 7) % global_real_argb_color_table_size]);
		}
	}
}

static void light_update_bounding_sphere(long light_index)
{
	light_datum *light = light_get(light_index);
	light_definition const *definition = light_definition_get(light->definition_index);
	struct light_geometry light_geometry;

	if (light->state.offset_origin_distance > 0.0f)
	{
		match_assert(THIS_FILE, 2067, light->attached_object_index==NONE);
		match_assert(THIS_FILE, 2068, light->unattached_object_index==NONE);
		match_assert(THIS_FILE, 2069, light->object_attachment_index==NONE);
	}

	light_get_geometry(light_index, &light_geometry);
	if (light_type_is_spherical(light_geometry.geometry_type))
	{
		real bounding_radius;

		if (TEST_BIT(definition->flags, _light_no_specular_bit))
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
		light->lod_sphere_center = light->bounding_center;
		light->lod_sphere_radius = light->bounding_radius;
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

	light_calculate_lod_bounding_sphere(light_index);
}

static void light_calculate_lod_bounding_sphere(long light_index)
{
	light_datum *light = light_get(light_index);
	light_geometry geometry;

	light_get_geometry(light_index, &geometry);
	if (light_type_is_spherical(geometry.geometry_type))
	{
		light->lod_sphere_center = light->bounding_center;
		light->lod_sphere_radius = light->bounding_radius;
	}
	else
	{
		real_point3d frustum_points[k_vertices_per_quadrilateral_count * 2];

		if (light_get_frustum_points(light_index, frustum_points, NUMBEROF(frustum_points)))
		{
			geometry_compute_points_minimum_bounding_sphere(frustum_points, NUMBEROF(frustum_points), &light->lod_sphere_center, &light->lod_sphere_radius);
		}
		else
		{
			light->lod_sphere_radius = 0.0f;
			light->lod_sphere_center = *global_origin3d;
		}
	}
}

void light_reconnect_to_map(long light_index)
{
	light_datum *light = light_get(light_index);
	struct light_definition const *light_definition = light_definition_get(light->definition_index);
	object_marker marker;
	bool stepped_to_point_inside_world = false;

	match_assert(THIS_FILE, 2208, objects_can_connect_to_map());

	{
		long object_index = light->attached_object_index != NONE
			? light->attached_object_index
			: (light->unattached_object_index != NONE ? light->unattached_object_index : NONE);

		if (object_index != NONE)
		{
			match_assert(THIS_FILE, 2218, object_is_connected_to_map(object_index));
			match_assert(THIS_FILE, 2219, !object_is_hidden(object_index));
		}
	}

	match_assert(THIS_FILE, 2224, !TEST_BIT(light->flags, _light_connected_to_map_bit));

	if (TEST_BIT(light->flags, _light_active_bit))
	{
		if (TEST_BIT(light->flags, _light_uses_ray_stepping_bit))
		{
			stepped_to_point_inside_world = light_find_valid_point(
				&light->state.position,
				&light->state.target_position,
				&light->state.offset_origin,
				&light->state.offset_origin_distance);
			if (!stepped_to_point_inside_world)
			{
				if (light->scenario_light_index == NONE || !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2242, g_invalid_scenario_lights), light->scenario_light_index))
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2244, g_invalid_scenario_lights), light->scenario_light_index, true);
				}
			}
		}

		if (light->object_attachment_index != NONE)
		{
			string_id marker_name = object_get_attachment_marker_name(light->attached_object_index, light->object_attachment_index);
			bool adjusted_light = false;

#ifndef TAG_BUILD
			if (TEST_BIT(light_definition->flags, _light_render_first_person_only_bit) &&
				first_person_weapon_adjust_light(light->attached_object_index, marker_name, &light->state.position, &light->state.forward, &light->state.up))
			{
				point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
				adjusted_light = true;
			}
#endif

			if (!adjusted_light)
			{
				object_get_markers_by_string_id(light->attached_object_index, marker_name, &marker, 1);
				light->state.position = marker.matrix.position;
				light->state.forward = marker.matrix.forward;
				light->state.up = marker.matrix.up;
				point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
			}
		}
		else if (light->unattached_object_index != NONE)
		{
			real_matrix4x3 const *node_matrix = object_get_node_matrix(light->unattached_object_index, light->object_node_index);

			matrix4x3_transform_point(node_matrix, &light->node_relative_position, &light->state.position);
			matrix4x3_transform_normal(node_matrix, &light->node_relative_forward, &light->state.forward);
			matrix4x3_transform_normal(node_matrix, &light->node_relative_up, &light->state.up);
			point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
		}

		light_update_bounding_sphere(light_index);

		if (!TEST_BIT(light->flags, _light_connected_to_map_bit) &&
			light->location.cluster_index == NONE &&
			TEST_BIT(light_definition->flags, _light_force_inside_world_bit) &&
			light->bounding_radius > 0.0f)
		{
			real obstructed_radius;
			unsigned long collision_test_flags =
				FLAG(_collision_test_structure_bit) |
				FLAG(_collision_test_front_facing_surfaces_bit) |
				FLAG(_collision_test_back_facing_surfaces_bit) |
				FLAG(_collision_test_ignore_invisible_surfaces_bit) |
				FLAG(_collision_test_ignore_breakable_surfaces_bit);

			collision_get_unobstructed_point(collision_test_flags, &light->bounding_center, light->bounding_radius, light_index, NONE, &light->bounding_center, &obstructed_radius);
			light->origin = light->bounding_center;
		}

		scenario_location_from_point(&light->location, &light->origin);
		if (light->location.cluster_index == NONE)
		{
			if (TEST_BIT(light->flags, _light_dynamic_bit) && !TEST_BIT(light_definition->flags, _light_no_shadow_bit))
			{
				/* a light that casts shadows cannot borrow the location of something else */
			}
			else if (light->attached_object_index != NONE)
			{
				object_get_location(light->attached_object_index, &light->location);
			}
			else if (light->unattached_object_index != NONE)
			{
				object_get_location(light->unattached_object_index, &light->location);
			}
			else
			{
				scenario_location_from_point(&light->location, &light->bounding_center);
			}
		}

		{
			bool cluster_overflow = false;

			cluster_partition_reconnect(
				&light_cluster_partition,
				light_index,
				&light->first_cluster_reference_index,
				&light->bounding_center,
				light->bounding_radius,
				&light->location,
				NULL,
				0,
				NULL,
				&cluster_overflow);
			if (cluster_overflow)
			{
				error(_error_category_objects, _error_silent, "### WARNING light %s touched too many clusters", tag_get_name(light->definition_index));
			}
		}

		if (stepped_to_point_inside_world)
		{
			match_assert(THIS_FILE, 2357, light->first_cluster_reference_index!=NONE && light->location.cluster_index!=NONE);
		}

		SET_BIT(light->flags, _light_connected_to_map_bit, true);
	}
}

bool light_is_connected_to_map(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool connected = TEST_BIT(light->flags, _light_connected_to_map_bit);

	if (connected)
	{
		match_assert(THIS_FILE, 2374, TEST_BIT(light->flags, _light_active_bit));
		match_assert(THIS_FILE, 2375, objects_can_connect_to_map());
	}

	return connected;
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
	match_assert(THIS_FILE, 2401, iterator->cluster_partition==&light_cluster_partition);
	short cluster_index = (short)cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

long cluster_get_first_light(long *state, long cluster_index)
{
	return cluster_partition_get_first_datum_index(&light_cluster_partition, state, (short)cluster_index);
}

long cluster_get_next_light(long *state)
{
	return cluster_partition_get_next_datum_index(&light_cluster_partition, state);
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
	light_datum const *light = light_get(light_index);

	*position = light->bounding_center;
	*radius = light->bounding_radius;
}

void light_get_lod_sphere(long light_index, real_point3d *position, real *radius)
{
	light_datum const *light = light_get(light_index);

	*position = light->lod_sphere_center;
	*radius = light->lod_sphere_radius;
}

void light_marker_begin(void)
{
	match_assert(THIS_FILE, 2464, !lights_globals.marker_initialized);
	lights_globals.marker++;
	lights_globals.marker_initialized = true;
}

bool light_unmarked(long light_index)
{
	light_datum const *light = light_get(light_index);

	match_assert(THIS_FILE, 2475, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool light_mark(long light_index)
{
	light_datum *light = light_get(light_index);

	match_assert(THIS_FILE, 2491, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		light->marker = lights_globals.marker;
		return true;
	}
	else
	{
		return false;
	}
}

void light_marker_end(void)
{
	match_assert(THIS_FILE, 2506, lights_globals.marker_initialized);
	lights_globals.marker_initialized = false;
}

bool light_potentially_visible(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool visible = false;

	if (TEST_BIT(light->flags, _light_active_bit))
	{
		real const minimum_color_magnitude = 0.05f;

		visible = light->bounding_radius > 0.0001f && light->state.illumination_fade > 0.0001f;
		visible &= magnitude_squared3d((real_vector3d const *)&light->state.diffuse_color) > minimum_color_magnitude ||
			magnitude_squared3d((real_vector3d const *)&light->state.specular_color) > minimum_color_magnitude;
	}

	return visible;
}

void light_disconnect_from_map(long light_index)
{
	light_datum *light = light_get(light_index);

	if (TEST_BIT(light->flags, _light_active_bit))
	{
		match_assert(THIS_FILE, 2541, TEST_BIT(light->flags, _light_connected_to_map_bit));
		cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
		SET_BIT(light->flags, _light_connected_to_map_bit, false);
	}
	else
	{
		match_assert(THIS_FILE, 2548, !TEST_BIT(light->flags, _light_connected_to_map_bit));
	}
}

static void light_delete_internal(long light_index, bool maintain_unattached_list)
{
	light_datum const *light = light_get(light_index);

	if (TEST_BIT(light->flags, _light_connected_to_map_bit))
	{
		light_disconnect_from_map(light_index);
	}

	if (light->unattached_object_index != NONE && maintain_unattached_list)
	{
		object_datum *object = object_get(light->unattached_object_index);
		bool other_lights_exist = false;

		match_assert(THIS_FILE, 2575, TEST_FLAG(object->object.flags, _object_has_unattached_lights_bit));
		{
			c_data_iterator<light_datum> point_light_iterator;

			point_light_iterator.begin(light_data);
			while (point_light_iterator.next())
			{
				light_datum const *test_light = point_light_iterator.get_datum();

				if (point_light_iterator.get_index() != light_index && test_light->unattached_object_index == light->unattached_object_index)
				{
					other_lights_exist = true;
					break;
				}
			}
		}
		object->object.flags.set(_object_has_unattached_lights_bit, other_lights_exist);
	}

	datum_delete(light_data, light_index);
}

static void light_submit_lens_flares(long light_index, short flags)
{
	light_datum const *light = light_get(light_index);
	struct light_definition const *light_definition = light_definition_get(light->definition_index);

	if (render_light_is_active_according_to_first_third_person_flags(light_index))
	{
		if (TEST_BIT(light->flags, _light_active_bit) && light_definition->lens_flare.index != NONE)
		{
			if (light->object_attachment_index != NONE)
			{
				object_datum const *object = object_get(light->attached_object_index);
				string_id marker_name = object_get_attachment_marker_name(light->attached_object_index, light->object_attachment_index);
				object_marker markers[MAXIMUM_LENS_FLARES_PER_LIGHT + 1];
				long marker_count = 0;
				long marker_index;

				if (object->object.object_identifier.get_type() == _object_type_weapon && object->object.parent_object_index != NONE)
				{
#ifdef TAG_BUILD
					/* the tools have no first person weapons */
#else
					marker_count = first_person_weapon_get_markers_by_string_id_render(light->attached_object_index, marker_name, markers, MAXIMUM_LENS_FLARES_PER_LIGHT);
#endif
				}
				if (marker_count == 0)
				{
					marker_count = object_get_markers_by_string_id(light->attached_object_index, marker_name, markers, NUMBEROF(markers));
				}

				if (marker_count > MAXIMUM_LENS_FLARES_PER_LIGHT)
				{
					static bool x_warned = false;

					if (!x_warned)
					{
						error(_error_silent, "### WARNING light '%s' has too many lens flares associated via markers (MAX= %d)", tag_get_name(light->definition_index), MAXIMUM_LENS_FLARES_PER_LIGHT);
						x_warned = true;
					}
					marker_count = MAXIMUM_LENS_FLARES_PER_LIGHT;
				}

				for (marker_index = 0; marker_index < marker_count; marker_index++)
				{
					rasterizer_lens_flare_submit(
						light_definition->lens_flare.index,
						render_object_is_first_person(light->attached_object_index),
						_rasterizer_occlusion_attachment_type_light,
						DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index),
						marker_index,
						&markers[marker_index].matrix.position,
						&markers[marker_index].matrix.forward,
						&light->state.diffuse_color,
						1.0f - light->state.fade,
						light->state.current_scale,
						1.0f);
				}
			}
			else
			{
				rasterizer_lens_flare_submit(
					light_definition->lens_flare.index,
					render_object_is_first_person(light->attached_object_index),
					_rasterizer_occlusion_attachment_type_light,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index),
					0,
					&light->state.position,
					&light->state.forward,
					&light->state.diffuse_color,
					1.0f - light->state.fade,
					light->state.current_scale,
					1.0f);
			}
		}

		if (TEST_BIT(light->flags, _light_active_bit) && light_definition->light_volume.index != NONE)
		{
			render_submit_light_volume(
				light->attached_object_index,
				light_definition->light_volume.index,
				&light->state.position,
				&light->state.forward,
				&light->state.up,
				1.0f,
				PIN((1.0f - light->state.fade) * light->state.current_scale, 0.0f, 1.0f),
				&global_real_argb_white->rgb);
		}
	}
}

void lights_submit_lens_flares(void)
{
	render_visible_lights_iterate(light_submit_lens_flares, NONE);
}

static bool light_get_frustum_points(long light_index, real_point3d *out_points, long max_points)
{
	match_assert(THIS_FILE, 2829, out_points);
	match_assert(THIS_FILE, 2830, max_points==k_vertices_per_quadrilateral_count*2);

	light_datum const *light = light_get(light_index);
	struct light_state const *light_state = &light->state;
	light_geometry geometry;
	bool geometry_initialized = false;
	bool success = false;

	if (light_build_render_geometry(light_index, &geometry, true, &geometry_initialized))
	{
		match_assert(THIS_FILE, 2841, geometry_initialized);

		real_vector3d unit_skew_vector;
		real near_d = 0.0f;
		real near_w = geometry.intermediate.frustum.size.i;
		real near_h = geometry.intermediate.frustum.size.j;
		real cutoff_d = geometry.frustum.cutoff_distance;
		real cutoff_w = geometry.intermediate.frustum.projection.i * 2.0f * geometry.frustum.cutoff_distance + geometry.intermediate.frustum.size.i;
		real cutoff_h = geometry.intermediate.frustum.inverse_aspect * cutoff_w;
		real_point3d near_v[k_vertices_per_quadrilateral_count];
		real_point3d cutoff_v[k_vertices_per_quadrilateral_count];
		long i;

		match_assert(THIS_FILE, 2860, !light_type_is_spherical(geometry.geometry_type));

		unit_skew_vector = geometry.intermediate.frustum.skew;
		normalize3d(&unit_skew_vector);

		for (i = 0; i < k_vertices_per_quadrilateral_count; i++)
		{
			long const itab[k_vertices_per_quadrilateral_count] = { 0, 1, 3, 2 };
			real const dx = 0.5f * (TEST_BIT(itab[i], 0) ? 1.0f : -1.0f);
			real const dy = 0.5f * (TEST_BIT(itab[i], 1) ? 1.0f : -1.0f);

			point_from_line3d(&light_state->position, &unit_skew_vector, near_d, &near_v[i]);
			point_from_line3d(&light_state->position, &unit_skew_vector, cutoff_d, &cutoff_v[i]);
			point_from_line3d(&near_v[i], &geometry.intermediate.basis_right, (dx * near_w), &near_v[i]);
			point_from_line3d(&cutoff_v[i], &geometry.intermediate.basis_right, (dx * cutoff_w), &cutoff_v[i]);
			point_from_line3d(&near_v[i], &light_state->up, (dy * near_h), &near_v[i]);
			point_from_line3d(&cutoff_v[i], &light_state->up, (dy * cutoff_h), &cutoff_v[i]);
		}

		csmemcpy(out_points, near_v, sizeof(near_v));
		csmemcpy(&out_points[k_vertices_per_quadrilateral_count], cutoff_v, sizeof(cutoff_v));
		success = true;
	}

	return success;
}

void render_debug_light(long debug_light_type, long light_index, light_state const *state, struct light_definition const *light_definition, light_geometry const *geometry)
{
	light_datum const *light = (light_datum const *)datum_try_and_get(light_data, light_index);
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

	if (light)
	{
		render_debug_sphere(true, &light->lod_sphere_center, light->lod_sphere_radius,
			inactive ? global_real_argb_red : (light->precomputed_structure_visibility_block_index != NONE ? global_real_argb_pink : global_real_argb_green));
	}

	if (light_definition->minimum_bounding_radius > 0.0f)
	{
		render_debug_sphere(true, &state->position, light_definition->minimum_bounding_radius, global_real_argb_white);
	}

	render_debug_vector(true, &state->position, &state->forward, 0.1f, global_real_argb_yellow);
	render_debug_vector(true, &state->position, &state->up, 0.1f, global_real_argb_orange);
	render_debug_vector(true, &state->position, &geometry->intermediate.basis_right, 0.1f, global_real_argb_purple);

	if (light_type_is_spherical(geometry->geometry_type))
	{
		render_debug_sphere(true, &state->position, geometry->intermediate.spherical.diffuse_radius, inactive ? global_real_argb_red : primary_color);
		if (!TEST_BIT(light_definition->flags, _light_no_specular_bit) &&
			geometry->intermediate.spherical.specular_radius > 0.0f &&
			geometry->intermediate.spherical.specular_radius != geometry->intermediate.spherical.diffuse_radius)
		{
			render_debug_sphere(true, &state->position, geometry->intermediate.spherical.specular_radius, secondary_color);
		}
	}
	else
	{
		bitmap_data const *gel = NULL;
		real gel_aspect = 1.0f;
		real_vector3d unit_skew_vector;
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
		long i;

		if (light_definition->gel.map.index != NONE)
		{
			gel = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2974, ((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((light_definition->gel.map.index)))))->bitmaps, 0, bitmap_data);
			gel_aspect = (real)gel->width / (real)gel->height;
		}

		unit_skew_vector = geometry->intermediate.frustum.skew;
		normalize3d(&unit_skew_vector);

		for (i = 0; i < k_vertices_per_quadrilateral_count; i++)
		{
			long const itab[k_vertices_per_quadrilateral_count] = { 0, 1, 3, 2 };
			real const dx = 0.5f * (TEST_BIT(itab[i], 0) ? 1.0f : -1.0f);
			real const dy = 0.5f * (TEST_BIT(itab[i], 1) ? 1.0f : -1.0f);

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

		render_debug_polygon_edges(near_v, NUMBEROF(near_v), primary_color);
		render_debug_polygon_edges(falloff_v, NUMBEROF(falloff_v), secondary_color);
		render_debug_polygon_edges(cutoff_v, NUMBEROF(cutoff_v), primary_color);
		for (i = 0; i < k_vertices_per_quadrilateral_count; i++)
		{
			render_debug_line(true, &near_v[i], &cutoff_v[i], primary_color);
		}
	}

	if (debug_light_passes && DEBUG_LIGHT_RASTERIZER_STRING)
	{
		if (!inactive)
		{
			char buf[512] = "";
			real_point3d p;

			point_from_line3d(&render.camera.position, &render.camera.forward, 1.0f, &p);
			p.x += (state->position.x - render.camera.position.x) * rasterizer_debug_options.f0;
			p.y += (state->position.y - render.camera.position.y) * rasterizer_debug_options.f0;
			p.z += (state->position.z - render.camera.position.z) * rasterizer_debug_options.f0;
			rasterizer_debug_string_get(buf, sizeof(buf));
			render_debug_string_at_point(&p, buf, primary_color);
		}
		else
		{
			render_debug_string_at_point(&state->position, "inactive", global_real_argb_red);
		}
	}
	else if (debug_lights)
	{
		char buf[512] = "";
		long light_passes = 0;
		long shadow_passes = 0;

		if (!inactive)
		{
			if (!TEST_BIT(light_definition->flags, _light_no_illumination_bit))
			{
				light_passes++;
			}
			if (light_type_is_spherical(geometry->geometry_type))
			{
				if (!TEST_BIT(light_definition->flags, _light_no_specular_bit) && !TEST_BIT(light_definition->flags, _light_no_illumination_bit))
				{
					light_passes++;
				}
			}
			else if (!TEST_BIT(light_definition->flags, _light_no_shadow_bit))
			{
				shadow_passes += 2;
			}
		}

		if (light && light->definition_index != NONE)
		{
			csnzprintf(buf, sizeof(buf), "Passes: light %d, shadow %d|n%s|n%s", light_passes, shadow_passes,
				tag_get_name(light->definition_index), tag_name_strip_path(tag_get_name(light->definition_index)));
		}
		render_debug_string_at_point(&state->position, buf, primary_color);
	}
}

long light_index_from_name_index(short name_index)
{
	long light_index = NONE;

	if (name_index >= 0 && name_index < MAXIMUM_OBJECT_NAMES_PER_SCENARIO)
	{
		scenario *current_scenario = global_scenario_get();
		c_data_iterator<light_datum> light_iterator;

		light_iterator.begin(light_data);
		while (light_iterator.next())
		{
			light_datum const *light = light_iterator.get_datum();

			if (light->scenario_light_index != NONE)
			{
				s_scenario_light const *scenario_light_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3105, current_scenario)->lights, light->scenario_light_index, s_scenario_light const);

				if (scenario_light_object->header.name_index == name_index)
				{
					light_index = light_iterator.get_index();
					break;
				}
			}
		}
	}

	return light_index;
}

long lights_get_first_person_light_indices_for_window(long window_index, long *first_person_light_indices, long maximum_light_count)
{
	long light_count = 0;

	match_assert(THIS_FILE, 3127, first_person_light_indices);

	if (window_index != NONE)
	{
		c_data_iterator<light_datum> light_iterator;

		light_iterator.begin(light_data);
		while (light_iterator.next())
		{
			long light_index = light_iterator.get_index();
			light_datum const *light = light_get(light_index);

			if (light->definition_index != NONE)
			{
				light_definition const *definition = light_definition_get(light->definition_index);

				if (render_light_is_active_according_to_first_third_person_flags(light_index) &&
					TEST_BIT(definition->flags, _light_render_first_person_only_bit) &&
					TEST_BIT(definition->flags, _light_first_person_move_to_camera_bit) &&
					light_count < maximum_light_count)
				{
					first_person_light_indices[light_count++] = light_index;
				}
			}
		}
	}

	return light_count;
}
