#ifndef __UNIT_CONTROL_H__
#define __UNIT_CONTROL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum e_unit_control_flags
{
	_unit_control_crouch_modifier_bit = 0,
	_unit_control_jump_bit,
	_unit_control_integrated_light_bit,
	_unit_control_exact_facing_bit,
	_unit_control_action_bit,
	_unit_control_use_equipment_bit,
	_unit_control_melee_attack_bit,
	_unit_control_lean_left_bit,
	_unit_control_lean_right_bit,
	_unit_control_force_alert_bit,
	_unit_control_weapon_reload_bit,
	_unit_control_weapon_primary_trigger_bit,
	_unit_control_weapon_secondary_trigger_bit,
	_unit_control_throw_grenade_bit,
	_unit_control_swap_weapons_bit,
	_unit_control_cheat_jetpack_bit,
	NUMBER_OF_UNIT_CONTROL_FLAGS,
	k_unit_control_flags_count = NUMBER_OF_UNIT_CONTROL_FLAGS,

	UNIT_CONTROL_DRIVER_MASK =
		FLAG(_unit_control_crouch_modifier_bit) |
		FLAG(_unit_control_jump_bit) |
		FLAG(_unit_control_integrated_light_bit) |
		FLAG(_unit_control_exact_facing_bit) |
		FLAG(_unit_control_action_bit) |
		FLAG(_unit_control_use_equipment_bit) |
		FLAG(_unit_control_melee_attack_bit) |
		FLAG(_unit_control_lean_left_bit) |
		FLAG(_unit_control_lean_right_bit) |
		FLAG(_unit_control_force_alert_bit),

	UNIT_CONTROL_GUNNER_MASK =
		FLAG(_unit_control_weapon_reload_bit) |
		FLAG(_unit_control_weapon_primary_trigger_bit) |
		FLAG(_unit_control_weapon_secondary_trigger_bit) |
		FLAG(_unit_control_throw_grenade_bit) |
		FLAG(_unit_control_swap_weapons_bit)
};

enum e_unit_aiming_speed
{
	_unit_aiming_speed_alert = 0,
	_unit_aiming_speed_casual,
	NUMBER_OF_UNIT_AIMING_SPEEDS,
	k_unit_aiming_speeds_count = NUMBER_OF_UNIT_AIMING_SPEEDS
};

/* ---------- types */

struct unit_control_data
{
	long animation_seat;                             /* a string_id */
	short aiming_speed;
	short weapon_index;
	short grenade_index;
	short zoom_level;
	unsigned long control_flags;                     /* e_unit_control_flags */
	real_vector3d throttle;
	real primary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
};

#endif // __UNIT_CONTROL_H__
