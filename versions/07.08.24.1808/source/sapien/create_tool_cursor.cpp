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

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\create_tool_cursor.cpp"

enum
{
	k_maximum_ignored_object_count = 200
};

/* ---------- code */

bool editor_get_cursor_world_point(real_point2d const *cursor_pos, real_point3d *world_pos)
{
	match_line_base(39);

	bool hit = false;
	real_point3d pos;
	real_vector3d vec;
	s_editor_collision_result result;

	match_assert(THIS_FILE, __LINE__Var + 2, cursor_pos);
	match_assert(THIS_FILE, __LINE__Var + 3, world_pos);

	editor_get_inverse_transform_point(cursor_pos, &pos, &vec);
	hit = editor_collision_test_vector(&pos, &vec, 0, NONE, &result);

	if (hit)
	{
		*world_pos = result.point;
	}
	else
	{
		point_from_line3d(&pos, &vec, 1.0f, world_pos);
	}

	return hit;
}

bool editor_get_cursor_world_point_from_lparam(long lparam, real_point3d *world_pos)
{
	match_line_base(66);

	real_point2d cursor_pos;

	match_assert(THIS_FILE, __LINE__Var + 1, world_pos);

	cursor_pos.x = LOWORD(lparam);
	cursor_pos.y = HIWORD(lparam);

	return editor_get_cursor_world_point(&cursor_pos, world_pos);
}

bool editor_collision_test_vector(real_point3d const *point, real_vector3d const *ray_vector, unsigned long flags, long ignored_object_index, s_editor_collision_result *result)
{
	match_line_base(81);

	match_assert(THIS_FILE, __LINE__Var + 1, result);

	bool hit = false;

	result->type = NONE;

	if (editor_map_is_loaded)
	{
		collision_result private_result;
		long last_object_index = NONE;
		real_point3d position = *point;
		real_vector3d vector = *ray_vector;
		long ignored_object_count = 0;
		unsigned long test_flags = _collision_test_objects_sight_blocking_flags | _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);

		if (TEST_FLAG(flags, _editor_collision_back_facing_surfaces_bit))
		{
			SET_FLAG(test_flags, _collision_test_back_facing_surfaces_bit, true);
			SET_FLAG(test_flags, _collision_test_front_facing_surfaces_bit, false);
		}

		if (TEST_FLAG(flags, _editor_collision_ignore_objects_bit))
		{
			match_assert(THIS_FILE, __LINE__Var + 25, !TEST_BIT(flags, _editor_collision_test_return_objects_bit));

			test_flags &= ~(FLAG(_collision_test_objects_bit) | _collision_test_objects_all_types_flags);
		}
		else
		{
			test_flags |= _collision_test_objects_all_types_flags;
		}

		do
		{
			real_vector3d temp;

			hit = collision_test_vector(test_flags, &position, &vector, last_object_index, NONE, &private_result) == true;

			vector_from_points3d(&private_result.point, &position, &temp);
			point_from_line3d((real_point3d *)&vector, &temp, 1.0f, (real_point3d *)&vector);
			position = private_result.point;

			if (private_result.type == _collision_result_object)
			{
				if (TEST_FLAG(flags, _editor_collision_test_return_objects_bit))
				{
					break;
				}
				else if (private_result.object_index != ignored_object_index)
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
				case _collision_result_object:
					result->type = _editor_collision_object;
					break;
				case _collision_result_structure:
					result->type = _editor_collision_structure;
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
			real_vector3d test_vector;
			real closest_t = 1.0f;

			if (hit)
			{
				vector_from_points3d(point, &private_result.point, &test_vector);
			}
			else
			{
				test_vector = *ray_vector;
			}

			if (!realcmp(test_vector.k, 0.0f))
			{
				for (long plane_index = 0; plane_index < editor_collision_planes.count; plane_index++)
				{
					s_editor_collision_plane const *collision_plane = TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane);

					if (!TEST_FLAG(collision_plane->flags, _editor_collision_plane_disabled_bit))
					{
						real_plane3d z_plane;

						z_plane.n = *global_up3d;
						z_plane.d = collision_plane->z;

						real t = vector_intersect_plane3d(point, &test_vector, &z_plane);

						if (t >= 0.0f && t < closest_t)
						{
							hit = true;
							closest_t = t;
							result->type = _editor_collision_other;
							result->plane = z_plane;
							result->object_index = NONE;
							point_from_line3d(point, &test_vector, t, &result->point);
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
	match_line_base(220);

	RECT rect;
	rectangle2d screen_size;

	match_assert(THIS_FILE, __LINE__Var + 1, world_pos);
	match_assert(THIS_FILE, __LINE__Var + 2, world_vec);
	match_assert(THIS_FILE, __LINE__Var + 3, cursor_pos);

	GetClientRect(window_globals.hWndPresentTarget, &rect);

	screen_size.x0 = 0;
	screen_size.x1 = (short)rect.right;
	screen_size.y0 = 0;
	screen_size.y1 = (short)rect.bottom;

	*world_pos = editor_render_camera.position;

	render_camera_screen_to_view(&editor_render_camera, &editor_render_projection, &screen_size, cursor_pos, world_vec);
	matrix4x3_transform_vector(&editor_render_projection.view_to_world, world_vec, world_vec);
	scale_vector3d(world_vec, editor_render_camera.z_far, world_vec);
}

/* The names of the next two are guesses: nothing calls them. */
void editor_get_inverse_transform_cursor(real_point3d *world_pos, real_vector3d *world_vec)
{
	match_line_base(241);

	POINT pos;
	real_point2d cursor_pos;

	match_assert(THIS_FILE, __LINE__Var + 1, world_pos);
	match_assert(THIS_FILE, __LINE__Var + 2, world_vec);

	GetCursorPos(&pos);
	ScreenToClient(window_globals.hWndPresentTarget, &pos);

	cursor_pos.x = (real)pos.x;
	cursor_pos.y = (real)pos.y;

	editor_get_inverse_transform_point(&cursor_pos, world_pos, world_vec);
}

void editor_get_inverse_transform_point_from_lparam(long lparam, real_point3d *world_pos, real_vector3d *world_vec)
{
	match_line_base(257);

	real_point2d cursor_pos;

	match_assert(THIS_FILE, __LINE__Var + 1, world_pos);
	match_assert(THIS_FILE, __LINE__Var + 2, world_vec);

	cursor_pos.x = LOWORD(lparam);
	cursor_pos.y = HIWORD(lparam);

	editor_get_inverse_transform_point(&cursor_pos, world_pos, world_vec);
}

real editor_get_world_size(real_point3d const &position, real minimum_size, real size)
{
	real viewport_scale = (editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0) / 640.0f;
	real scale = 2.0f * size / render_projection_sphere_diameter_in_pixels(&editor_render_projection, &position, size);

	return viewport_scale * MIN(MAX(minimum_size, size / 64.0f), scale * size);
}
