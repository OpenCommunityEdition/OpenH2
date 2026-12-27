#ifndef __FOLLOWING_CAMERA_H__
#define __FOLLOWING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct following_camera
{
	bool initialized;
	bool confined;
	bool crouched;
	bool zoomed;
	bool tight_track;
	short zoom_level;
	long unit_index;
	short seat_index;
	real_euler_angles2d facing_offset;
	real distance_scale;
};

/* ---------- prototypes */

void following_camera_new(following_camera *camera);
void following_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
void following_camera_update(void *camera_data, camera_control const *controls, observer_command *result);

#endif // __FOLLOWING_CAMERA_H__
