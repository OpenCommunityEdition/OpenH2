#ifndef __REPLICATION_ENCODING_H__
#define __REPLICATION_ENCODING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "units/unit_control.h"

/* ---------- constants */

enum e_player_motion_flags
{
	_player_motion_crouch_bit = 0,
	_player_motion_jump_bit,
	_player_motion_boost_bit,
	_player_motion_e_brake_bit,
	k_player_motion_flag_count
};

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

struct s_player_predicted_aim_assist
{
	real primary_autoaim_level;
	real secondary_autoaim_level;
	long entity_index;
	long model_target_index;
};

struct s_player_motion
{
	real_euler_angles2d desired_facing_angles;
	real_vector2d throttle;
	word motion_flags;
	s_unit_weapon_set weapon_set;
	short zoom_level;
	bool predicted_weapon_fire[2][2];
	bool predicted_aim_assist_valid;
	s_player_predicted_aim_assist predicted_aim_assist;
	bool weapon_fire_empty[2];
	bool player_velocity_exceeds_motion_sensor_threshold;
};

struct s_player_prediction
{
	long predicted_entity_index;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;
};

/* ---------- prototypes */

long player_motion_minimum_required_bits();
void player_motion_encode(c_bitstream *packet, s_player_motion const *motion);
bool player_motion_decode(c_bitstream *packet, s_player_motion *motion);
bool player_motion_compare(s_player_motion const *motion1, s_player_motion *motion2);
bool player_motion_valid(s_player_motion const *motion);
long player_prediction_minimum_required_bits();
void player_prediction_encode(c_bitstream *packet, s_player_prediction const *prediction);
bool player_prediction_decode(c_bitstream *packet, s_player_prediction *prediction);
bool player_prediction_valid(s_player_prediction const *prediction);
long predicted_aim_assist_minimum_required_bits();
void predicted_aim_assist_encode(c_bitstream *packet, s_player_predicted_aim_assist const *aim_assist);
bool predicted_aim_assist_decode(c_bitstream *packet, s_player_predicted_aim_assist *aim_assist);

#endif // __REPLICATION_ENCODING_H__
