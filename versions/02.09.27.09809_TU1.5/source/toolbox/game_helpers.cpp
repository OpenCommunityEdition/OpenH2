/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "toolbox/game_helpers.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\toolbox\\game_helpers.cpp"

enum
{
	_collision_test_for_look_at_point_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit) |
		FLAG(_collision_test_objects_crates_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	MAXIMUM_LOOK_AT_POINT_OBJECTS = 200
};

/* ---------- public code */

bool user_get_look_at_point(long user_index, real_point3d *result_point)
{
	match_assert(THIS_FILE, 18, result_point);

	bool hit = false;

	if (user_index != NONE)
	{
		real_point3d origin;
		real_vector3d ray;
		long unit_index;

		if (director_get_perspective(user_index) == _director_perspective_first_person &&
			(unit_index = players_user_is_active(user_index) ? (DATUM_GET(player_data, player_index_from_user_index(user_index), player_datum))->unit_index : NONE) != NONE)
		{
			unit_get_camera_position(unit_index, &origin);
			player_control_get_aiming_vector(user_index, &ray);
		}
		else
		{
			s_observer_result const *camera = observer_get_camera(user_index);

			origin = camera->position;
			ray = camera->forward;
		}

		scale_vector3d(&ray, 1000.0f, &ray);

		{
			unsigned long collision_flags = _collision_test_for_look_at_point_flags;
			collision_result result;
			long ignore_object_index = NONE;
			long times = 0;

			{
				real_point3d position = origin;
				real_vector3d vector = ray;

				do
				{
					hit = collision_test_vector(collision_flags, &position, &vector, ignore_object_index, NONE, &result);

					{
						real_vector3d temp;

						/* What is left of the ray. */
						vector_from_points3d(&result.point, &position, &temp);
						point_from_line3d((real_point3d *)&vector, &temp, 1.0f, (real_point3d *)&vector);
					}

					position = result.point;

					if (result.type == _collision_result_object)
					{
						if (result.object_index != ignore_object_index)
						{
							object_datum const *object = (object_datum const *)object_get_and_verify_type(result.object_index, NONE);

							if (object->object.flags.test(_object_static_pathfinding_bit) || object->object.object_identifier.get_source() == _object_source_structure_object)
							{
								break;
							}
						}

						ignore_object_index = result.object_index;
					}
				}
				while (result.type == _collision_result_object && times++ < MAXIMUM_LOOK_AT_POINT_OBJECTS);
			}

			if (hit)
			{
				*result_point = result.point;
			}
		}
	}

	return hit;
}
