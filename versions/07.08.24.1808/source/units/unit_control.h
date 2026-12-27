#ifndef __UNIT_CONTROL_H__
#define __UNIT_CONTROL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_unit_control_flags
{
	_unit_control_crouch_modifier_bit = 0,
	_unit_control_jump_bit,
	_unit_control_vehicle_trick_bit,                 /* new in 2007, as the next; both names are made up after the vehicle flags that they set */
	_unit_control_vehicle_brake_bit,
	_unit_control_vision_mode_bit,
	_unit_control_exact_facing_bit,
	_unit_control_use_equipment_bit,
	_unit_control_melee_attack_bit,
	_unit_control_melee_lunge_bit,
	_unit_control_lean_left_bit,
	_unit_control_lean_right_bit,
	_unit_control_lunge_bit,
	_unit_control_cheat_jetpack_bit,
	_unit_control_boost_bit,
	_unit_control_turn_boost_bit,
	_unit_control_phantoms_active_bit,
	_unit_control_e_brake_bit,                       /* lowers the weapon of a biped */
	_unit_control_gaze_bit,
	_unit_control_primary_weapon_primary_trigger_bit,
	_unit_control_primary_weapon_secondary_trigger_bit,
	_unit_control_primary_weapon_predicted_primary_trigger_bit,
	_unit_control_primary_weapon_predicted_secondary_trigger_bit,
	_unit_control_primary_weapon_power_toggle_bit,
	_unit_control_secondary_weapon_primary_trigger_bit,
	_unit_control_secondary_weapon_secondary_trigger_bit,
	_unit_control_secondary_weapon_predicted_primary_trigger_bit,
	_unit_control_secondary_weapon_predicted_secondary_trigger_bit,
	_unit_control_secondary_weapon_power_toggle_bit,
	_unit_control_throw_grenade_bit,
	_unit_control_lower_weapon_bit,
	_unit_control_reload_bit,
	_unit_control_tertiary_weapon_bit,
	_unit_control_primary_weapon_empty_click_bit,
	_unit_control_secondary_weapon_empty_click_bit,
	k_unit_control_flags_count
};

enum e_unit_aiming_speed
{
	_unit_aiming_speed_alert = 0,
	_unit_aiming_speed_casual,
	k_unit_aiming_speeds_count
};

enum e_unit_weapon_set
{
	_unit_weapon_set_primary = 0,
	_unit_weapon_set_secondary,
	k_unit_weapon_set_count
};

/* ---------- structures */

struct s_unit_weapon_set
{
	short set_identifier;
	char weapon_indices[k_unit_weapon_set_count];
};

struct unit_control_data
{
	long animation_seat;                             /* a string_id */
	short aiming_speed;
	s_unit_weapon_set weapon_set;
	short grenade_index;
	short zoom_level;
	unsigned __int64 control_flags;                  /* e_unit_control_flags */
	real_vector3d throttle;
	real primary_trigger;
	real secondary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real_point3d gaze_position;
	long aim_assist_data[9];                         /* s_aim_assist_targeting_result */
};

#endif // __UNIT_CONTROL_H__
