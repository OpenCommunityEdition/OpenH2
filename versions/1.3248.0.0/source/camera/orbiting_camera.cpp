#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define ORBITING_CAMERA_MAXIMUM_PITCH (72.0f * _pi / 180.0f)
#define ORBITING_CAMERA_MINIMUM_DISTANCE 0.6f

/* ---------- globals */

static real const orbiting_camera_latency = 0.5f;
static real const orbiting_camera_height = 0.52f; // the name is a guess

/* ---------- public code */

void orbiting_camera_new(s_orbiting_camera *camera, real distance, real_vector3d const *facing)
{
	camera->distance = distance;
	euler_angles2d_from_vector3d(&camera->orientation, facing);
}

void orbiting_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result)
{
	s_orbiting_camera *camera = (s_orbiting_camera *)camera_data;
	s_unit_camera_info camera_info;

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
		generate_up_vector3d(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->focus_position.z += orbiting_camera_height;
		result->flags = FLAG(_observer_command_valid_bit);
	}

	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = camera->distance;
	result->horizontal_field_of_view = observer_suggested_field_of_view();
	result->timer = orbiting_camera_latency;
	observer_validate_camera_command(result);
}
