/* ---------- headers */

#include "stdafx.h"
#include "sapien/oriented_bounding_box_helpers.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "sapien/editor.h"

/* ---------- constants */

#define THIS_FILE ".\\oriented_bounding_box_helpers.cpp"

/* ---------- code */

static void get_bounding_box_face_points(real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_point3d *points, long face_index)
{
	long side = face_index % 2;
	long axis0 = face_index / 2;
	long axis1 = (axis0 + 1) % 3;
	long low1 = axis1 * 2;
	long high1 = axis1 * 2 + 1;
	long axis2 = (axis0 + 2) % 3;
	long low2 = axis2 * 2;
	long high2 = axis2 * 2 + 1;

	points[0].n[axis0] = bounds->n[axis0 * 2 + side];
	points[0].n[axis1] = bounds->n[low1];
	points[0].n[axis2] = bounds->n[low2];
	points[1].n[axis0] = bounds->n[axis0 * 2 + side];
	points[1].n[axis1] = bounds->n[high1];
	points[1].n[axis2] = bounds->n[low2];
	points[2].n[axis0] = bounds->n[axis0 * 2 + side];
	points[2].n[axis1] = bounds->n[high1];
	points[2].n[axis2] = bounds->n[high2];
	points[3].n[axis0] = bounds->n[axis0 * 2 + side];
	points[3].n[axis1] = bounds->n[low1];
	points[3].n[axis2] = bounds->n[high2];

	matrix4x3_transform_points(matrix, 4, points, points);
}

bool vector_intersects_bounding_box_face(real_point3d const *point, real_vector3d const *vector, real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long face_index, real_point3d *out_hit_point)
{
	match_assert(THIS_FILE, 49, out_hit_point);

	real_point3d corners[4];
	real t;

	get_bounding_box_face_points(bounds, matrix, corners, face_index);

	if (vector_intersects_triangle3d(point, vector, &corners[0], &corners[1], &corners[2], &t, NULL, NULL) ||
		vector_intersects_triangle3d(point, vector, &corners[2], &corners[3], &corners[0], &t, NULL, NULL))
	{
		point_from_line3d(point, vector, t, out_hit_point);

		return true;
	}

	return false;
}

void render_bounding_box_faces(real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long active_face_index, bool selected, bool highlight_active_face)
{
	real_argb_color color = selected ? *global_real_argb_green : *global_real_argb_red;

	color.alpha = 0.2f;

	for (long face_index = 0; face_index < k_number_of_bounding_box_faces; face_index++)
	{
		real_point3d face_vertices[4];

		get_bounding_box_face_points(bounds, matrix, face_vertices, face_index);

		if ((selected || highlight_active_face) && face_index == active_face_index)
		{
			real_argb_color selected_face_color = *global_real_argb_red;

			selected_face_color.alpha = 0.4f;
			render_debug_polygon(face_vertices, 4, &selected_face_color);
		}
		else
		{
			render_debug_polygon(face_vertices, 4, &color);

			real_vector3d local_ray;
			real_vector3d face_normal;
			unsigned long side_count = 2;

			for (long axis = 0; axis < 3; axis++)
			{
				local_ray.n[axis] = 0.0f;
			}

			local_ray.n[(unsigned long)face_index / side_count] = (real)((unsigned long)face_index % side_count ? 1 : -1);
			matrix4x3_transform_vector(matrix, &local_ray, &face_normal);

			if (dot_product3d(&face_normal, &editor_render_camera.forward) < 0.0f)
			{
				render_debug_polygon_edges(face_vertices, 4, selected ? global_real_argb_green : global_real_argb_red);
			}
		}
	}
}
