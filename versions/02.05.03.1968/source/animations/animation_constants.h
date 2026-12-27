#ifndef __ANIMATION_CONSTANTS_H__
#define __ANIMATION_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_animation_base = 0,
	_animation_overlay,
	_animation_replacement,
	NUMBER_OF_ANIMATION_TYPES
};

enum
{
	_animation_frame_info_none = 0,
	_animation_frame_info_xy_translation,
	_animation_frame_info_xy_translation_yaw_rotation,
	_animation_frame_info_xyz_translation_yaw_rotation,
	NUMBER_OF_ANIMATION_FRAME_INFO_TYPES
};

enum e_acceleration_impulses
{
	_accel_impulse_front_back = 0,
	_accel_impulse_left_right,
	_accel_impulse_up_down,
	k_total_acceleration_impulses
};

enum
{
	_animation_damage_direction_front = 0,
	_animation_damage_direction_left,
	_animation_damage_direction_right,
	_animation_damage_direction_back,
	NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS
};

enum
{
	_animation_damage_type_soft_ping = 0,
	_animation_damage_type_hard_ping,
	_animation_damage_type_soft_kill,
	_animation_damage_type_hard_kill,
	NUMBER_OF_ANIMATION_DAMAGE_TYPES
};

#endif // __ANIMATION_CONSTANTS_H__
