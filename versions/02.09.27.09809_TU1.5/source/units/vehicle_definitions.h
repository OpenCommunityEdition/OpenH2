#ifndef __VEHICLE_DEFINITIONS_H__
#define __VEHICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "memory/static_arrays.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/physics_variables.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define VEHICLE_COLLECTION_DEFINITION_TAG 'vehc'

enum e_vehicle_definition_flags
{
	_vehicle_speed_wakes_physics_bit = 0,
	_vehicle_turn_wakes_physics_bit,
	_vehicle_driver_power_wakes_physics_bit,
	_vehicle_gunner_power_wakes_physics_bit,
	_vehicle_control_opposite_speed_sets_brake_bit,
	_vehicle_slide_wakes_physics_bit,
	_vehicle_kills_riders_at_terminal_velocity_bit,
	_vehicle_causes_collision_damage_bit,
	_vehicle_ai_weapon_cannot_rotate_bit,
	_vehicle_ai_does_not_require_driver_bit,
	_vehicle_ai_unused_bit,
	_vehicle_ai_driver_enable_bit,
	_vehicle_ai_driver_flying_bit,
	_vehicle_ai_driver_can_sidestep_bit,
	_vehicle_ai_driver_hovering_bit,
	_vehicle_steers_directly_bit,
	_vehicle_unused_bit,
	_vehicle_has_e_brake_bit,
	_vehicle_noncombat_bit,
	_vehicle_frictionless_with_driver_bit,
	_vehicle_can_trigger_automatic_opening_doors_bit,
	_vehicle_autoaim_when_teamless_bit,
	k_vehicle_definition_flags_count
};

enum e_vehicle_type
{
	_vehicle_type_human_tank = 0,
	_vehicle_type_human_jeep,
	_vehicle_type_human_boat,
	_vehicle_type_human_plane,
	_vehicle_type_alien_scout,
	_vehicle_type_alien_fighter,
	_vehicle_type_turret,
	k_vehicle_type_count
};

/* _vehicle_definition.control */
enum
{
	_vehicle_control_classic = 0,
	_vehicle_control_unused,
	_vehicle_control_tank,
	k_vehicle_control_count
};

/* _vehicle_definition.specific_type */
enum
{
	_vehicle_specific_type_none = 0,
	_vehicle_specific_type_ghost,
	_vehicle_specific_type_wraith,
	_vehicle_specific_type_spectre,
	_vehicle_specific_type_sentinel_enforcer,
	k_vehicle_specific_type_count
};

/* _vehicle_definition.vehicle_size */
enum
{
	_vehicle_size_small = 0,
	_vehicle_size_large,
	k_vehicle_size_count
};

/* _vehicle_datum.gear */
enum e_vehicle_gear
{
	_vehicle_gear_none = -2,
	_vehicle_gear_parking,
	_vehicle_gear_reverse,
	_vehicle_gear_1st
};

/* ---------- types */

/* Bungie's spelling. */
struct s_toruqe_curve
{
	real min_torque;
	real max_torque;
	real peak_torque_scale;
	real past_peak_torque_exponent;
	real torque_at_max_angular_velocity;
	real torque_at_2x_max_angular_velocity;
};

struct s_vehicle_gear_definition
{
	s_toruqe_curve loaded;
	s_toruqe_curve cruising;
	real minimum_time_above_threshold_to_upshift;
	real up_shift_engine_scale;
	real gear_ratio;
	real minimum_time_below_threshold_to_downshift;
	real down_shift_engine_scale;
};

/* What follows the unit in the definition of a vehicle. */
struct _vehicle_definition
{
	c_flags_no_init<e_vehicle_definition_flags, unsigned long, k_vehicle_definition_flags_count> flags;
	short type;                                      /* e_vehicle_type */
	short control;
	physics_variable_speed speed;
	physics_variable_position turn;                  /* degrees */
	real wheel_circumference;
	real turn_rate;                                  /* degrees per second */
	real blur_speed;
	short specific_type;
	short training_type;
	string_id flip_message;
	real turn_scale;
	real speed_turn_penalty_power;
	real speed_turn_penalty;
	physics_variable_speed slide;
	real flipping_angular_velocity_min;
	real flipping_angular_velocity_max;
	short vehicle_size;
	word pad;
	real fixed_gun_yaw;
	real fixed_gun_pitch;
	real overdampen_cusp_angle;                      /* degrees */
	real overdampen_exponent;
	real crouch_transition_time;
	real runtime_crouch_transition_velocity;
	real engine_moment;
	real engine_max_angular_velocity;
	tag_block gears;                                 /* s_vehicle_gear_definition */
	real flying_torque_scale;
	real seat_entrance_acceleration_scale;
	real seat_exit_acceleration_scale;
	real air_friction_deceleration_scale;
	real thrust_scale;
	tag_reference suspension_sound;
	tag_reference crash_sound;
	tag_reference material_effects;
	tag_reference special_effect;
	tag_reference effect;
	s_havok_vehicle_physics_definition physics;
};

struct vehicle_definition
{
	_object_definition object;
	_unit_definition unit;
	_vehicle_definition vehicle;
};

struct vehicle_permutation_definition
{
	real weight;
	tag_reference vehicle;
	string_id variant_name;
};

struct vehicle_collection_definition
{
	tag_block permutations;                          /* vehicle_permutation_definition */
	short spawn_time;
	short pad;
};

/* ---------- macros */

#define vehicle_definition_get(index) ((struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, index))

/* ---------- prototypes */

void vehicle_definition_fixup(long vehicle_definition_index);

#endif // __VEHICLE_DEFINITIONS_H__
