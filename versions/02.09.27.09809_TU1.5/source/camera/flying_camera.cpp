/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "editor/editor_flags.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\camera\\flying_camera.cpp"

#define FLYING_CAMERA_MAXIMUM_PITCH 1.5676548f

enum
{
	k_flying_camera_collision_test_flags = FLAG(_collision_test_structure_bit)
		| FLAG(_collision_test_instanced_geometry_bit)
		| FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_objects_scenery_bit)
		| FLAG(_collision_test_objects_machines_bit)
		| FLAG(_collision_test_objects_crates_bit)
};

/* ---------- globals */

long g_current_flag_index = NONE;
real g_camera_field_of_view_scale = 1.0f;

/* ---------- public code */

void flying_camera_new(s_flying_camera *camera)
{
	match_assert(THIS_FILE, 32, sizeof(s_flying_camera)<k_director_camera_data_size);

	camera->position.x = camera->position.y = 0.0f;
	camera->orientation.yaw = 0.0f;
	camera->orientation.pitch = 0.0f;
	camera->roll = 0.0f;
	camera->field_of_view = observer_suggested_field_of_view();
}

void flying_camera_new_from_point_and_vector(s_flying_camera *camera, real_point3d const *focus, real_vector3d const *orientation)
{
	flying_camera_new(camera);
	camera->position = *focus;
	euler_angles2d_from_vector3d(&camera->orientation, orientation);
}

void flying_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result)
{
	s_flying_camera *camera = (s_flying_camera *)camera_data;

	match_assert(THIS_FILE, 61, camera);
	match_assert(THIS_FILE, 62, controls);
	match_assert(THIS_FILE, 63, result);

	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -FLYING_CAMERA_MAXIMUM_PITCH, FLYING_CAMERA_MAXIMUM_PITCH);
		camera->roll += controls->facing_delta.roll;
	}

	if (controls->active && controls->button_x_pressed)
	{
		real_point3d look_at_position;
		real_vector3d camera_to_position;
		real_vector3d normalized_camera_to_position;
		real_point3d new_position;

		g_current_flag_index = editor_flag_find_next_camera_flag(g_current_flag_index, &look_at_position);
		vector_from_points3d(&camera->position, &look_at_position, &camera_to_position);
		normalized_camera_to_position = camera_to_position;
		normalize3d_with_default(&normalized_camera_to_position, global_down3d);
		new_position = look_at_position;
		subtract_vectors3d((real_vector3d *)&look_at_position, &normalized_camera_to_position, (real_vector3d *)&new_position);

		if (valid_world_real_point3d(&new_position))
		{
			camera->position = new_position;
			euler_angles2d_from_vector3d(&camera->orientation, &normalized_camera_to_position);
		}
	}

	result->timer = 0.3f;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	generate_up_vector3d(&result->forward, &result->up);
	rotate_vector_about_axis(&result->up, &result->forward, sine(camera->roll), cosine(camera->roll));

	if (controls->active)
	{
		real cosine_yaw = cosine(camera->orientation.yaw);
		real sine_yaw = sine(camera->orientation.yaw);
		real_vector3d displacement;
		real_point3d new_position;

		displacement.i = cosine_yaw * controls->position_delta.i - sine_yaw * controls->position_delta.j;
		displacement.j = sine_yaw * controls->position_delta.i + cosine_yaw * controls->position_delta.j;
		displacement.k = controls->position_delta.k;
		new_position.x = camera->position.x + displacement.i;
		new_position.y = camera->position.y + displacement.j;
		new_position.z = camera->position.z + displacement.k;

		if (valid_world_real_point3d(&new_position))
		{
			camera->position = new_position;
		}

		if (controls->button_a_pressed)
		{
			collision_result collision;
			real const k_zip_distance = 2000.0f;
			real_vector3d zip_vector;
			bool hit;

			scale_vector3d(&result->forward, k_zip_distance, &zip_vector);
			collision_log_begin_user(THIS_FILE, 146, _collision_user_observer);
			hit = collision_test_vector(k_flying_camera_collision_test_flags, &new_position, &zip_vector, NONE, NONE, &collision);
			collision_log_end_user(THIS_FILE, 148);

			if (hit)
			{
				real zip_distance = collision.t * k_zip_distance - 1.0f;
				real_vector3d move_vector;
				real_point3d move_result;

				if (zip_distance > 0.0f)
				{
					scale_vector3d(&result->forward, zip_distance, &move_vector);
					add_vectors3d((real_vector3d *)&new_position, &move_vector, (real_vector3d *)&move_result);

					if (valid_world_real_point3d(&move_result))
					{
						camera->position = move_result;
					}
				}
			}
		}
	}

	result->focus_position = camera->position;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;

	if (camera->field_of_view == 0.0f)
	{
		result->horizontal_field_of_view = observer_suggested_field_of_view();
	}
	else
	{
		real const scaled_field_of_view = g_camera_field_of_view_scale * camera->field_of_view;
		result->horizontal_field_of_view = PIN(scaled_field_of_view, k_horizontal_field_of_view_min, k_horizontal_field_of_view_max);
	}

	result->flags = FLAG(_observer_command_valid_bit);
	observer_validate_camera_command(result);
}
