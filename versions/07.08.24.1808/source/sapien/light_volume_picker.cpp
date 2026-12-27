/* ---------- headers */

#include "stdafx.h"
#include "sapien/light_volume_picker.h"

#include <algorithm>
#include <map>
#include <vector>

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "boost/bind.hpp"
#include "boost/function.hpp"
#include "game/game_globals.h"
#include "main/console.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_old_markers.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/render_z_fail_primitives.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_object_definitions.h"
#include "tag_files/tag_groups.h"

#include "sapien/tag_block_interface.h"

/* the order of the temporaries in two functions of the library depends on the number of declarations in front: this header was chosen because its number fits, nothing else shows it */
#include "sapien/editor_scenario_palette.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\light_volume_picker.cpp"

#define CUTOFF_PLANE_FLAGS (FLAG(_volume_pick_cutoff_distance) | FLAG(_volume_pick_projection))

/* Whether one of these handles of the light is under the mouse. */
#define HANDLE_SELECTED(type_flags) (highlighted && (selected_flags & (type_flags)))

enum
{
	NUMBER_OF_ROTATION_PLANES = 3
};

/* The handles of a light volume. */
enum volume_pick_type
{
	_volume_pick_position = 0,
	_volume_pick_position_x,
	_volume_pick_position_y,
	_volume_pick_position_z,
	_volume_pick_rotate_x,
	_volume_pick_rotate_y,
	_volume_pick_rotate_z,
	_volume_pick_scale_local_x,
	_volume_pick_scale_local_y,
	_volume_pick_uniform_scale,
	_volume_pick_target_point,
	_volume_pick_target_point_x,
	_volume_pick_target_point_y,
	_volume_pick_target_point_z,
	_volume_pick_falloff_distance,
	_volume_pick_cutoff_distance,
	_volume_pick_projection,
	NUMBER_OF_VOLUME_PICK_TYPES
};

/* light_volume_editing_flags; the last six are commands */
enum
{
	_light_volume_lock_target_point_bit = 0,
	_light_volume_lock_falloff_scale_bit,
	_light_volume_lock_cutoff_relative_to_target_point_bit,
	_light_volume_snap_light_to_surface_normal_bit,
	_light_volume_render_bounding_sphere_bit,
	_light_volume_dont_render_gel_bit,
	_light_volume_render_projection_on_structure_bit,
	_light_volume_reset_target_point_bit,
	_light_volume_snap_direction_to_target_point_bit,
	_light_volume_reset_scale_bit,
	_light_volume_reset_projection_scale_bit,
	_light_volume_reset_falloff_and_cutoff_bit,
	_light_volume_set_definition_from_light_bit,
	NUMBER_OF_LIGHT_VOLUME_EDITING_FLAGS
};

/* the axis on which the plane of a rotation handle stands */
static long const light_volume_rotation_axes[NUMBER_OF_ROTATION_PLANES] = { 2, 0, 1 };

/* where the handles of the axes and planes are */
static real_vector3d const light_volume_offset_vectors[] =
{
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 0.0f, 1.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f }
};

/* ---------- inline functions */

/* named in an assertion of light_volume_wrapper.inl */
template<typename t_type>
inline bool in_range(t_type const &value, t_type const &minimum, t_type const &maximum)
{
	return minimum <= value && value <= maximum;
}

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}

/* ---------- globals */

static char const *light_volume_editing_flags_strings[] =
{
	"lock target point",
	"lock falloff scale",
	"lock cutoff relative to target point",
	"snap light to surface normal",
	"render light bounding sphere",
	"don't render gel",
	"render projection on structure",
	"reset target point!",
	"snap direction to target point!",
	"reset scale!",
	"reset projection scale!",
	"reset falloff/cutoff planes!",
	"set definition from current light!"
};

flags_definition light_volume_editing_flags_definition = { NUMBEROF(light_volume_editing_flags_strings), light_volume_editing_flags_strings };

/* the handles that each type of light has */
unsigned long light_volume_type_masks[NUMBER_OF_LIGHT_TYPES] =
{
	FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | FLAG(_volume_pick_cutoff_distance),
	FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance),
	FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) | FLAG(_volume_pick_projection),
	(FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) & ~FLAG(_volume_pick_uniform_scale)) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) |
		FLAG(_volume_pick_projection)
};

real light_plane_alpha = 0.25f;

unsigned long global_light_volume_editing_flags_value;

/* ---------- code */

/* the name is ours */
long light_volume_rotation_axis_get(long rotation_plane)
{
	match_line_base(97);

	match_assert(THIS_FILE, __LINE__Var + 1, rotation_plane>=0 && rotation_plane<NUMBER_OF_ROTATION_PLANES);

	return light_volume_rotation_axes[rotation_plane];
}

unsigned long get_valid_light_volume_type_flags()
{
	unsigned long flags = FLAG_RANGE(_volume_pick_position, _volume_pick_position_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z) |
		(editor_is_key_down(VK_MENU) ? FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) : 0) |
		(editor_is_key_down(VK_CONTROL) ? FLAG_RANGE(_volume_pick_scale_local_x, _volume_pick_uniform_scale) | FLAG(_volume_pick_projection) : 0) |
		(editor_is_key_down(VK_SHIFT) ? FLAG_RANGE(_volume_pick_rotate_x, _volume_pick_rotate_z) : 0);

	flags &= editor_is_key_down(VK_MENU) ? ~(FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z)) : NONE;
	flags &= editor_is_key_down(VK_CONTROL) ?
		~(FLAG_RANGE(_volume_pick_position, _volume_pick_position_y) | FLAG_RANGE(_volume_pick_rotate_x, _volume_pick_rotate_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z) | FLAG(_volume_pick_cutoff_distance)) : NONE;
	flags &= editor_is_key_down(VK_SHIFT) ? ~FLAG_RANGE(_volume_pick_position_x, _volume_pick_position_z) : NONE;

	return flags;
}

/* the name is ours */
real_vector3d const &light_volume_offset_vector_get(long type)
{
	return light_volume_offset_vectors[type - _volume_pick_position_x];
}

/* ---------- inlines */

#include "sapien/light_volume_wrapper.inl"
#include "sapien/light_volume_editor.inl"
#include "sapien/light_volume_move_tasks.inl"
#include "sapien/light_volume_attribute_pickers.inl"
#include "sapien/light_volume_object_helper.inl"
#include "sapien/light_volume_rendering.inl"

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> light_volume_helper(new scenario_light_helper);

/* the near plane, which always stands at the source point */
static c_null_light_volume_real null_light_volume_real;

/* ---------- code */

void light_volume_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	static z_fail_transparent_marker_renderer renderer;
	s_scenario_light const &light = *(s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);
	real_matrix4x3 light_space_transform;
	real_point3d light_target_point;

	light_get_local_transform(light, &light_space_transform);
	light_target_point = light_get_target_point(light);

	unsigned long selected_flags = FLAG(selected_type);
	unsigned long flags = get_light_volume_type_flags(light);
	real_argb_color default_color = light_has_custom_geometry(light) ? *global_real_argb_green : *global_real_argb_aqua;

	if (light_get_type(light) != _light_type_spherical)
	{
		bool projection = global_light_volume_editing_flags->test_flag(_light_volume_render_projection_on_structure_bit);
		bool render_gel = selected && !projection;
		real_argb_color default_grey = *global_real_argb_grey;

		default_grey.alpha = light_plane_alpha;

		real_argb_color default_plane_color = default_color;

		default_plane_color.alpha = light_plane_alpha;

		real_argb_color selected_plane_color = *global_real_argb_red;

		selected_plane_color.alpha = light_plane_alpha;

		real_point3d local_target_point;

		matrix4x3_inverse_transform_point(&light_space_transform, &light_target_point, &local_target_point);

		if (light_get_type(light) != _light_type_pyramid)
		{
			bool near_plane_enabled = TEST_FLAG(flags, _volume_pick_uniform_scale);

			render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_near_distance(light, false), 0.0f,
				highlighted && near_plane_enabled ? selected_plane_color : near_plane_enabled ? default_plane_color : default_grey, highlighted && near_plane_enabled ? *global_real_argb_red : default_color, render_gel);
		}

		bool falloff_plane_enabled = TEST_FLAG(flags, _volume_pick_falloff_distance);

		render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_falloff_distance(light, false), HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? 0.0625f : 0.0f,
			HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? selected_plane_color : falloff_plane_enabled ? default_plane_color : default_grey, HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? *global_real_argb_red : default_color, render_gel);

		bool cutoff_plane_enabled = TEST_MASK(flags, CUTOFF_PLANE_FLAGS);

		render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_cutoff_distance(light, false), 0.0f,
			HANDLE_SELECTED(CUTOFF_PLANE_FLAGS) ? selected_plane_color : cutoff_plane_enabled ? default_plane_color : default_grey, HANDLE_SELECTED(CUTOFF_PLANE_FLAGS) ? *global_real_argb_red : default_color, render_gel);

		real_point3d top_corners[4];
		real_point3d bottom_corners[4];

		calculate_light_plane_corners(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_near_distance(light, false), 0.0f, top_corners);
		calculate_light_plane_corners(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_cutoff_distance(light, false), 0.0f, bottom_corners);

		render_line_z_fail_transparent(top_corners[0], bottom_corners[0], default_color);
		render_line_z_fail_transparent(top_corners[1], bottom_corners[1], default_color);
		render_line_z_fail_transparent(top_corners[2], bottom_corners[2], default_color);
		render_line_z_fail_transparent(top_corners[3], bottom_corners[3], default_color);

		if (selected && projection)
		{
			real_argb_color clipped_color = *global_real_argb_red;

			clipped_color.alpha = 0.25f;
			render_projection(top_corners, bottom_corners, light, clipped_color);
		}

		if (global_light_volume_editing_flags->test_flag(_light_volume_render_bounding_sphere_bit))
		{
			real_point3d center;
			real radius;

			get_render_sphere(object_index, &center, &radius);
			radius *= 1.001f;

			if (!point_in_sphere(&top_corners[0], &center, radius) || !point_in_sphere(&top_corners[1], &center, radius) ||
				!point_in_sphere(&top_corners[2], &center, radius) || !point_in_sphere(&top_corners[3], &center, radius) ||
				!point_in_sphere(&bottom_corners[0], &center, radius) || !point_in_sphere(&bottom_corners[1], &center, radius) ||
				!point_in_sphere(&bottom_corners[2], &center, radius) || !point_in_sphere(&bottom_corners[3], &center, radius))
			{
				render_debug_sphere(true, &center, radius, global_real_argb_red);
			}
			else
			{
				render_debug_sphere(true, &center, radius, global_real_argb_grey);
			}
		}

		if (TEST_FLAG(flags, _volume_pick_target_point))
		{
			renderer.render_handle(light_target_point, light_get_render_radius(light) * marker_config.center_handle_size / marker_config.axis_length, marker_config.center_handle_size,
				*global_real_argb_violet, HANDLE_SELECTED(FLAG(_volume_pick_target_point)));
		}

		render_line_z_fail_transparent(light.object.position, light_target_point, *global_real_argb_white);

		if (TEST_FLAG(flags, _volume_pick_scale_local_x))
		{
			bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_scale_local_x);
			real_vector3d offset = get_light_volume_offset_attribute(_volume_pick_scale_local_x, false)->get_value(light);
			real_point3d scale_point = *(real_point3d *)&offset;
			real scale = fast_abs(scale_point.x);

			matrix4x3_transform_point(&light_space_transform, &scale_point, &scale_point);
			renderer.render_handle(scale_point, light_get_render_radius(light), marker_config.axis_handle_size * MIN(scale / MINIMUM_LIGHT_WIDTH / 2.0f, 1.0f),
				*global_real_argb_orange, highlighted && handle_selected);
		}

		if (TEST_FLAG(flags, _volume_pick_scale_local_y))
		{
			bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_scale_local_y);
			real_vector3d offset = get_light_volume_offset_attribute(_volume_pick_scale_local_y, false)->get_value(light);
			real_point3d scale_point = *(real_point3d *)&offset;

			scale_point = scale_point; // as in the original, without effect

			real scale = scale_point.y;

			matrix4x3_transform_point(&light_space_transform, &scale_point, &scale_point);
			renderer.render_handle(scale_point, light_get_render_radius(light), marker_config.axis_handle_size * MIN(scale / MINIMUM_LIGHT_WIDTH / 2.0f, 1.0f),
				*global_real_argb_violet, highlighted && handle_selected);
		}
	}
	else
	{
		if (selected)
		{
			real_point3d target_point = *global_origin3d;

			target_point.z = light_get_cutoff_distance(light, false);
			matrix4x3_transform_point(&light_space_transform, &target_point, &target_point);
			render_line_z_fail_transparent(light.object.position, target_point, *global_real_argb_white);
		}

		real_argb_color sphere_color;
		bool distance_selected = highlighted && (TEST_FLAG(selected_flags, _volume_pick_falloff_distance) || TEST_FLAG(selected_flags, _volume_pick_cutoff_distance));

		if (false)
		{
			bool falloff_selected = HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance));

			sphere_color = falloff_selected ? *global_real_argb_red : default_color;
			sphere_color.alpha = falloff_selected || !distance_selected ? 1.0f : 0.5f;
			render_debug_sphere(true, &light.object.position, light_get_falloff_distance(light, false), &sphere_color);

			if (falloff_selected && light_get_falloff_distance(light, false) < 0.0625f)
			{
				sphere_color = *global_real_argb_magenta;
				sphere_color.alpha = sphere_color.alpha / 2.0f;
				render_debug_sphere(true, &light.object.position, 0.0625f, &sphere_color);
			}
		}

		bool cutoff_selected = HANDLE_SELECTED(FLAG(_volume_pick_cutoff_distance));

		sphere_color = cutoff_selected ? *global_real_argb_yellow : *global_real_argb_orange;
		sphere_color.alpha = cutoff_selected || !distance_selected ? 1.0f : 0.5f;
		render_debug_sphere(true, &light.object.position, light_get_cutoff_distance(light, false), &sphere_color);

		bitmap_data *bitmap = light_definition_get_cube_bitmap(light_get_definition(light));

		if (selected && bitmap && !global_light_volume_editing_flags->test_flag(_light_volume_dont_render_gel_bit))
		{
			real_argb_color cube_color = *global_real_argb_white;

			cube_color.alpha = light_plane_alpha;

			real size = light_get_cutoff_distance(light, false);
			real_point3d corners[8] =
			{
				{ size, size, size },
				{ size, size, -size },
				{ size, -size, size },
				{ size, -size, -size },
				{ -size, size, size },
				{ -size, size, -size },
				{ -size, -size, size },
				{ -size, -size, -size }
			};
			long corner_indices[6][4] =
			{
				{ 0, 1, 3, 2 },
				{ 6, 7, 5, 4 },
				{ 4, 5, 1, 0 },
				{ 2, 3, 7, 6 },
				{ 0, 2, 6, 4 },
				{ 5, 7, 3, 1 }
			};

			std::for_each(corners, corners + 8, boost::bind(matrix4x3_transform_point_ref, &light_space_transform, _1, _1));

			unsigned long visible_faces = 0;
			real_point3d light_space_camera_point;
			real_rectangle3d light_local_bounds;

			matrix4x3_inverse_transform_point(&light_space_transform, &editor_render_camera.position, &light_space_camera_point);
			light_local_bounds.x0 = -size;
			light_local_bounds.x1 = size;
			light_local_bounds.y0 = -size;
			light_local_bounds.y1 = size;
			light_local_bounds.z0 = -size;
			light_local_bounds.z1 = size;

			if (point_in_rectangle3d(&light_space_camera_point, &light_local_bounds))
			{
				visible_faces = MASK(6);
			}
			else
			{
				for (long face = 0; face < 6; face++)
				{
					real_plane3d face_plane;

					plane3d_from_points(&face_plane, &corners[corner_indices[face][0]], &corners[corner_indices[face][1]], &corners[corner_indices[face][2]]);

					bool visible = plane3d_distance_to_point(&face_plane, &editor_render_camera.position) > -_real_epsilon ? true : false;

					SET_FLAG(visible_faces, face, visible);
				}
			}

			for (long face = 0; face < 6; face++)
			{
				if (TEST_FLAG(visible_faces, face))
				{
					render_quad_z_fail_transparent(bitmap, corners[corner_indices[face][0]], corners[corner_indices[face][1]], corners[corner_indices[face][2]], corners[corner_indices[face][3]], cube_color, sphere_color, 0, face);
				}
			}
		}
	}

	if (TEST_FLAG(flags, _volume_pick_position))
	{
		bool position_selected = HANDLE_SELECTED(FLAG(_volume_pick_position));
		real_argb_color color = *global_real_argb_white;

		color.alpha = position_selected ? 0.25f : 1.0f;
		renderer.render_handle(light.object.position, light_get_render_radius(light) * marker_config.center_handle_size / marker_config.axis_length, marker_config.center_handle_size,
			color, position_selected);
	}
	else
	{
		render_debug_matrix(true, &light_space_transform, 0.1f);
	}

	real_quaternion basis;

	collection.active_basis_from_index(object_index, &basis);

	if (TEST_FLAG(flags, _volume_pick_position_x))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_position_x);

		render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_red, _cursor_hit_x_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_position_y))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_position_y);

		render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_green, _cursor_hit_y_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_position_z))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_position_z);

		render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_blue, _cursor_hit_z_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_target_point_x))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_target_point_x);

		render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_red, _cursor_hit_x_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_target_point_y))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_target_point_y);

		render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_green, _cursor_hit_y_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_target_point_z))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_target_point_z);

		render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_blue, _cursor_hit_z_axis, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_rotate_x))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_rotate_x);

		render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_yellow, _cursor_hit_xy_plane, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_rotate_y))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_rotate_y);

		render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_cyan, _cursor_hit_yz_plane, highlighted && handle_selected);
	}

	if (TEST_FLAG(flags, _volume_pick_rotate_z))
	{
		bool handle_selected = TEST_FLAG(selected_flags, _volume_pick_rotate_z);

		render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_magenta, _cursor_hit_xz_plane, highlighted && handle_selected);
	}
}

bool on_light_editing_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *view)
{
	match_line_base(390);
	bool result = false;

	switch (bit_index)
	{
		case _light_volume_reset_target_point_bit:
		case _light_volume_snap_direction_to_target_point_bit:
		case _light_volume_reset_scale_bit:
		case _light_volume_reset_projection_scale_bit:
		case _light_volume_reset_falloff_and_cutoff_bit:
		case _light_volume_set_definition_from_light_bit:
		{
			scenario_block_interface<s_scenario_light> lights(global_scenario_get()->lights);
			bit_vector const &selection = global_editor_facade->get_current_selection();

			for (long light_index = selection.next_set_flag(NONE); light_index != NONE; light_index = selection.next_set_flag(light_index))
			{
				s_scenario_light *light = &lights[light_index];

				if (light_has_custom_geometry(*light))
				{
					switch (bit_index)
					{
						case _light_volume_reset_target_point_bit:
						{
							real_point3d new_local_point = *global_origin3d;
							real_matrix4x3 light_space_transform;

							new_local_point.z = light_get_cutoff_distance(*light, false);
							light_get_local_transform(*light, &light_space_transform);
							matrix4x3_transform_point(&light_space_transform, &new_local_point, &light->light.target_point);
							break;
						}
						case _light_volume_snap_direction_to_target_point_bit:
						{
							real_vector3d new_local_z;

							vector_from_points3d(&light->object.position, &light->light.target_point, &new_local_z);

							if (normalize3d(&new_local_z) != 0.0f)
							{
								real_quaternion rotation;
								real_matrix4x3 light_space_transform;

								light_get_local_transform(*light, &light_space_transform);
								quaternion_from_unit_vectors(&rotation, &light_space_transform.up, &new_local_z);
								quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.forward, (real_point3d *)&light_space_transform.forward);
								quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.up, (real_point3d *)&light_space_transform.up);
								quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.left, (real_point3d *)&light_space_transform.left);

								if (!valid_real_vector3d_axes3(&light_space_transform.forward, &light_space_transform.left, &light_space_transform.up))
								{
									normalize3d(&light_space_transform.up);
									cross_product3d(&light_space_transform.up, &light_space_transform.forward, &light_space_transform.left);
									normalize3d(&light_space_transform.left);
									cross_product3d(&light_space_transform.left, &light_space_transform.up, &light_space_transform.forward);
								}
								matrix4x3_rotation_to_angles(&light_space_transform, &light->object.rotation);
							}

							break;
						}
						case _light_volume_reset_scale_bit:
						case _light_volume_reset_projection_scale_bit:
						case _light_volume_reset_falloff_and_cutoff_bit:
						{
							light_definition *definition = light_get_definition(*light);

							switch (bit_index)
							{
								case _light_volume_reset_scale_bit:
									light->light.height_scale = light_definition_get_default_height_scale(definition);
									light->light.width = light_definition_get_default_width(definition);
									break;
								case _light_volume_reset_projection_scale_bit:
									light->light.field_of_view = light_definition_get_default_field_of_view(definition);
									break;
								case _light_volume_reset_falloff_and_cutoff_bit:
									light->light.falloff_distance = light_definition_get_default_falloff(definition);
									light->light.cutoff_distance = light_definition_get_default_cutoff(definition);
									break;
							}

							break;
						}
						case _light_volume_set_definition_from_light_bit:
						{
							light_definition *old_definition = light_get_definition(*light);

							if (old_definition)
							{
								scenario_object_palette_entry *entry = light_get_palette_entry(*light);
								long definition_index = tag_load(entry->reference.group_tag, entry->reference.name,
									FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));
								bool saved = false;

								if (definition_index != NONE && definition_index != entry->reference.index)
								{
									light_definition *definition = light_definition_get(definition_index);

									definition->geometry.geometry_type = light_get_type(*light);

									if (light_get_type(*light) != _light_type_spherical)
									{
										definition->geometry.frustum.cutoff_distance = light_get_cutoff_distance(*light, false);
										definition->geometry.frustum.falloff_distance = light_get_falloff_distance(*light, false);
										definition->geometry.frustum.field_of_view = light_get_horizontal_fov(*light, false) * k_radians_to_degrees;
										definition->geometry.frustum.near_width = light_get_near_width(*light, false);
									}
									else
									{
										definition->geometry.spherical.diffuse_radius = light_get_cutoff_distance(*light, false);
									}

									saved = tag_save(definition_index) != false;
									tag_unload(definition_index);
								}

								if (!saved)
								{
									console_printf("could not update light definition tag");
								}
							}

							break;
						}
						default:
							match_unreachable(THIS_FILE, __LINE__Var + 150);
							break;
					}
				}
			}
			break;
		}
		default:
			result = true;
			break;
	}

	return result;
}

light_volume_picker::light_volume_picker(scenario_object_collection &new_collection) :
	collection(new_collection),
	move_plane_task(new light_volume_move_plane_task(new_collection)),
	move_position_task(new light_volume_move_position_task(new_collection)),
	move_target_point_task(new light_volume_move_target_point_task(new_collection)),
	move_axis_task(new light_volume_move_axis_task(new_collection)),
	rotate_task(new light_volume_rotate_task(new_collection)),
	adjust_scale_task(new light_volume_adjust_scale_task(new_collection))
{
}

light_volume_picker::~light_volume_picker()
{
}

light_volume_attribute_picker *init_picker(boost::function<void> initialize, light_volume_attribute_picker *picker)
{
	initialize();

	return picker;
}

boost::function<light_volume_attribute_picker *> (&get_pickers())[NUMBER_OF_VOLUME_PICK_TYPES]
{
	static boost::function<light_volume_attribute_picker *> pickers[NUMBER_OF_VOLUME_PICK_TYPES];
	static bool initialized = false;

	if (!initialized)
	{
		static light_volume_point_picker point_picker;
		static light_volume_point_offset_picker point_offset_picker;
		static light_volume_plane_picker plane_picker;

#define POINT_PICKER(member) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_point_picker::initialize, &point_picker, LIGHT_ATTRIBUTE(member))), &point_picker)
#define POINT_OFFSET_PICKER(member, type, from_target) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_point_offset_picker::initialize, &point_offset_picker, LIGHT_ATTRIBUTE(member), \
		get_light_volume_offset_attribute(type, from_target))), &point_offset_picker)
#define PLANE_PICKER(attribute, border) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_plane_picker::initialize, &plane_picker, LIGHT_ATTRIBUTE(object.position), \
		attribute, border)), &plane_picker)

		pickers[_volume_pick_position] = POINT_PICKER(object.position);
		pickers[_volume_pick_position_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_x, false);
		pickers[_volume_pick_position_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_y, false);
		pickers[_volume_pick_position_z] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_z, false);
		pickers[_volume_pick_rotate_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_x, false);
		pickers[_volume_pick_rotate_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_y, false);
		pickers[_volume_pick_rotate_z] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_z, false);
		pickers[_volume_pick_scale_local_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_scale_local_x, false);
		pickers[_volume_pick_scale_local_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_scale_local_y, false);
		pickers[_volume_pick_uniform_scale] = PLANE_PICKER(&null_light_volume_real, 0.0f);
		pickers[_volume_pick_target_point] = POINT_PICKER(light.target_point);
		pickers[_volume_pick_target_point_x] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_x, true);
		pickers[_volume_pick_target_point_y] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_y, true);
		pickers[_volume_pick_target_point_z] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_z, true);
		pickers[_volume_pick_falloff_distance] = PLANE_PICKER(LIGHT_ATTRIBUTE(light.falloff_distance), 0.0625f);
		pickers[_volume_pick_projection] = pickers[_volume_pick_cutoff_distance] = PLANE_PICKER(LIGHT_ATTRIBUTE(light.cutoff_distance), 0.0f);
		initialized = true;

#undef POINT_PICKER
#undef POINT_OFFSET_PICKER
#undef PLANE_PICKER
	}

	return pickers;
}

long light_volume_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;

	{
		boost::function<light_volume_attribute_picker *> (&pickers)[NUMBER_OF_VOLUME_PICK_TYPES] = get_pickers();
		s_scenario_light const *light = (s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);
		unsigned long type_flags = get_light_volume_type_flags(*light);
		long type;
		real_point3d hit_pt;
		real_matrix4x3 light_space_transform;

		light_get_local_transform(*light, &light_space_transform);

		for (type = 0; type < NUMBER_OF_VOLUME_PICK_TYPES; type++)
		{
			if (TEST_FLAG(type_flags, type))
			{
				light_volume_attribute_picker *picker = pickers[type]();

				if (picker->hit_test(*light, light_space_transform, origin, direction, &hit_pt))
				{
					update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
				}
			}
		}

		if (selection_type != NONE)
		{
			*hit_point = hit_pt;
		}
	}

	return selection_type;
}

create_tool_move_task *light_volume_picker::get_move_task(long selection_type) const
{
	match_line_base(873);

	match_assert(THIS_FILE, __LINE__Var + 1, is_valid_selection_type(selection_type));

	if (selection_type == _volume_pick_position)
	{
		return move_position_task.get();
	}

	if (selection_type == _volume_pick_target_point)
	{
		return move_target_point_task.get();
	}

	if (in_range<long>(selection_type, _volume_pick_position_x, _volume_pick_position_z))
	{
		static light_volume_source_point_editor source_point_editor;

		move_axis_task->set_attribute(selection_type - _volume_pick_position_x, &source_point_editor);

		return move_axis_task.get();
	}

	if (in_range<long>(selection_type, _volume_pick_target_point_x, _volume_pick_target_point_z))
	{
		static light_volume_target_point_editor target_point_editor;

		move_axis_task->set_attribute(selection_type - _volume_pick_target_point_x, &target_point_editor);

		return move_axis_task.get();
	}

	if (in_range<long>(selection_type, _volume_pick_rotate_x, _volume_pick_rotate_z))
	{
		rotate_task->set_plane(selection_type - _volume_pick_rotate_x);

		return rotate_task.get();
	}

	if (selection_type == _volume_pick_falloff_distance)
	{
		static light_datum_falloff_distance_editor falloff_distance_editor;

		move_plane_task->set_attributes(&falloff_distance_editor, LIGHT_ATTRIBUTE(object.position));

		return move_plane_task.get();
	}

	if (selection_type == _volume_pick_cutoff_distance)
	{
		static light_datum_cutoff_distance_editor cutoff_distance_editor;

		move_plane_task->set_attributes(&cutoff_distance_editor, LIGHT_ATTRIBUTE(object.position));

		return move_plane_task.get();
	}

	if (selection_type == _volume_pick_projection)
	{
		static light_datum_projection_scaler projection_scaler;

		adjust_scale_task->set_attributes(&projection_scaler, LIGHT_ATTRIBUTE(light.cutoff_distance), LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}

	if (selection_type == _volume_pick_uniform_scale)
	{
		static light_datum_uniform_scaler uniform_scaler;

		adjust_scale_task->set_attributes(&uniform_scaler, NULL, LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}

	static light_volume_scaling_plane scaling_plane;

	if (selection_type == _volume_pick_scale_local_y)
	{
		static light_datum_height_scaler height_scaler;

		adjust_scale_task->set_attributes(&height_scaler, &scaling_plane, LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}

if (selection_type == _volume_pick_scale_local_x)
	{
		static light_datum_width_scaler width_scaler;

		adjust_scale_task->set_attributes(&width_scaler, &scaling_plane, LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}

	return NULL;
}

void initialize_scenario_light(s_scenario_light *light)
{
	light->light.type = light_get_type(*light);

	if (light->light.width == 0.0f)
	{
		light->light.width = light_get_near_width(*light, true);
	}

	if (light->light.height_scale == 0.0f)
	{
		light->light.height_scale = light_get_height_scale(*light, true);
	}

	if (light->light.field_of_view == 0.0f)
	{
		light->light.field_of_view = light_get_horizontal_fov(*light, true);
	}

	if (light->light.falloff_distance == 0.0f)
	{
		light->light.falloff_distance = light_get_falloff_distance(*light, true);
	}

	if (light->light.cutoff_distance == 0.0f)
	{
		light->light.cutoff_distance = light_get_cutoff_distance(*light, true);
	}

	real_point3d local_target_point;
	real_matrix4x3 light_space_transform;

	light_get_local_transform(*light, &light_space_transform);
	matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, &local_target_point);

	if (!valid_light_local_target_point(local_target_point))
	{
		local_target_point = *global_origin3d;
		local_target_point.z = light_get_cutoff_distance(*light, false);
	}

	point_from_line3d(&light->object.position, (real_vector3d *)&local_target_point, 1.0f, &light->light.target_point);
	csmemset(&light->object.rotation, 0, sizeof(light->object.rotation));
}

void reset_light_to_definition(s_scenario_light *light)
{
	SET_FLAG(light->light.flags, _scenario_light_custom_geometry_bit, false);

	if (light->header.palette_entry_index != NONE)
	{
		light->light.type = light_get_type(*light);
		light->light.width = light_get_near_width(*light, true);
		light->light.height_scale = light_get_height_scale(*light, true);
		light->light.field_of_view = light_get_horizontal_fov(*light, true);
		light->light.falloff_distance = light_get_falloff_distance(*light, true);
		light->light.cutoff_distance = light_get_cutoff_distance(*light, true);
		move_target_point_to_cutoff_plane(light);
	}
}

/* Unless the light has a geometry of its own, it takes over the one of its definition. */
void update_light_from_definition(s_scenario_light *light)
{
	if (light->header.palette_entry_index != NONE)
	{
		light->light.width = light_get_near_width(*light, false);
		light->light.height_scale = light_get_height_scale(*light, false);
		light->light.field_of_view = light_get_horizontal_fov(*light, false);
		light->light.falloff_distance = light_get_falloff_distance(*light, false);
		light->light.cutoff_distance = light_get_cutoff_distance(*light, false);
	}
}

bool light_volume_picker::is_valid_selection_type(long type) const
{
	return type >= 0 && type < NUMBER_OF_VOLUME_PICK_TYPES;
}

bool light_volume_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);

	initialize_scenario_light(light);

	if (collision.type != NONE)
	{
		real_quaternion new_orientation;

		quaternion_from_unit_vectors(&new_orientation, global_up3d, &collision.plane.n);

		class initialize_light_volume_flags : public light_volume_editing_flags
		{
		public:
			virtual bool test_flag(int flag) const
			{
				bool result = false;

				switch (flag)
				{
					default:
						break;
				}

				return result;
			}
		};

		boost::shared_ptr<light_volume_editing_flags> flags(static_cast<light_volume_editing_flags *>(new initialize_light_volume_flags));
		light_volume_datum_editor light_editor;

		light_editor.set_light(collection.size(), object_index, light, flags);
		light_editor.set_origin(collision.point, new_orientation);
	}

	return true;
}

void set_light_to_position_and_orientation(long light_count, long light_index, s_scenario_light *light, real_point3d const &position, real_quaternion const &orientation)
{
	class initialize_light_volume_flags : public light_volume_editing_flags
	{
	public:
		virtual bool test_flag(int flag) const
		{
			bool result = false;

			switch (flag)
			{
				case _light_volume_snap_light_to_surface_normal_bit:
					result = true;
					break;
			}

			return result;
		}
	};

	boost::shared_ptr<light_volume_editing_flags> flags(static_cast<light_volume_editing_flags *>(new initialize_light_volume_flags));
	light_volume_datum_editor light_editor;

	light_editor.set_light(light_count, light_index, light, flags);
	light_editor.set_origin(position, orientation);
}

long light_volume_picker::get_picker_count() const
{
	return NUMBER_OF_VOLUME_PICK_TYPES;
}
