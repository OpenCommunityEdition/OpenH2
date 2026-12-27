/* ---------- headers */

#include "stdafx.h"
#include "sapien/create_tool_cursor.h"
#include "math/real_math.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "physics/collisions.h"
#include "render/render_cameras.h"
#include "sapien/editor.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

enum
{
	k_maximum_ignored_object_count = 200
};

/* ---------- prototypes/OBJECT_PLACEMENT.CPP */

s_scenario_object *object_get_scenario_object(long object_index);

/* ---------- code */

bool editor_collision_test_vector(real_point3d const *point, real_vector3d const *vector, unsigned long flags, collision_result *collision)
{
	bool result = false;

	if (game_is_running)
	{
		long ignore_object_index = NONE;
		real_point3d position = *point;
		real_vector3d test_vector = *vector;
		long ignored_object_count = 0;
		unsigned long test_flags = _collision_test_for_projectiles_flags;

		if (TEST_FLAG(flags, _editor_collision_back_facing_surfaces_bit))
		{
			SET_FLAG(test_flags, _collision_test_front_facing_surfaces_bit, false);
			SET_FLAG(test_flags, _collision_test_back_facing_surfaces_bit, true);
		}

		do
		{
			real_vector3d temp;

			result = collision_test_vector(test_flags, &position, &test_vector, ignore_object_index, collision) == true;

			vector_from_points3d(&collision->point, &position, &temp);
			add_vectors3d(&test_vector, &temp, &test_vector);
			position = collision->point;

			if (collision->type == _collision_result_object)
			{
				s_scenario_object *scenario_object = object_get_scenario_object(collision->object_index);

				if (scenario_object && scenario_object->object.environment_object_index != NONE)
				{
					break;
				}

				ignore_object_index = collision->object_index;
			}
		}
		while (collision->type == _collision_result_object && ignored_object_count++ < k_maximum_ignored_object_count);
	}

	return result;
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
	real scale = 2.0f * size / render_projection_sphere_diameter_in_pixels(&editor_render_projection, &position, size);
	real smallest_size = size / 64.0f;

	return MIN(MAX(minimum_size, smallest_size), scale * size);
}

bool editor_get_cursor_world_point(real_point2d const *cursor_pos, real_point3d *world_pos)
{
	real_point3d pos;
	real_vector3d vec;
	collision_result collision;
	bool result;

	editor_get_inverse_transform_point(cursor_pos, &pos, &vec);
	result = editor_collision_test_vector(&pos, &vec, 0, &collision);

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
