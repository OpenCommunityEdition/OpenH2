/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\camera\\flying_camera.cpp"

#define FLYING_CAMERA_MAXIMUM_PITCH 1.5676548f

/* ---------- public code */

void flying_camera_new(flying_camera *camera)
{
	match_vassert(THIS_FILE, 13, sizeof(flying_camera) < k_director_camera_data_size, "sizeof(struct flying_camera)<DIRECTOR_CAMERA_DATA_SIZE");

	camera->position.x = camera->position.y = 0.0f;
	camera->orientation.yaw = 0.0f;
	camera->orientation.pitch = 0.0f;
	camera->roll = 0.0f;
	camera->field_of_view = observer_default_field_of_view();
}

void flying_camera_new_from_point_and_vector(flying_camera *camera, real_point3d const *focus, real_vector3d const *orientation)
{
	flying_camera_new(camera);
	camera->position = *focus;
	euler_angles2d_from_vector3d(&camera->orientation, orientation);
}

void flying_camera_update(void *camera_data, camera_control const *controls, observer_command *result)
{
	flying_camera *camera = (flying_camera *)camera_data;

	match_assert(THIS_FILE, 42, camera);
	match_assert(THIS_FILE, 43, controls);
	match_assert(THIS_FILE, 44, result);

	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -FLYING_CAMERA_MAXIMUM_PITCH, FLYING_CAMERA_MAXIMUM_PITCH);
		camera->roll += controls->facing_delta.roll;
	}

	result->timer = 0.3f;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	observer_up_from_forward(&result->forward, &result->up);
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
		camera->position = new_position;
	}

	result->focus_position = camera->position;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->horizontal_field_of_view = camera->field_of_view;
	result->flags = FLAG(_observer_command_valid_bit);

	match_assert_valid_observer_command(THIS_FILE, 134, result);
}
