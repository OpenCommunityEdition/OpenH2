/* ---------- headers */

#include "stdafx.h"
#include "sapien/render_z_fail_primitives.h"

#include "math/color_math.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\render_z_fail_primitives.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3,
	NUMBER_OF_VERTICES_PER_QUAD = 4,
	NUMBER_OF_VERTICES_PER_CUBE = 8,
	NUMBER_OF_FACES_PER_CUBE = 6,
	NUMBER_OF_EDGES_PER_CUBE = 12
};

/* ---------- private prototypes */

inline real fast_abs(real x);

/* ---------- code */

/* Where the vector from a point meets a plane, or its end when it does not get there. Nothing calls it; the names are made up. */
bool plane3d_intersect_vector(real_plane3d const *plane, real_point3d const *point, real_vector3d const *vector, real_point3d *intersection)
{
	real fraction = 1.0f;
	real distance = plane3d_distance_to_point(plane, point);
	real delta = dot_product3d(&plane->n, vector);

	if (SGN(distance) != SGN(delta + distance) && fast_abs(delta) > 0.001f)
	{
		fraction = fast_abs(distance / delta) + 0.001f;
	}

	point_from_line3d(point, vector, fraction, intersection);

	return fraction < 1.0f;
}

/* Draws the polygon where it is, and once more, fainter, so close to the camera that nothing hides it. */
void render_polygon_z_fail_transparent(real_point3d const *points, long point_count, real_argb_color const &color)
{
	match_line_base(43);

	if (valid_polygon3d(point_count, points))
	{
		real_plane3d near_clip_plane;
		real_argb_color z_fail_color;

		set_real_vector3d(&near_clip_plane.n, 0.0f, 0.0f, 1.0f);
		near_clip_plane.d = -editor_render_camera.z_near;
		matrix4x3_transform_plane(&editor_render_projection.view_to_world, &near_clip_plane, &near_clip_plane);

		z_fail_color = color;
		z_fail_color.alpha /= 2.0f;

		long maximum_clipped_point_count = 2 * point_count + 2;
		real_point3d *clipped_poly = new real_point3d[maximum_clipped_point_count];

		match_assert(THIS_FILE, __LINE__Var + 14, clipped_poly);

		long clipped_point_count = plane3d_clip_polygon(&near_clip_plane, false, 0.001f, point_count, points, maximum_clipped_point_count, clipped_poly);

		for (long point_index = 0; point_index < clipped_point_count; point_index++)
		{
			real_vector3d vector;

			vector_from_points3d(&editor_render_camera.position, &clipped_poly[point_index], &vector);

			real distance = MAX(fast_abs(dot_product3d(&vector, &near_clip_plane.n)), 0.001f);
			real depth = distance / (editor_render_camera.z_far - editor_render_camera.z_near);

			depth = MAX(depth, 0.001f) + editor_render_camera.z_near;

			scale_vector3d(&vector, 1.0f / distance, &vector);
			point_from_line3d(&editor_render_camera.position, &vector, depth, &clipped_poly[point_index]);
		}

		render_debug_polygon(clipped_poly, clipped_point_count, &z_fail_color);
		render_debug_polygon(points, point_count, &color);
		delete[] clipped_poly;
	}
}

void render_line_z_fail_transparent(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color)
{
	real_argb_color z_fail_color = color;
	real_point3d triangle[NUMBER_OF_VERTICES_PER_TRIANGLE];
	real_plane3d near_clip_plane;

	z_fail_color.alpha /= 2.0f;

	triangle[0] = point0;
	triangle[1] = point1;
	triangle[2] = editor_render_camera.position;

	set_real_vector3d(&near_clip_plane.n, 0.0f, 0.0f, 1.0f);
	near_clip_plane.d = -editor_render_camera.z_near;
	matrix4x3_transform_plane(&editor_render_projection.view_to_world, &near_clip_plane, &near_clip_plane);

	if (valid_polygon3d(NUMBER_OF_VERTICES_PER_TRIANGLE, triangle))
	{
		real_point3d clipped_triangle[NUMBER_OF_VERTICES_PER_TRIANGLE + 1];
		long clipped_point_count = plane3d_clip_polygon(&near_clip_plane, false, 0.001f, NUMBER_OF_VERTICES_PER_TRIANGLE, triangle, NUMBER_OF_VERTICES_PER_TRIANGLE + 1, clipped_triangle);

		render_debug_polygon_edges(clipped_triangle, clipped_point_count, &z_fail_color);
		render_debug_line(true, &point0, &point1, &color);
	}
}

/* The last two values are not used. */
void render_quad_z_fail_transparent(bitmap_data *bitmap, real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_point3d const &point3, real_argb_color const &color, real_argb_color const &line_color, long unknown7, long unknown8)
{
	real_point3d corners[NUMBER_OF_VERTICES_PER_QUAD];

	corners[0] = point0;
	corners[1] = point1;
	corners[2] = point2;
	corners[3] = point3;

	render_polygon_z_fail_transparent(corners, NUMBER_OF_VERTICES_PER_QUAD, color);

	if (line_color.alpha > 0.0f)
	{
		render_line_z_fail_transparent(point0, point1, line_color);
		render_line_z_fail_transparent(point1, point2, line_color);
		render_line_z_fail_transparent(point2, point3, line_color);
		render_line_z_fail_transparent(point3, point0, line_color);
	}
}

z_fail_transparent_marker_renderer::z_fail_transparent_marker_renderer()
{
}

void z_fail_transparent_marker_renderer::render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool solid) const
{
	real_argb_color pure_black = { 0.0f };
	real world_size = editor_get_world_size(position, size, maximum_size);
	real_point3d box_points[NUMBER_OF_VERTICES_PER_CUBE];

	set_real_point3d(&box_points[0], position.x - world_size, position.y - world_size, position.z - world_size);
	set_real_point3d(&box_points[1], position.x + world_size, position.y - world_size, position.z - world_size);
	set_real_point3d(&box_points[2], position.x - world_size, position.y - world_size, position.z + world_size);
	set_real_point3d(&box_points[3], position.x + world_size, position.y - world_size, position.z + world_size);
	set_real_point3d(&box_points[4], position.x - world_size, position.y + world_size, position.z + world_size);
	set_real_point3d(&box_points[5], position.x + world_size, position.y + world_size, position.z + world_size);
	set_real_point3d(&box_points[6], position.x - world_size, position.y + world_size, position.z - world_size);
	set_real_point3d(&box_points[7], position.x + world_size, position.y + world_size, position.z - world_size);

	if (solid)
	{
		long corner_indices[NUMBER_OF_FACES_PER_CUBE][NUMBER_OF_VERTICES_PER_QUAD] =
		{
			{ 0, 2, 4, 6 },
			{ 1, 3, 5, 7 },
			{ 0, 1, 3, 2 },
			{ 4, 5, 7, 6 },
			{ 0, 1, 7, 6 },
			{ 2, 3, 5, 4 }
		};

		for (long face = 0; face < NUMBEROF(corner_indices); face++)
		{
			render_quad_z_fail_transparent(NULL, box_points[corner_indices[face][0]], box_points[corner_indices[face][1]], box_points[corner_indices[face][2]], box_points[corner_indices[face][3]], color, pure_black);
		}
	}

	{
		/* Only the first two numbers of an edge are used, in the original, too. */
		long edge_indices[NUMBER_OF_EDGES_PER_CUBE][12] =
		{
			{ 0, 2 },
			{ 2, 4 },
			{ 4, 6 },
			{ 6, 0 },
			{ 1, 3 },
			{ 3, 5 },
			{ 5, 7 },
			{ 7, 1 },
			{ 0, 1 },
			{ 2, 3 },
			{ 4, 5 },
			{ 6, 7 }
		};

		for (long edge = 0; edge < NUMBEROF(edge_indices); edge++)
		{
			render_line_z_fail_transparent(box_points[edge_indices[edge][0]], box_points[edge_indices[edge][1]], color);
		}
	}
}

void z_fail_transparent_marker_renderer::render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const
{
	render_line_z_fail_transparent(point0, point1, color);
}

void z_fail_transparent_marker_renderer::render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const
{
	real_point3d triangle[NUMBER_OF_VERTICES_PER_TRIANGLE];

	triangle[0] = point0;
	triangle[1] = point1;
	triangle[2] = point2;

	render_polygon_z_fail_transparent(triangle, NUMBER_OF_VERTICES_PER_TRIANGLE, color);
}

/* ---------- private code */

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}
