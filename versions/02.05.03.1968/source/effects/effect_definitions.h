#ifndef __EFFECT_DEFINITIONS_H__
#define __EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_EFFECT_PARTICLES_PER_EVENT = 32,
	MAXIMUM_EFFECT_PARTS_PER_EVENT = 32,
	MAXIMUM_EFFECT_LOCATIONS = 32,
	MAXIMUM_EFFECT_EVENTS = 32
};

enum
{
	_effect_velocity_bit = 0,
	_effect_velocity_delta_bit,
	_effect_velocity_cone_bit,
	_effect_angular_velocity_bit,
	_effect_angular_velocity_delta_bit,
	NUMBER_OF_EFFECT_VELOCITY_SCALEABLE_VALUES
};

enum
{
	_effect_deleted_when_inactive_bit = 0,
	NUMBER_OF_EFFECT_DEFINITION_USER_FLAGS,
	_effect_must_be_deterministic_bit = NUMBER_OF_EFFECT_DEFINITION_USER_FLAGS,
	NUMBER_OF_EFFECT_DEFINITION_FLAGS
};

enum
{
	_effect_particle_count_bit = NUMBER_OF_EFFECT_VELOCITY_SCALEABLE_VALUES,
	_effect_particle_count_delta_bit,
	_effect_particle_distribution_radius_bit,
	_effect_particle_distribution_radius_delta_bit,
	_effect_particle_radius_bit,
	_effect_particle_radius_delta_bit,
	_effect_particle_tint_bit,
	NUMBER_OF_EFFECT_PARTICLES_SCALEABLE_VALUES
};

enum
{
	_effect_part_type_scale_bit = NUMBER_OF_EFFECT_VELOCITY_SCALEABLE_VALUES,
	NUMBER_OF_EFFECT_PART_SCALEABLE_VALUES
};

enum
{
	_effect_particle_attached_bit = 0,
	_effect_particle_random_orientation_bit,
	_effect_particle_tint_from_change_color_bit,
	_effect_particle_tint_interpolate_hsv_bit,
	_effect_particle_tint_do_it_the_hard_way_bit,
	NUMBER_OF_EFFECT_PARTICLE_DEFINITION_FLAGS
};

enum
{
	_effect_particle_distribution_function_start = 0,
	_effect_particle_distribution_function_end,
	_effect_particle_distribution_function_constant,
	_effect_particle_distribution_function_buildup,
	_effect_particle_distribution_function_falloff,
	_effect_particle_distribution_function_quadratic,
	NUMBER_OF_EFFECT_PARTICLE_DISTRIBUTION_FUNCTIONS
};

enum
{
	_effect_disposition_agnostic = 0,
	_effect_disposition_violent,
	_effect_disposition_nonviolent,
	NUMBER_OF_EFFECT_DISPOSITIONS
};

enum
{
	_effect_environment_anywhere = 0,
	_effect_environment_air,
	_effect_environment_water,
	_effect_environment_vacuum,
	NUMBER_OF_EFFECT_ENVIRONMENTS
};

enum
{
	_effect_camera_mode_independent = 0,
	_effect_camera_mode_first_person_only,
	_effect_camera_mode_third_person_only,
	_effect_camera_mode_both,
	NUMBER_OF_EFFECT_CAMERA_MODES
};

enum
{
	_effect_part_definition_world_down_bit = 0,
	_effect_part_definition_offset_from_walls_bit,
	_effect_part_definition_unattached_bit,
	NUMBER_OF_EFFECT_PART_DEFINITION_FLAGS
};

/* ---------- macros */

#define effect_definition_get(index) ((struct effect_definition *)tag_get(EFFECT_DEFINITION_TAG, index))

/* ---------- types */

struct effect_location_definition
{
	char unused[28];
	string_id marker_name;
};

struct effect_part_definition
{
	short environment;
	short disposition;
	short location_index;
	word flags;
	unsigned long runtime_tag_reference_base_class_tag;
	tag_reference reference;
	real velocity_lower_bound;
	real velocity_upper_bound;
	real velocity_cone_angle;
	real angular_velocity_lower_bound;
	real angular_velocity_upper_bound;
	real radius_modifier_lower_bound;
	real radius_modifier_upper_bound;
	unsigned long a_scales;
	unsigned long b_scales;
};

struct effect_particles_definition
{
	short environment;
	short disposition;
	short camera_mode;
	word pad;
	short location_index;
	word pad2;
	real_euler_angles2d direction;
	real_vector3d offset;
	real_vector3d runtime_direction;
	tag_reference particle;
	unsigned long flags;
	short distribution_function;
	short pad3;
	short count_lower_bound;
	short count_upper_bound;
	real distribution_radius_lower_bound;
	real distribution_radius_upper_bound;
	real velocity_lower_bound;
	real velocity_upper_bound;
	real velocity_cone_angle;
	real angular_velocity_lower_bound;
	real angular_velocity_upper_bound;
	real radius_lower_bound;
	real radius_upper_bound;
	real_argb_color tint_lower_bound;
	real_argb_color tint_upper_bound;
	unsigned long a_scales;
	unsigned long b_scales;
};

struct effect_event_definition
{
	unsigned long flags;
	real skip_fraction;
	real delay_lower_bound;
	real delay_upper_bound;
	real duration_lower_bound;
	real duration_upper_bound;
	tag_block parts;                              /* effect_part_definition */
	tag_block particles;                          /* effect_particles_definition */
	tag_block particle_systems;                   /* c_particle_system_definition */
};

struct effect_definition
{
	unsigned long flags;
	short loop_start_index;
	short loop_stop_index;
	real runtime_danger_radius;
	tag_block locations;                          /* effect_location_definition */
	tag_block events;                             /* effect_event_definition */
	tag_block inputs;                             /* c_particle_variable_definition */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition effect_dispositions;
extern enum_definition effect_environments;
extern enum_definition effect_camera_modes;
extern tag_block_definition effect_locations_block;
extern tag_reference_definition global_effect_reference;
#endif

#endif // __EFFECT_DEFINITIONS_H__
