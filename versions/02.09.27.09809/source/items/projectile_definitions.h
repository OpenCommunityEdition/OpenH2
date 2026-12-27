#ifndef __PROJECTILE_DEFINITIONS_H__
#define __PROJECTILE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_projectile_definition_flags
{
	_projectile_oriented_along_velocity_bit = 0,
	_projectile_aim_ballistic_bit,
	_projectile_detonation_max_time_if_attached_bit,
	_projectile_super_combining_explosion_bit,
	_projectile_damage_scales_based_on_distance_bit,
	_projectile_instantaneous_update_bit,
	_projectile_steering_adjusts_orientation_bit,
	_projectile_do_not_error_up_steering_bit,
	_projectile_can_track_behind_itself_bit,
	_projectile_do_robotron_steering_bit,
	_projectile_faster_when_owned_by_player_bit,
	k_projectile_definition_flags_count
};

enum e_detonation_timer_mode
{
	_detonation_timer_normal = 0,
	_detonation_timer_once_bounced,
	_detonation_timer_when_at_rest,
	_detonation_timer_once_bounced_anywhere,
	NUMBER_OF_DETONATION_TIMER_MODES
};

enum e_projectile_material_response
{
	_projectile_response_detonate = 0,
	_projectile_response_fizzle,
	_projectile_response_overpenetrate,
	_projectile_response_attach,
	_projectile_response_bounce,
	_projectile_response_bounce_dud,
	_projectile_response_fizzle_ricochet,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSES
};

enum
{
	_projectile_possible_response_only_against_units_bit = 0,
	_projectile_possible_response_never_against_units_bit,
	NUMBER_OF_PROJECTILE_POSSIBLE_RESPONSE_FLAGS
};

enum e_projectile_material_response_scale_mode
{
	_projectile_material_response_scale_effects_by_damage = 0,
	_projectile_material_response_scale_effects_by_angle,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_SCALE_MODES
};

/* ---------- macros */

#define projectile_definition_get(index) ((struct projectile_definition *)tag_get(PROJECTILE_DEFINITION_TAG, index))

/* ---------- types */

struct s_projectile_material_response_definition
{
	word flags;
	short default_response;
	tag_reference default_effect;
	string_id material_name;
	c_global_material_type material_type;
	short pad12;
	short possible_response;
	word possible_response_flags;
	real possible_response_chance_fraction;
	real possible_response_minimum_angle;
	real possible_response_maximum_angle;
	real possible_response_minimum_velocity;
	real possible_response_maximum_velocity;
	tag_reference possible_response_effect;
	short scale_effects_by;
	word pad;
	real angle_noise;
	real velocity_noise;
	tag_reference detonation_effect;
	real penetration_initial_friction;
	real penetration_maximum_distance;
	real reflection_parallel_friction;
	real reflection_perpendicular_friction;
};

struct _projectile_definition
{
	c_flags_no_init<e_projectile_definition_flags, unsigned long, k_projectile_definition_flags_count> flags;
	short detonation_timer_mode;
	short impact_noise;
	real danger_perception_radius;
	real collision_radius;
	real arming_time;
	real danger_radius;
	real detonation_minimum_time;
	real detonation_maximum_time;
	real detonation_minimum_velocity;
	real detonation_maximum_range;
	short detonation_noise;
	short super_detonation_projectile_count;
	tag_reference detonation_timer_started;
	tag_reference airborne_detonation_effect;
	tag_reference ground_detonation_effect;
	tag_reference detonation_damage;
	tag_reference attached_detonation_damage;
	tag_reference super_detonation_effect;
	tag_reference super_detonation_damage;
	tag_reference detonation_sound;
	byte damage_reporting_type;
	byte unused6d[3];
	tag_reference super_attached_detonation_damage;
	real material_effect_radius;
	tag_reference flyby_sound;
	tag_reference impact_effect;
	tag_reference impact_damage;
	real boarding_detonation_time;
	tag_reference boarding_detonation_damage;
	tag_reference boarding_attached_detonation_damage;
	real air_gravity_scale;
	real air_minimum_damage_distance;
	real air_maximum_damage_distance;
	real water_gravity_scale;
	real water_minimum_damage_distance;
	real water_maximum_damage_distance;
	real initial_velocity;
	real final_velocity;
	real guided_angular_velocity_lower_bound;
	real guided_angular_velocity_upper_bound;
	real initial_velocity_end_distance;
	real final_velocity_start_distance;
	real runtime_oo_acceleration_distance;
	real leading_fraction;
	tag_block material_responses;
};

struct projectile_definition
{
	_object_definition object;
	_projectile_definition projectile;
};

/* ---------- globals */

extern s_projectile_material_response_definition default_projectile_material_response;

#ifdef TAG_BUILD
/* ---------- tag definitions */

extern tag_reference_definition global_projectile_reference;
#endif

#endif // __PROJECTILE_DEFINITIONS_H__
