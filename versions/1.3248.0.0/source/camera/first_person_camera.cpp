#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\first_person_camera.cpp"

#define DEFAULT_HORIZONTAL_FIELD_OF_VIEW_CHANGE_TIME 0.18f

/* ---------- prototypes */

bool mcc_camera_use_centered_crosshair(long user_index);
bool mcc_camera_get_field_of_view(long user_index, real *field_of_view);

void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, s_observer_command *result);

/* ---------- code */

void first_person_camera_new(s_first_person_camera *camera)
{
	match_assert(THIS_FILE, 41, camera);

	camera->last_field_of_view = 0.0f;
	camera->unknown4 = 0.0f;
}

void first_person_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	unit_datum const *unit = unit_get(unit_index);

	unit_get_camera_position(unit_index, position);
	*forward = unit->unit.aiming_vector;

	if (unit->object.parent_object_index != NONE)
	{
		object_datum const *vehicle = (object_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

		if (vehicle)
		{
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 68, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_slave_first_person_camera_bit))
			{
				object_marker marker;

				if (object_get_markers_by_string_id(unit->object.parent_object_index, _string_id_primary_trigger, &marker, 1))
				{
					*position = marker.matrix.origin;
					*forward = marker.matrix.matrix3x3.forward;
				}
			}
		}
	}
}

void first_person_camera_fake(long unit_index, s_observer_command *result)
{
	unit_datum const *unit = unit_get(unit_index);

	first_person_camera_for_unit_and_vector(unit_index, &unit->unit.aiming_vector, result);
}

void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, s_observer_command *result)
{
	result->timer = 0.0f;
	result->flags = 0;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->forward = *forward;
	result->horizontal_field_of_view = observer_suggested_field_of_view();
	generate_up_vector3d(&result->forward, &result->up);
	match_assert(THIS_FILE, 101, valid_real_vector3d_axes2(&result->forward, &result->up));

	if (unit_index != NONE)
	{
		unit_datum const *unit = unit_get(unit_index);

		unit_get_camera_position(unit_index, &result->focus_position);
		object_get_velocities(unit_index, &result->focus_velocity, NULL);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum const *vehicle = (object_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

			if (vehicle)
			{
				vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
				unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 121, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (seat->flags.test(_unit_seat_slave_first_person_camera_bit))
				{
					object_marker marker;

					if (object_get_markers_by_string_id(unit->object.parent_object_index, _string_id_primary_trigger, &marker, 1))
					{
						result->focus_position = marker.matrix.origin;
						result->forward = marker.matrix.matrix3x3.forward;
						result->up = marker.matrix.matrix3x3.up;
					}
				}
				else
				{
					real_point3d vehicle_origin;
					real_matrix4x3 matrix;

					object_get_origin(unit->object.parent_object_index, &vehicle_origin);
					matrix4x3_from_point_and_vectors(&matrix, &vehicle_origin, &vehicle->object.forward, &vehicle->object.up);
					matrix4x3_inverse_transform_normal(&matrix, &result->forward, &result->forward);
					generate_up_vector3d(&result->forward, &result->up);
					matrix4x3_transform_normal(&matrix, &result->forward, &result->forward);
					matrix4x3_transform_normal(&matrix, &result->up, &result->up);
				}
			}
		}

		result->flags = FLAG(_observer_command_valid_bit);
	}

	observer_validate_camera_command(result);
}

void first_person_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result)
{
	s_first_person_camera *camera = (s_first_person_camera *)camera_data;
	long unit_index = player_get_unit_index_from_user_index(controls->user_index);

	match_assert(THIS_FILE, 194, camera);
	match_assert(THIS_FILE, 195, result);

	{
		real_vector3d aiming_vector;

		player_control_get_aiming_vector(controls->user_index, &aiming_vector);
		first_person_camera_for_unit_and_vector(unit_index, &aiming_vector, result);
	}

	{
		real_point2d offsets = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control)->crosshair_location;

		set_real_point2d(&result->view_offset, offsets.x, offsets.y);
	}

	if (mcc_camera_use_centered_crosshair(controls->user_index))
	{
		set_real_point2d(&result->view_offset, 0.0f, 0.0f);
	}

	result->horizontal_field_of_view = player_control_get_field_of_view(controls->user_index) * g_camera_field_of_view_scale;
	result->horizontal_field_of_view = PIN(result->horizontal_field_of_view, k_horizontal_field_of_view_min, k_horizontal_field_of_view_max);

	if (mcc_camera_get_field_of_view(controls->user_index, &result->field_of_view_override))
	{
		SET_FLAG(result->flags, _observer_command_field_of_view_override_bit, true);
	}

	if (camera->last_field_of_view != result->horizontal_field_of_view)
	{
		result->field_of_view_timer = DEFAULT_HORIZONTAL_FIELD_OF_VIEW_CHANGE_TIME;
		result->field_of_view_flags = FLAG(_observer_time_valid_bit);
		camera->last_field_of_view = result->horizontal_field_of_view;
	}
}
