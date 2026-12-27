/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "sapien/create_tool_old_markers.h"

#include "sapien/blam_cpp_to_c_thunks.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "cseries/profile.h"
#include "render/render_debug.h"

/* ---------- constants */

/* An axis that points at the camera and a plane that is seen from its side are hidden. */
static real const k_minimum_axis_marker_angle = 15.0f * _pi / 180.0f;
static real const k_maximum_plane_marker_angle = 75.0f * _pi / 180.0f;

/* ---------- prototypes */

inline real fast_abs(real x);

/* ---------- globals */

static real_argb_color disabled_marker_color = { 1.0f, 0.3f, 0.3f, 0.3f };

default_marker_renderer global_marker_renderer;

/* ---------- code */

void render_marker_center(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long selection_type, bool selected)
{
	static profile_section profile_section_editor_render_center_marker = { "editor_render_center_marker", NONE, true };

	profile_enter(profile_section_editor_render_center_marker);

	if (!marker_config.center_position)
	{
		color = &disabled_marker_color;
	}

	if (!renderer)
	{
		renderer = &global_marker_renderer;
	}

	renderer->render_handle(*center, marker_config.center_handle_size / marker_config.axis_length * size, marker_config.center_handle_size, *color, selected);

	profile_exit(profile_section_editor_render_center_marker);
}

void render_marker_axis(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long axis, bool selected)
{
	static profile_section profile_section_editor_render_axis_marker = { "editor_render_axis_marker", NONE, true };

	profile_enter(profile_section_editor_render_axis_marker);

	real_point3d axis_line;
	real_vector3d eye_vector;

	if (!renderer)
	{
		renderer = &global_marker_renderer;
	}

	set_real_point3d(&axis_line, 0.0f, 0.0f, 0.0f);
	axis_line.n[axis - _cursor_hit_x_axis] = editor_get_world_size(*center, size, marker_config.axis_length);
	quaternion_transform_point(rotation, &axis_line, &axis_line);

	vector_from_points3d(world_pos, center, &eye_vector);
	normalize3d(&eye_vector);

	if (selected || sin(angle_between_vectors3d(&eye_vector, (real_vector3d const *)&axis_line)) > sin(k_minimum_axis_marker_angle))
	{
		axis_line.x += center->x;
		axis_line.y += center->y;
		axis_line.z += center->z;

		renderer->render_line(*center, axis_line, *color);
		renderer->render_handle(axis_line, marker_config.axis_handle_size / marker_config.axis_length * size, marker_config.axis_handle_size, *color, selected);
	}

	profile_exit(profile_section_editor_render_axis_marker);
}

void render_marker_plane(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long plane, bool selected)
{
	static profile_section profile_section_editor_render_plane_marker = { "editor_render_plane_marker", NONE, true };

	profile_enter(profile_section_editor_render_plane_marker);

	if (!marker_config.rotation)
	{
		color = &disabled_marker_color;
	}

	if (!renderer)
	{
		renderer = &global_marker_renderer;
	}

	long axis0 = plane - _cursor_hit_xy_plane;
	long axis1 = (plane - _cursor_hit_z_axis) % 3;
	real length = editor_get_world_size(*center, size, marker_config.axis_length);
	real_vector3d plane_normal = { 0.0f, 0.0f, 0.0f };
	real_vector3d eye_vector;

	vector_from_points3d(world_pos, center, &eye_vector);
	normalize3d(&eye_vector);

	plane_normal.n[(plane - _cursor_hit_y_axis) % 3] = 1.0f;
	quaternion_transform_point(rotation, (real_point3d const *)&plane_normal, (real_point3d *)&plane_normal);

	if (selected || fast_abs(cos(angle_between_vectors3d(&eye_vector, &plane_normal))) > cos(k_maximum_plane_marker_angle))
	{
		real side_length = length * 0.70710677f;
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_point3d axes[3] =
		{
			{ side_length, 0.0f, 0.0f },
			{ 0.0f, side_length, 0.0f },
			{ 0.0f, 0.0f, side_length }
		};

		point.n[axis0] = side_length;
		point.n[axis1] = side_length;

		quaternion_transform_point(rotation, &point, &point);

		quaternion_transform_point(rotation, &axes[axis0], &axes[axis0]);
		quaternion_transform_point(rotation, &axes[axis1], &axes[axis1]);

		add_vectors3d((real_vector3d const *)&axes[axis0], (real_vector3d const *)center, (real_vector3d *)&axes[axis0]);
		add_vectors3d((real_vector3d const *)&axes[axis1], (real_vector3d const *)center, (real_vector3d *)&axes[axis1]);
		add_vectors3d((real_vector3d const *)&point, (real_vector3d const *)center, (real_vector3d *)&point);

		real scale = selected ? marker_config.selected_plane_scale : 1.0f;

		hack_vectors_interpolate((real_vector3d const *)&point, (real_vector3d const *)&axes[axis0], scale * marker_config.plane_interpolation, (real_vector3d *)&axes[axis0]);
		hack_vectors_interpolate((real_vector3d const *)&point, (real_vector3d const *)&axes[axis1], scale * marker_config.plane_interpolation, (real_vector3d *)&axes[axis1]);

		renderer->render_triangle(point, axes[axis0], axes[axis1], *color);
	}

	profile_exit(profile_section_editor_render_plane_marker);
}

void render_marker_horizontal_plane(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long plane, bool selected)
{
	static profile_section profile_section_editor_render_plane_marker = { "editor_render_plane_marker", NONE, true };

	profile_enter(profile_section_editor_render_plane_marker);

	real_vector3d eye_vector;

	if (!marker_config.rotation)
	{
		color = &disabled_marker_color;
	}

	if (!renderer)
	{
		renderer = &global_marker_renderer;
	}

	vector_from_points3d(world_pos, center, &eye_vector);
	normalize3d(&eye_vector);

	if (selected || fast_abs(cos(angle_between_vectors3d(&eye_vector, global_up3d))) > cos(k_maximum_plane_marker_angle))
	{
		real side_length = editor_get_world_size(*center, size, marker_config.axis_length) * 0.70710677f;
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_point3d axes[2] =
		{
			{ side_length, 0.0f, 0.0f },
			{ 0.0f, side_length, 0.0f }
		};

		point.x = side_length;
		point.y = side_length;
		real_matrix4x3 matrix;

		matrix4x3_rotation_from_quaternion(&matrix, rotation);
		matrix4x3_rotation_from_angles(&matrix, signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&matrix.left), 0.0f, 0.0f);

		matrix4x3_transform_point(&matrix, &point, &point);
		matrix4x3_transform_point(&matrix, &axes[0], &axes[0]);
		matrix4x3_transform_point(&matrix, &axes[1], &axes[1]);

		add_vectors3d((real_vector3d const *)&axes[0], (real_vector3d const *)center, (real_vector3d *)&axes[0]);
		add_vectors3d((real_vector3d const *)&axes[1], (real_vector3d const *)center, (real_vector3d *)&axes[1]);
		add_vectors3d((real_vector3d const *)&point, (real_vector3d const *)center, (real_vector3d *)&point);

		real scale = selected ? marker_config.selected_plane_scale : 1.0f;

		hack_vectors_interpolate((real_vector3d const *)&point, (real_vector3d const *)&axes[0], scale * marker_config.plane_interpolation, (real_vector3d *)&axes[0]);
		hack_vectors_interpolate((real_vector3d const *)&point, (real_vector3d const *)&axes[1], scale * marker_config.plane_interpolation, (real_vector3d *)&axes[1]);

		renderer->render_triangle(point, axes[0], axes[1], *color);
	}

	profile_exit(profile_section_editor_render_plane_marker);
}

void default_marker_renderer::render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool selected) const
{
	real world_size = editor_get_world_size(position, size, maximum_size);
	real_rectangle3d box;

	box.x0 = position.x - world_size;
	box.x1 = position.x + world_size;
	box.y0 = position.y - world_size;
	box.y1 = position.y + world_size;
	box.z0 = position.z - world_size;
	box.z1 = position.z + world_size;

	(selected ? render_debug_box : render_debug_box_outline)(true, &box, &color);
}

void default_marker_renderer::render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const
{
	render_debug_line(true, &point0, &point1, &color);
}

void default_marker_renderer::render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const
{
	render_debug_triangle(true, &point0, &point1, &point2, &color);
}

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}
