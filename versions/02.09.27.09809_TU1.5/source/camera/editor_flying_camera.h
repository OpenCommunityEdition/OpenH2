#ifndef __EDITOR_FLYING_CAMERA_H__
#define __EDITOR_FLYING_CAMERA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_editor_camera_flying = 0,
	_editor_camera_orbiting,
	NUMBER_OF_EDITOR_CAMERA_MODES
};

/* ---------- forward declarations */

union real_euler_angles2d;
union real_euler_angles3d;
union real_point3d;
struct s_camera_control;
struct s_flying_camera;
struct s_observer_command;

/* ---------- prototypes */

void editor_camera_new(s_flying_camera *camera, long local_player_index);
void editor_camera_get_focus(real_point3d *position, real_euler_angles2d *angles);
void editor_camera_set_focus(real_point3d const *position, real_euler_angles2d const *angles);
void editor_camera_move_to_point(real_point3d const *point);
void editor_camera_set_position(real_point3d const *point, real_euler_angles2d const *angles);
void editor_camera_set_position_and_roll(real_point3d const *point, real_euler_angles3d const *angles);
void editor_camera_bump_speed(void);
int editor_camera_get_speed(void);
bool editor_camera_use_roll(bool new_use_roll);
void editor_camera_set_unit_focus(long unit_index);
long editor_camera_get_unit_focus(void);
void editor_camera_set_mode(short mode);
short editor_camera_get_mode(void);
void editor_camera_update(void *camera, s_camera_control const *controls, s_observer_command *result);
void editor_camera_set_scripted(bool scripted);
bool editor_camera_get_scripted(void);
real editor_camera_get_field_of_view(void);

#endif // __EDITOR_FLYING_CAMERA_H__
