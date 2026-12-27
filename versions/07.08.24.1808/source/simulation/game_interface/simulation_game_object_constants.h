#ifndef __SIMULATION_GAME_OBJECT_CONSTANTS_H__
#define __SIMULATION_GAME_OBJECT_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The update masks of all objects start with these. */
enum
{
	_simulation_object_update_dead_bit = 0,
	_simulation_object_update_position_bit,
	_simulation_object_update_forward_and_up_bit,
	_simulation_object_update_scale_bit,
	_simulation_object_update_translational_velocity_bit,
	_simulation_object_update_angular_velocity_bit,
	_simulation_object_update_body_vitality_bit,
	_simulation_object_update_shield_vitality_bit,
	_simulation_object_update_region_state_bit,
	_simulation_object_update_constraints_bit,
	k_simulation_object_update_flag_count
};

enum
{
	_simulation_unit_update_control_bit = k_simulation_object_update_flag_count,
	_simulation_unit_update_parent_vehicle_bit,
	_simulation_unit_update_desired_aiming_vector_bit,
	_simulation_unit_update_desired_weapon_bit,
	_simulation_unit_update_first_weapon_type_bit,
	_simulation_unit_update_last_weapon_type_bit = 17,
	_simulation_unit_update_first_weapon_state_bit,
	_simulation_unit_update_last_weapon_state_bit = 21,
	_simulation_unit_update_grenade_counts_bit,
	_simulation_unit_update_active_camouflage_bit,
	k_simulation_unit_update_flag_count
};

enum
{
	_simulation_item_update_at_rest_bit = k_simulation_object_update_flag_count,
	k_simulation_item_update_flag_count
};

enum
{
	_simulation_weapon_update_multiplayer_state_bit = k_simulation_item_update_flag_count,
	_simulation_weapon_update_multiplayer_weapon_identifier_bit,
	_simulation_weapon_update_ammo_bit,
	k_simulation_weapon_update_flag_count
};

enum
{
	k_simulation_generic_update_flag_count = k_simulation_object_update_flag_count
};

enum
{
	k_simulation_vehicle_update_flag_count = k_simulation_object_update_flag_count
};

enum
{
	k_simulation_turret_update_flag_count = k_simulation_object_update_flag_count
};

enum
{
	_simulation_projectile_update_at_rest_bit = k_simulation_object_update_flag_count,
	k_simulation_projectile_update_flag_count
};

enum
{
	_simulation_device_update_position_bit = k_simulation_object_update_flag_count,
	_simulation_device_update_position_group_position_bit,
	k_simulation_device_update_flag_count
};

#endif // __SIMULATION_GAME_OBJECT_CONSTANTS_H__
