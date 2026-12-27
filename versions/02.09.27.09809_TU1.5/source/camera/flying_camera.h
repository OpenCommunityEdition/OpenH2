#ifndef __FLYING_CAMERA_H__
#define __FLYING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

struct s_flying_camera
{
	real_point3d position;
	real_euler_angles2d orientation;
	real roll;
	real field_of_view;
};

/* ---------- forward declarations */

struct s_camera_control;
struct s_observer_command;

/* ---------- prototypes */

void flying_camera_new(s_flying_camera *camera);
void flying_camera_new_from_point_and_vector(s_flying_camera *camera, real_point3d const *focus, real_vector3d const *orientation);
void flying_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result);

/* ---------- globals */

extern long g_current_flag_index;
extern real g_camera_field_of_view_scale;

#endif // __FLYING_CAMERA_H__
