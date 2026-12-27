#ifndef __AIM_ASSIST_H__
#define __AIM_ASSIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

/* s_aim_assist_targeting_result.flags */
enum e_aim_assist_targeting_result_flags
{
	_aim_assist_targeting_result_cached_bit = 0,
	_aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit,
	k_number_of_aim_assist_targeting_result_flags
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
	real secondary_autoaim_angle;
	real secondary_autoaim_distance;
	real lock_on_distance;
};

struct s_aim_assist_targeting_result
{
	long object_index;
	long model_target_index;
	long target_player_index;
	real_point3d aiming_point;
	short flags;
	real primary_autoaim_level;
	real secondary_autoaim_level;
};

struct s_aim_assist_control_result
{
	real_euler_angles2d target_angular_velocity;
	real magnetism_level;
};

/* ---------- prototypes */

bool player_aim_projectile(long player_index, s_aim_assist_targeting_result const *targeting, bool primary_weapon, real_point3d const *position, real_vector3d *direction);
void aim_assist_targeting_clear(s_aim_assist_targeting_result *targeting);
bool aim_assist_targeting_valid(s_aim_assist_targeting_result const *targeting);
void player_aim_assist(long user_index, s_aim_assist_control_result *out_aim_assist_control, s_aim_assist_targeting_result *out_aim_assist_targeting);

#endif // __AIM_ASSIST_H__
