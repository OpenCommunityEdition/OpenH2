#ifndef __VEHICLE_DEFINITIONS_H__
#define __VEHICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "objects/objects.h"
#include "physics/physics_variables.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- constants */

/* _vehicle_definition.flags */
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
	k_vehicle_type_count,

	_vehicle_mask_flying = FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter)
};

/* _vehicle_definition.control */
enum
{
	_vehicle_control_classic = 0,
	_vehicle_control_direct_turn,
	_vehicle_control_tank,
	k_vehicle_control_count
};

/* _vehicle_definition.vehicle_size */
enum
{
	_vehicle_size_small = 0,
	_vehicle_size_large,
	k_vehicle_size_count
};

/* _vehicle_definition.function_modes */
enum
{
	_vehicle_function_none = 0,
	_vehicle_function_speed_absolute,
	_vehicle_function_speed_forward,
	_vehicle_function_speed_backward,
	_vehicle_function_slide_absolute,
	_vehicle_function_slide_left,
	_vehicle_function_slide_right,
	_vehicle_function_speed_slide_maximum,
	_vehicle_function_turn_absolute,
	_vehicle_function_turn_left,
	_vehicle_function_turn_right,
	_vehicle_function_crouch,
	_vehicle_function_jump,
	_vehicle_function_unused,
	_vehicle_function_velocity_air,
	_vehicle_function_velocity_water,
	_vehicle_function_velocity_ground,
	_vehicle_function_velocity_forward,
	_vehicle_function_velocity_left,
	_vehicle_function_velocity_up,
	_vehicle_function_left_tread_position,
	_vehicle_function_right_tread_position,
	_vehicle_function_left_tread_velocity,
	_vehicle_function_right_tread_velocity,
	_vehicle_function_front_left_tire_position,
	_vehicle_function_front_right_tire_position,
	_vehicle_function_back_left_tire_position,
	_vehicle_function_back_right_tire_position,
	_vehicle_function_front_left_tire_velocity,
	_vehicle_function_front_right_tire_velocity,
	_vehicle_function_back_left_tire_velocity,
	_vehicle_function_back_right_tire_velocity,
	_vehicle_function_wingtip_contrail,
	_vehicle_function_hover,
	_vehicle_function_thrust,
	_vehicle_function_engine_hack,
	_vehicle_function_wingtip_contrail_new,
	NUMBER_OF_VEHICLE_FUNCTION_MODES
};

/* ---------- types */

/* What follows the unit in the definition of a vehicle. */
struct _vehicle_definition
{
	unsigned long flags;
	short type;                                      /* e_vehicle_type */
	short control;
	physics_variable_speed speed;
	physics_variable_position turn;                  /* degrees */
	real wheel_circumference;
	real turn_rate;                                  /* degrees per second */
	real blur_speed;
	short function_modes[NUMBER_OF_INCOMING_OBJECT_FUNCTIONS];
	real turn_scale;
	real speed_turn_penalty_power;
	real speed_turn_penalty;
	physics_variable_speed slide;
	real flipping_angular_velocity_min;
	real flipping_angular_velocity_max;
	short vehicle_size;
	short pad1;
	real unknown5C;
	real ai_acceleration_scale;
	real ai_turning_radius;
	real ai_inner_turning_radius;
	real ai_ideal_turning_radius;
	real fixed_gun_yaw;
	real fixed_gun_pitch;
	real ai_decel_distance;
	real ai_max_steering_trigger_angle;              /* degrees */
	real ai_oversteer_scale;
	real ai_min_throttle_scale_goal;
	real ai_min_throttle_scale_turn;
	real ai_min_throttle_scale_direction;
	real ai_sideslip_distance;
	real ai_destination_radius;
	real ai_avoidance_distance;
	real ai_pathfinding_radius;
	real ai_charge_repeat_time;
	real ai_strafing_stop_range;
	real ai_oversteer_angle_lower_bound;
	real ai_oversteer_angle_upper_bound;
	real ai_steering_max_angle;
	real ai_max_throttle;
	real ai_movement_max_time;
	real ai_aim_deviation_yaw;
	tag_reference suspension_sound;
	tag_reference crash_sound;
	tag_reference material_effects;
	tag_reference effect;
};

struct vehicle_definition
{
	_object_definition object;
	_unit_definition unit;
	_vehicle_definition vehicle;
};

/* ---------- macros */

#define vehicle_definition_get(index) ((struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, index))

#endif // __VEHICLE_DEFINITIONS_H__
