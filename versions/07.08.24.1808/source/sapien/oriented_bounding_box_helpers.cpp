/* ---------- headers */

#include "stdafx.h"
#include "sapien/oriented_bounding_box_helpers.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "sapien/editor.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\oriented_bounding_box_helpers.cpp"

/* ---------- prototypes */

static void get_bounding_box_face_points(real_matrix4x3 const *matrix, real_rectangle3d const *bounds, real_point3d *points, long face_index);

/* ---------- code */

bool vector_intersects_bounding_box_face(real_point3d const *point, real_vector3d const *vector, real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long face_index, real_point3d *out_hit_point)
{
	match_line_base(48);
	match_assert(THIS_FILE, __LINE__Var + 1, out_hit_point);

	real t;
	real_point3d corners[4];

	get_bounding_box_face_points(matrix, bounds, corners, face_index);

	bool result = vector_intersects_triangle3d(point, vector, &corners[0], &corners[1], &corners[2], &t, NULL, NULL) ||
		vector_intersects_triangle3d(point, vector, &corners[2], &corners[3], &corners[0], &t, NULL, NULL);

	if (result)
	{
		point_from_line3d(point, vector, t, out_hit_point);
	}

	return result;
}

static void get_bounding_box_face_points(real_matrix4x3 const *matrix, real_rectangle3d const *bounds, real_point3d *points, long face_index)
{
	long side = face_index % 2;
	long axis0 = face_index / 2;
	long axis1 = (axis0 + 1) % 3;
	long axis2 = (axis0 + 2) % 3;

	for (long point_index = 0; point_index < 4; point_index++)
	{
		bool high1 = point_index == 1 || point_index == 2;
		bool high2 = TEST_FLAG(point_index, 1);

		points[point_index].n[axis0] = bounds->m[axis0][side];
		points[point_index].n[axis1] = bounds->m[axis1][high1 ? 1 : 0];
		points[point_index].n[axis2] = bounds->m[axis2][high2 ? 1 : 0];
	}

	matrix4x3_transform_points(matrix, 4, points, points);
}

void render_bounding_box_faces(real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long active_face_index, bool selected, bool highlight_active_face)
{
	real_argb_color color = selected ? *global_real_argb_green : *global_real_argb_red;

	color.alpha = 0.2f;

	for (long face_index = 0; face_index < k_number_of_bounding_box_faces; face_index++)
	{
		real_point3d face_vertices[4];

		get_bounding_box_face_points(matrix, bounds, face_vertices, face_index);

		if ((selected || highlight_active_face) && face_index == active_face_index)
		{
			real_argb_color selected_face_color = *global_real_argb_red;

			selected_face_color.alpha = 0.4f;
			render_debug_polygon(face_vertices, 4, &selected_face_color);
		}
		else
		{
			render_debug_polygon(face_vertices, 4, &color);

			real_vector3d face_normal;
			long axis = face_index / 2;
			long side = face_index % 2;
			real_vector3d local_ray = { };

			local_ray.n[axis] = (real)(side ? 1 : -1);
			matrix4x3_transform_vector(matrix, &local_ray, &face_normal);

			if (dot_product3d(&face_normal, &editor_render_camera.forward) < 0.0f)
			{
				render_debug_polygon_edges(face_vertices, 4, selected ? global_real_argb_green : global_real_argb_red);
			}
		}
	}
}
