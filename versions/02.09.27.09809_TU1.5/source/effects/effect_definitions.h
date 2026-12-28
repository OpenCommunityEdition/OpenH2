#ifndef __EFFECT_DEFINITIONS_H__
#define __EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_EFFECT_LOCATIONS = 32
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
	_effect_part_type_scale_bit = NUMBER_OF_EFFECT_VELOCITY_SCALEABLE_VALUES,
	NUMBER_OF_EFFECT_PART_SCALEABLE_VALUES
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

enum e_effect_part_flags
{
	_effect_part_definition_world_down_bit = 0,
	_effect_part_definition_offset_sphere_bit,
	_effect_part_definition_never_attached_bit,
	_effect_part_definition_disabled_for_debugging_bit,
	_effect_part_definition_draw_regardless_of_distance_bit,
	k_effect_part_definition_flags_count
};

enum e_effect_definition_flags
{
	_effect_deleted_when_inactive_bit = 0,
	_effect_instant_bit,
	_effect_must_be_deterministic_bit,
	_effect_samples_lightmap_bit,
	_effect_samples_diffuse_texture_bit,
	_effect_has_attached_liquids_bit,
	k_effect_definition_flags_count
};

/* ---------- macros */

#define effect_definition_get(index) ((struct effect_definition *)tag_get(EFFECT_DEFINITION_TAG, index))

/* ---------- types */

struct effect_location_definition
{
	string_id marker_name;
};

struct effect_part_definition
{
	short environment;
	short disposition;
	short location_index;
	c_flags_no_init<e_effect_part_flags, word, k_effect_part_definition_flags_count> flags;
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

struct effect_acceleration_definition
{
	short environment;
	short disposition;
	short location_index;
	word pad;
	real acceleration;
	real inner_cone_angle;
	real outer_cone_angle;
};

struct effect_event_definition
{
	unsigned long flags;
	real skip_fraction;
	real delay_lower_bound;
	real delay_upper_bound;
	real duration_lower_bound;
	real duration_upper_bound;
	/* effect_part_definition */
	tag_block parts;
	/* c_beam_definition */
	tag_block beams;
	/* effect_acceleration_definition */
	tag_block accelerations;
	/* c_particle_system_definition */
	tag_block particle_systems;
};

struct effect_definition
{
	c_flags_no_init<e_effect_definition_flags, unsigned long, k_effect_definition_flags_count> flags;
	short loop_start_index;
	/* A bit for each location, the first 16 here and the others in local_locations1. */
	short local_locations0;
	real runtime_danger_radius;
	/* effect_location_definition */
	tag_block locations;
	/* effect_event_definition */
	tag_block events;
	tag_reference looping_sound;
	short looping_sound_location_index;
	short local_locations1;
	real always_play_distance;
	real never_play_distance;
};

#ifdef OPENH2_NATIVE
/* port: validate the location table once when loading the map. */
bool effect_locations_valid(effect_definition const *definition, long size);
#endif

#endif // __EFFECT_DEFINITIONS_H__
