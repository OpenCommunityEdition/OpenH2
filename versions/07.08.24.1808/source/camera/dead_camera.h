#ifndef __DEAD_CAMERA_H__
#define __DEAD_CAMERA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- types */

struct s_dead_camera
{
	real_point3d position;
	real_point3d falling_camera_position;
	real_euler_angles2d orientation;
	real distance;
	real field_of_view;
	real timer;
	long player_index;
	long current_player_index;
	long unit_index;
	real switch_timer;
	byte falling_ticks;
	char user_index;
};

/* ---------- forward declarations */

struct s_camera_control;
struct s_observer_command;

/* ---------- prototypes */

void dead_camera_new_fast_switch(s_dead_camera *camera, long user_index);
void dead_camera_new(s_dead_camera *camera, long user_index, long unit_index);
long find_an_object(void);
void dead_camera_advance(s_dead_camera *camera);
void dead_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result);

#endif // __DEAD_CAMERA_H__
