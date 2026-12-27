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

#define PROJECTILE_DEFINITION_TAG 'proj'

enum
{
	_projectile_oriented_along_velocity_bit = 0,
	_projectile_aim_ballistic_bit,
	_projectile_detonation_max_time_if_attached_bit,
	_projectile_super_combining_explosion_bit,
	_projectile_damage_scales_based_on_distance_bit,
	_projectile_random_detonation_time_when_attached_bit,
	_projectile_minimum_unattached_detonation_time,
	NUMBER_OF_PROJECTILE_DEFINITION_FLAGS
};

enum
{
	_detonation_timer_normal = 0,
	_detonation_timer_once_bounced,
	_detonation_timer_when_at_rest,
	NUMBER_OF_DETONATION_TIMER_MODES
};

enum
{
	_projectile_function_none = 0,
	_projectile_function_range_remaining,
	_projectile_function_time_remaining,
	_projectile_function_tracer,
	NUMBER_OF_PROJECTILE_FUNCTION_MODES
};

enum
{
	_projectile_response_disappear = 0,
	_projectile_response_detonate,
	_projectile_response_reflect,
	_projectile_response_penetrate,
	_projectile_response_attach,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSES
};

enum
{
	_projectile_possible_response_only_against_units_bit = 0,
	NUMBER_OF_PROJECTILE_POSSIBLE_RESPONSE_FLAGS
};

enum
{
	_projectile_material_response_scale_effects_by_damage = 0,
	_projectile_material_response_scale_effects_by_angle,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_SCALE_MODES
};

/* ---------- macros */

#define projectile_definition_get(index) ((struct projectile_definition *)tag_get(PROJECTILE_DEFINITION_TAG, index))

/* ---------- types */

struct projectile_material_response_definition
{
	word flags;
	short default_response;
	tag_reference default_effect;
	long unused0[4];
	short possible_response;
	word possible_response_flags;
	real possible_response_skip_fraction;
	real possible_response_minimum_angle;
	real possible_response_maximum_angle;
	real possible_response_minimum_velocity;
	real possible_response_maximum_velocity;
	tag_reference possible_response_effect;
	long unused1[4];
	short scale_effects_by;
	word pad;
	real angle_noise;
	real velocity_noise;
	tag_reference detonation_effect;
	long unused2[6];
	real penetration_initial_friction;
	real penetration_maximum_distance;
	real reflection_parallel_friction;
	real reflection_perpendicular_friction;
};

struct _projectile_definition
{
	unsigned long flags;
	short detonation_timer_mode;
	short impact_noise;
	short function_modes[NUMBER_OF_INCOMING_OBJECT_FUNCTIONS];
	tag_reference super_detonation_effect;
	real danger_perception_radius;
	real collision_radius;
	real arming_time;
	real danger_radius;
	tag_reference detonation_effect;
	real detonation_minimum_time;
	real detonation_maximum_time;
	real detonation_minimum_velocity;
	real detonation_maximum_range;
	real air_gravity_scale;
	real air_minimum_damage_distance;
	real air_maximum_damage_distance;
	real water_gravity_scale;
	real water_minimum_damage_distance;
	real water_maximum_damage_distance;
	real initial_velocity;
	real final_velocity;
	real guided_angular_velocity;
	short detonation_noise;
	word unused1;
	tag_reference detonation_timer_started;
	tag_reference flyby_sound;
	tag_reference detonation_damage;
	tag_reference impact_damage;
	long unused2[3];
	tag_block material_responses;
};

struct projectile_definition
{
	_object_definition object;
	_projectile_definition projectile;
};

/* ---------- globals */

extern projectile_material_response_definition default_projectile_material_response;

#ifdef TAG_BUILD
extern tag_reference_definition global_projectile_reference;
#endif

#endif // __PROJECTILE_DEFINITIONS_H__
