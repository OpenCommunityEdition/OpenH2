#ifndef __FLYING_CAMERA_H__
#define __FLYING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct flying_camera
{
	real_point3d position;
	real_euler_angles2d orientation;
	real roll;
	real field_of_view;
};

/* ---------- prototypes */

void flying_camera_new(flying_camera *camera);
void flying_camera_new_from_point_and_vector(flying_camera *camera, real_point3d const *focus, real_vector3d const *orientation);
void flying_camera_update(void *camera_data, camera_control const *controls, observer_command *result);

#endif // __FLYING_CAMERA_H__
