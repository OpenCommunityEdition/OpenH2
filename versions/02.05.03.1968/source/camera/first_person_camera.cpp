/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "game/player_control.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\camera\\first_person_camera.cpp"

#define DEFAULT_HORIZONTAL_FIELD_OF_VIEW_CHANGE_TIME 0.18f

/* ---------- prototypes */

static void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, observer_command *result);

/* ---------- globals */

real global_lean_angle = 0.34906584f; /* 20 degrees */
real global_lean_turn_angle = 0.5235988f; /* 30 degrees */
real global_lean_pivot_offset = 1.3f;
real global_lean_return_amount = 0.6f;

/* ---------- code */

void first_person_camera_new(first_person_camera *camera)
{
	match_vassert(THIS_FILE, 27, sizeof(first_person_camera) < k_director_camera_data_size, "sizeof(struct first_person_camera)<DIRECTOR_CAMERA_DATA_SIZE");
	match_assert(THIS_FILE, 28, camera);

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
			vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (TEST_BIT(seat->flags, _unit_seat_slave_first_person_camera_bit))
			{
				object_marker marker;

				if (object_get_markers_by_name(unit->object.parent_object_index, "primary trigger", &marker, 1))
				{
					*position = marker.matrix.position;
					*forward = marker.matrix.forward;
				}
			}
		}
	}
}

void first_person_camera_fake(long unit_index, observer_command *result)
{
	unit_datum const *unit = unit_get(unit_index);

	first_person_camera_for_unit_and_vector(unit_index, &unit->unit.aiming_vector, result);
}

static void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, observer_command *result)
{
	result->timer = 0.0f;
	result->flags = 0;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->forward = *forward;
	result->horizontal_field_of_view = observer_default_field_of_view();
	observer_up_from_forward(&result->forward, &result->up);
	match_assert(THIS_FILE, 87, valid_real_vector3d_axes2(&result->forward, &result->up));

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
				vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
				unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (TEST_BIT(seat->flags, _unit_seat_slave_first_person_camera_bit))
				{
					object_marker marker;

					if (object_get_markers_by_name(unit->object.parent_object_index, "primary trigger", &marker, 1))
					{
						result->focus_position = marker.matrix.position;
						result->forward = marker.matrix.forward;
						result->up = marker.matrix.up;
					}
				}
				else
				{
					real_matrix4x3 matrix;

					matrix4x3_from_point_and_vectors(&matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);
					matrix4x3_inverse_transform_normal(&matrix, &result->forward, &result->forward);
					observer_up_from_forward(&result->forward, &result->up);
					matrix4x3_transform_normal(&matrix, &result->forward, &result->forward);
					matrix4x3_transform_normal(&matrix, &result->up, &result->up);
				}
			}
		}

		result->flags = FLAG(_observer_command_valid_bit);
	}

	match_assert_valid_observer_command(THIS_FILE, 138, result);
}

void first_person_camera_update(void *camera_data, camera_control const *controls, observer_command *result)
{
	first_person_camera *camera = (first_person_camera *)camera_data;
	long unit_index = player_control_get_unit_index(controls->user_index);

	match_assert(THIS_FILE, 163, camera);
	match_assert(THIS_FILE, 164, result);

	real_vector3d forward;

	player_control_get_aiming_vector(controls->user_index, &forward);
	first_person_camera_for_unit_and_vector(unit_index, &forward, result);

	result->horizontal_field_of_view = player_control_get_field_of_view(controls->user_index);
	if (camera->last_field_of_view != result->horizontal_field_of_view)
	{
		result->field_of_view_timer = DEFAULT_HORIZONTAL_FIELD_OF_VIEW_CHANGE_TIME;
		result->field_of_view_flags = FLAG(_observer_time_valid_bit);
		camera->last_field_of_view = result->horizontal_field_of_view;
	}

	if (unit_index != NONE)
	{
		biped_datum const *biped = biped_try_and_get(unit_index);

		if (biped)
		{
			real lean = SGN(biped->biped.lean) * transition_function_evaluate(_transition_function_early, fabs(biped->biped.lean));
			real lean_angle = global_lean_angle * lean;
			real turn_angle = global_lean_turn_angle * lean;
			real return_angle = -global_lean_return_amount * lean_angle;
			real_point3d pivot;

			rotate_vector_about_axis(&result->forward, &result->up, sine(turn_angle), cosine(turn_angle));
			point_from_line3d(&result->focus_position, &result->up, -global_lean_pivot_offset, &pivot);
			rotate_vector_about_axis(&result->up, &result->forward, sine(lean_angle), cosine(lean_angle));
			point_from_line3d(&pivot, &result->up, global_lean_pivot_offset, &result->focus_position);
			rotate_vector_about_axis(&result->up, &result->forward, sine(return_angle), cosine(return_angle));
		}
	}
}
