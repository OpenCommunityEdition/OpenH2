/* ---------- headers */

#include "stdafx.h"
#include "sapien/simple_marker_renderer.h"

#include "render/render_debug.h"
#include "sapien/create_tool_old_markers.h"
#include "sapien/render_z_fail_primitives.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\simple_marker_renderer.cpp"

/* ---------- types */

typedef void (*marker_render_function)(marker_renderer const *renderer, real_quaternion const *orientation, real_point3d const *camera_position, real_point3d const *position, real scale, real_argb_color const *color, long marker_index, bool hilighted);

/* ---------- globals */

static real const idle_marker_brightness = 0.45f;
static real const idle_hilighted_marker_brightness = 0.7f;
static real const selected_marker_brightness = 0.85f;
static real const selected_hilighted_marker_brightness = 1.0f;

static real_argb_color const default_marker_colors[NUMBER_OF_MARKERS] =
{
	{ 1.0f, 1.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 1.0f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 1.0f },
	{ 1.0f, 0.707f, 0.707f, 0.0f },
	{ 1.0f, 0.707f, 0.0f, 0.707f },
	{ 1.0f, 0.0f, 0.707f, 0.707f },
	{ 1.0f, 0.707f, 0.707f, 0.0f }
};

/* ---------- code */

void render_debug_quad(real_point3d const *position, real_vector3d const *surface_normal, real_rgb_color const *rgb, bool selected, bool filled, real size)
{
	match_line_base(17);
	real_matrix4x3 local_transform;
	real_argb_color color;
	real_point3d corners[4];

	match_assert(THIS_FILE, __LINE__Var + 4, position);
	match_assert(THIS_FILE, __LINE__Var + 5, surface_normal);
	match_assert(THIS_FILE, __LINE__Var + 6, rgb);

	matrix4x3_rotation_between_vectors(&local_transform, global_up3d, surface_normal);
	local_transform.position = *position;

	color.alpha = 1.0f;
	color.rgb = *rgb;

	corners[0].x = -size;
	corners[0].y = -size;
	corners[0].z = 0.0f;
	corners[1].x = size;
	corners[1].y = -size;
	corners[1].z = 0.0f;
	corners[2].x = size;
	corners[2].y = size;
	corners[2].z = 0.0f;
	corners[3].x = -size;
	corners[3].y = size;
	corners[3].z = 0.0f;
	matrix4x3_transform_points(&local_transform, NUMBEROF(corners), corners, corners);

	if (filled || selected)
	{
		color.alpha = filled && selected ? 0.8f : 0.5f;
		render_debug_quadrilateral(true, &corners[0], &corners[1], &corners[2], &corners[3], &color);
	}
	else
	{
		render_debug_polygon_edges(corners, NUMBEROF(corners), &color);
	}
}

void render_simple_marker(real_point3d const &position, real_quaternion const &orientation, real scale, real_point3d const &camera_position, unsigned long marker_flags, long hilight_marker, bool selected, bool hilighted)
{
	real_argb_color marker_colors[NUMBER_OF_MARKERS];

	memcpy_s(marker_colors, sizeof(marker_colors), default_marker_colors, sizeof(marker_colors));

	for (long marker_index = 0; marker_index < NUMBER_OF_MARKERS; marker_index++)
	{
		if (selected)
		{
			if (hilighted && marker_index == hilight_marker)
			{
				marker_colors[marker_index].red *= selected_hilighted_marker_brightness;
				marker_colors[marker_index].green *= selected_hilighted_marker_brightness;
				marker_colors[marker_index].blue *= selected_hilighted_marker_brightness;
			}
			else
			{
				marker_colors[marker_index].red *= selected_marker_brightness;
				marker_colors[marker_index].green *= selected_marker_brightness;
				marker_colors[marker_index].blue *= selected_marker_brightness;
			}
		}
		else
		{
			if (hilighted && marker_index == hilight_marker)
			{
				marker_colors[marker_index].red *= idle_hilighted_marker_brightness;
				marker_colors[marker_index].green *= idle_hilighted_marker_brightness;
				marker_colors[marker_index].blue *= idle_hilighted_marker_brightness;
			}
			else
			{
				marker_colors[marker_index].red *= idle_marker_brightness;
				marker_colors[marker_index].green *= idle_marker_brightness;
				marker_colors[marker_index].blue *= idle_marker_brightness;
			}
		}
	}

	marker_render_function render_marker_part[NUMBER_OF_MARKERS] =
	{
		render_marker_center,
		render_marker_axis,
		render_marker_axis,
		render_marker_axis,
		render_marker_plane,
		render_marker_plane,
		render_marker_plane,
		render_marker_horizontal_plane
	};
	long part_index;
	z_fail_transparent_marker_renderer marker_renderer;

	for (part_index = NUMBER_OF_MARKERS - 1; part_index >= 0; part_index--)
	{
		if (TEST_FLAG(marker_flags, part_index))
		{
			render_marker_part[part_index](&marker_renderer, &orientation, &camera_position, &position, scale, &marker_colors[part_index], part_index, hilighted && hilight_marker == part_index);
		}
	}
}
