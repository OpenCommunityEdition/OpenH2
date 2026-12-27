#ifndef __AIM_ASSIST_H__
#define __AIM_ASSIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

/* aim_assist_parameters.flags */
enum e_aim_assist_parameters_flags
{
	_aim_assist_parameters_turn_to_target_bit = 0,
	_aim_assist_parameters_clamp_magnetism_to_max_bit,
	k_number_of_aim_assist_parameters_flags
};

/* s_aim_assist_behavior.flags, s_aim_assist_result.flags */
enum e_aim_assist_throttle_flags
{
	_aim_assist_requires_player_input_bit = 0,
	_aim_assist_adjust_throttle_bit,
	_aim_assist_turn_to_target_bit,
	k_number_of_aim_assist_throttle_flags
};

/* ---------- types */

struct aim_assist_parameters
{
	real autoaim_angle;
	real autoaim_distance;
	real magnetism_angle;
	real magnetism_distance;
	real deviation_angle;
	unsigned long flags;
};

struct s_aim_assist_behavior
{
	real throttle_magnitude;
	real throttle_minimum_distance;
	real throttle_maximum_adjustment_angle;
	real turn_fraction;
	unsigned long flags;
};

struct s_aim_assist_result
{
	real_euler_angles2d target_angular_position;
	real_euler_angles2d target_angular_velocity;
	real_vector3d throttle;                          /* k is not used */
	real throttle_maximum_adjustment_angle;
	real turn_fraction;
	unsigned long flags;
};

/* ---------- prototypes */

long player_aim_projectile(long player_index, real_point3d const *position, real_vector3d *direction);
long player_aim_assist(long user_index, real *autoaim_level, real *magnetism_level, s_aim_assist_result *result);
long player_aim_assist_find_targeted_player(long user_index);
real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance);
real compute_attenuation(real variable, real maximum);

#endif // __AIM_ASSIST_H__
