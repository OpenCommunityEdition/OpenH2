#ifndef __FOLLOWING_CAMERA_H__
#define __FOLLOWING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

struct s_following_camera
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
	real field_of_view;
};

/* ---------- forward declarations */

struct s_camera_control;
struct s_observer_command;

/* ---------- prototypes */

void following_camera_new(s_following_camera *camera);
void following_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
void following_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result);

#endif // __FOLLOWING_CAMERA_H__
