/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "cseries/cseries_windows.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define ORBITING_CAMERA_MAXIMUM_PITCH (72.0f * _pi / 180.0f)
#define ORBITING_CAMERA_MINIMUM_DISTANCE 0.6f

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\camera\\orbiting_camera.cpp"

/* ---------- globals */

static real const orbiting_camera_latency = 0.5f;
static real const orbiting_camera_z_offset = 0.52f;

/* ---------- public code */

void orbiting_camera_new(orbiting_camera *camera, real distance, real_vector3d const *facing)
{
	match_vassert(THIS_FILE, 19, sizeof(orbiting_camera) < k_director_camera_data_size, "sizeof(struct orbiting_camera)<DIRECTOR_CAMERA_DATA_SIZE");

	camera->distance = distance;
	euler_angles2d_from_vector3d(&camera->orientation, facing);
}

void orbiting_camera_update(void *camera_data, camera_control const *controls, observer_command *result)
{
	orbiting_camera *camera = (orbiting_camera *)camera_data;
	unit_camera_info camera_info;

	player_control_get_unit_camera_info(controls->user_index, &camera_info);
	result->focus_position = camera_info.unit_origin;

	if (controls->active)
	{
		camera->orientation.yaw -= controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch - controls->facing_delta.pitch, -ORBITING_CAMERA_MAXIMUM_PITCH, ORBITING_CAMERA_MAXIMUM_PITCH);
		director_inhibit_input(controls->user_index);
	}

	real const k_wheel_scale = -1.0f / 3.0f;
	camera->distance = MAX(controls->wheel_delta * k_wheel_scale + camera->distance, ORBITING_CAMERA_MINIMUM_DISTANCE);

	if (camera_info.unit_index != NONE)
	{
		vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
		observer_up_from_forward(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->focus_position.z += orbiting_camera_z_offset;
		result->flags = FLAG(_observer_command_valid_bit);
	}

	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = camera->distance;
	result->horizontal_field_of_view = observer_default_field_of_view();
	result->timer = orbiting_camera_latency;

	match_assert_valid_observer_command(THIS_FILE, 71, result);
}
