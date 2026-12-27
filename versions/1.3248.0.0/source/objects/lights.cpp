#include "mcc/vista.h"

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
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\lights.cpp"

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

long light_place(long scenario_light_index, bool create_lightmap_lights);
long light_new_from_scenario(long definition_index, long scenario_light_index, bool create_lightmap_lights, s_scenario_light const *scenario_light_object);
void light_update_state(long light_index);
void light_update_bounding_sphere(long light_index);
void light_delete_internal(long light_index, bool maintain_unattached_list);
void light_submit_lens_flares(long light_index, short flags);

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

__declspec(noinline) real normalize3d(real_vector3d *v);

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
	match_assert(THIS_FILE, 160, light_data);
	match_assert(THIS_FILE, 161, light_data->valid);

	return light_data;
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
			match_assert(THIS_FILE, 221, !TEST_BIT(light->flags, _light_connected_to_map_bit));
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
			match_assert(THIS_FILE, 367, node_index == NONE);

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

			match_assert(THIS_FILE, 380, node_index != NONE);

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

long light_place(long scenario_light_index, bool create_lightmap_lights)
{
	scenario const *current_scenario = global_scenario_get();
	s_scenario_light const *scenario_light_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 654, current_scenario)->lights, scenario_light_index, s_scenario_light const);
	long light_index = NONE;

	match_assert(THIS_FILE, 656, scenario_light_object);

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
	match_assert(THIS_FILE, 551, out_valid_position);
	match_assert(THIS_FILE, 552, out_offset_distance);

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
	match_assert(THIS_FILE, 751, fade_distances);
	match_assert(THIS_FILE, 752, light_definition_fade_setting>=0 && light_definition_fade_setting<k_number_of_light_distance_fadings);

	real_vector3d eye_to_light;
	real distance;

	vector_from_points3d(&render.camera.position, center, &eye_to_light);
	distance = magnitude3d(&eye_to_light) - radius - fade_distances[light_definition_fade_setting];

	return 1.0f - PIN(distance / MAX(fade_range, 0.1f), 0.0f, 1.0f);
}

void light_compute_animation(unsigned long seed, light_animation_parameters const *animation_parameters, real scale, real *animation_brightness, real_rgb_color *animation_color, real_vector2d *animation_gel_translation)
{
	real time;

	match_assert(THIS_FILE, 771, animation_parameters);
	match_assert(THIS_FILE, 772, animation_color);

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
	match_assert(THIS_FILE, 1332, light_definition);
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

	match_assert(THIS_FILE, 1347, geometry);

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

void light_get_geometry(long light_index, light_geometry *geometry);

bool light_geometry_is_valid(char const *light_name, light_definition const *light_definition, light_geometry const *geometry)
{
	bitmap_data const *gel = NULL;
	char const *error_string = NULL;

	if (!light_definition)
	{
		error_string = "light definition is NULL";
		match_vassert(THIS_FILE, 1528, false, error_string);
	}
	else
	{
		if (light_definition->gel.map.index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, light_definition->gel.map.index);

			gel = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1538, group)->bitmaps, 0, bitmap_data const);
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

void light_build_intermediate_geometry(light_state const *state, light_definition const *definition, light_geometry *geometry);

void light_reconnect_to_map(long light_index)
{
	light_datum *light = light_get(light_index);
	struct light_definition const *light_definition = light_definition_get(light->definition_index);
	object_marker marker;
	bool stepped_to_point_inside_world = false;

	match_assert(THIS_FILE, 2219, objects_can_connect_to_map());

	{
		long object_index = light->attached_object_index != NONE
			? light->attached_object_index
			: (light->unattached_object_index != NONE ? light->unattached_object_index : NONE);

		if (object_index != NONE)
		{
			match_assert(THIS_FILE, 2229, object_is_connected_to_map(object_index));
			match_assert(THIS_FILE, 2230, !object_is_hidden(object_index));
		}
	}

	match_assert(THIS_FILE, 2235, !TEST_BIT(light->flags, _light_connected_to_map_bit));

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

			if (TEST_BIT(light_definition->flags, _light_render_first_person_only_bit) &&
				first_person_weapon_adjust_light(light->attached_object_index, marker_name, &light->state.position, &light->state.forward, &light->state.up))
			{
				point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
				adjusted_light = true;
			}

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
			match_assert(THIS_FILE, 2368, light->first_cluster_reference_index!=NONE && light->location.cluster_index!=NONE);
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
		match_assert(THIS_FILE, 2385, TEST_BIT(light->flags, _light_active_bit));
		match_assert(THIS_FILE, 2386, objects_can_connect_to_map());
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
	match_assert(THIS_FILE, 2412, iterator->cluster_partition==&light_cluster_partition);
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
	match_assert(THIS_FILE, 2475, !lights_globals.marker_initialized);
	lights_globals.marker++;
	lights_globals.marker_initialized = true;
}

bool light_unmarked(long light_index)
{
	light_datum const *light = light_get(light_index);

	match_assert(THIS_FILE, 2486, lights_globals.marker_initialized);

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

	match_assert(THIS_FILE, 2502, lights_globals.marker_initialized);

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
	match_assert(THIS_FILE, 2517, lights_globals.marker_initialized);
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
		match_assert(THIS_FILE, 2552, TEST_BIT(light->flags, _light_connected_to_map_bit));
		cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
		SET_BIT(light->flags, _light_connected_to_map_bit, false);
	}
	else
	{
		match_assert(THIS_FILE, 2559, !TEST_BIT(light->flags, _light_connected_to_map_bit));
	}
}

void lights_submit_lens_flares(void)
{
	render_visible_lights_iterate(light_submit_lens_flares, NONE);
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
				s_scenario_light const *scenario_light_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3126, current_scenario)->lights, light->scenario_light_index, s_scenario_light const);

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

	match_assert(THIS_FILE, 3148, first_person_light_indices);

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




void lights_initialize(void)
{
	light_data = data_new("lights", MAXIMUM_LIGHTS_PER_MAP, sizeof(light_datum), 0, THIS_FILE, 105, g_gamestate_allocation);
	lights_game_globals = (lights_game_globals_definition *)game_state_malloc("lights globals", NULL, sizeof(lights_game_globals_definition));
	match_malloc_assert(THIS_FILE, 108, light_data);
	match_malloc_assert(THIS_FILE, 109, lights_game_globals);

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
