/* ---------- headers */

#include "stdafx.h"
#include "sapien/create_tool_cursor.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "render/render_cameras.h"
#include "sapien/editor.h"
#include "sapien/editor_collision_planes.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_ignored_object_count = 200
};

/* ---------- code */

bool editor_collision_test_vector(real_point3d const *point, real_vector3d const *vector, unsigned long flags, long ignored_object_index, editor_collision_result *result)
{
	bool hit = false;

	result->type = NONE;

	if (editor_map_is_loaded)
	{
		collision_result private_result;
		long last_object_index = NONE;
		real_point3d position = *point;
		real_vector3d test_vector = *vector;
		long ignored_object_count = 0;
		unsigned long test_flags = _collision_test_objects_sight_blocking_flags | _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);

		if (TEST_FLAG(flags, _editor_collision_back_facing_surfaces_bit))
		{
			SET_FLAG(test_flags, _collision_test_front_facing_surfaces_bit, false);
			SET_FLAG(test_flags, _collision_test_back_facing_surfaces_bit, true);
		}

		if (TEST_FLAG(flags, _editor_collision_ignore_objects_bit))
		{
			test_flags &= ~(FLAG(_collision_test_objects_bit) | _collision_test_objects_all_types_flags);
		}
		else
		{
			test_flags |= _collision_test_objects_all_types_flags;
		}

		do
		{
			real_vector3d temp;

			hit = collision_test_vector(test_flags, &position, &test_vector, last_object_index, NONE, &private_result) == true;

			vector_from_points3d(&private_result.point, &position, &temp);
			add_vectors3d(&test_vector, &temp, &test_vector);
			position = private_result.point;

			if (private_result.type == _collision_result_object)
			{
				if (TEST_FLAG(flags, _editor_collision_test_return_objects_bit))
				{
					break;
				}

				if (private_result.object_index != ignored_object_index)
				{
					object_datum *object = object_get(private_result.object_index);

					if (object->object.flags.test(_object_static_pathfinding_bit) || object->object.object_identifier.get_source() == _object_source_structure_object)
					{
						break;
					}
				}

				last_object_index = private_result.object_index;
			}
		}
		while (private_result.type == _collision_result_object && ignored_object_count++ < k_maximum_ignored_object_count);

		if (hit)
		{
			switch (private_result.type)
			{
				case _collision_result_structure:
					result->type = _editor_collision_structure;
					break;
				case _collision_result_object:
					result->type = _editor_collision_object;
					break;
				default:
					result->type = _editor_collision_other;
					break;
			}

			result->object_index = private_result.object_index;
			result->point = private_result.point;
			result->plane = private_result.plane;
			result->location = private_result.location;
		}

		if (!TEST_FLAG(flags, _editor_collision_ignore_collision_planes_bit))
		{
			real closest_t = 1.0f;
			real_vector3d plane_vector;

			if (hit)
			{
				vector_from_points3d(point, &private_result.point, &plane_vector);
			}
			else
			{
				plane_vector = *vector;
			}

			if (!realcmp(plane_vector.k, 0.0f))
			{
				for (long plane_index = 0; plane_index < editor_collision_planes.count; plane_index++)
				{
					s_editor_collision_plane const *collision_plane = TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane);

					if (!TEST_FLAG(collision_plane->flags, _editor_collision_plane_disabled_bit))
					{
						real_plane3d z_plane;

						z_plane.n = *global_up3d;
						z_plane.d = collision_plane->z;

						real t = vector_intersect_plane3d(point, &plane_vector, &z_plane);

						if (t >= 0.0f && t < closest_t)
						{
							closest_t = t;
							result->type = _editor_collision_other;
							result->plane = z_plane;
							result->object_index = NONE;
							point_from_line3d(point, &plane_vector, t, &result->point);
							hit = true;
						}
					}
				}
			}
		}
	}

	return hit;
}

void editor_get_inverse_transform_point(real_point2d const *cursor_pos, real_point3d *world_pos, real_vector3d *world_vec)
{
	RECT rect;
	rectangle2d screen_size;

	GetClientRect(window_globals.hWndPresentTarget, &rect);

	screen_size.x0 = 0;
	screen_size.y0 = 0;
	screen_size.x1 = (short)rect.right;
	screen_size.y1 = (short)rect.bottom;

	*world_pos = editor_render_camera.position;

	render_camera_screen_to_view(&editor_render_camera, &editor_render_projection, &screen_size, cursor_pos, world_vec);
	matrix4x3_transform_vector(&editor_render_projection.view_to_world, world_vec, world_vec);
	scale_vector3d(world_vec, editor_render_camera.z_far, world_vec);
}

real editor_get_world_size(real_point3d const &position, real minimum_size, real size)
{
	real viewport_scale = (editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0) / 640.0f;
	real scale = 2.0f * size / render_projection_sphere_diameter_in_pixels(&editor_render_projection, &position, size);
	real smallest_size = size / 64.0f;

	return MIN(MAX(minimum_size, smallest_size), scale * size) * viewport_scale;
}

bool editor_get_cursor_world_point(real_point2d const *cursor_pos, real_point3d *world_pos)
{
	real_point3d pos;
	real_vector3d vec;
	editor_collision_result collision;
	bool result;

	editor_get_inverse_transform_point(cursor_pos, &pos, &vec);
	result = editor_collision_test_vector(&pos, &vec, 0, NONE, &collision);

	if (result)
	{
		*world_pos = collision.point;
	}
	else
	{
		point_from_line3d(&pos, &vec, 1.0f, world_pos);
	}

	return result;
}

bool editor_get_cursor_world_point_from_lparam(long lparam, real_point3d *world_pos)
{
	real_point2d cursor_pos;

	cursor_pos.x = LOWORD(lparam);
	cursor_pos.y = HIWORD(lparam);

	return editor_get_cursor_world_point(&cursor_pos, world_pos);
}
