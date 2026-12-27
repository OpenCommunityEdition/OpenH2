#ifndef __ORBITING_CAMERA_H__
#define __ORBITING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

struct s_orbiting_camera
{
	real_euler_angles2d orientation;
	real distance;
};

/* ---------- forward declarations */

struct s_camera_control;
struct s_observer_command;

/* ---------- prototypes */

void orbiting_camera_new(s_orbiting_camera *camera, real distance, real_vector3d const *facing);
void orbiting_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result);

#endif // __ORBITING_CAMERA_H__
