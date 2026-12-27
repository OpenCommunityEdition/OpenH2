#ifndef __OLD_PARTICLE_SYSTEM_DEFINITIONS_H__
#define __OLD_PARTICLE_SYSTEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_PHYSICS_CONSTANTS = 16,
	MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPES = 4,
	MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_STATES = 8,
	MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_PARTICLE_STATES = 8
};

enum
{
	_particle_system_type_create_default = 0,
	_particle_system_type_create_explosion,
	_particle_system_type_create_jet,
	NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_CREATION_PHYSICS
};

enum
{
	_particle_system_type_update_default = 0,
	NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_UPDATE_PHYSICS
};

enum
{
	_particle_system_update_default = 0,
	_particle_system_update_explosion,
	NUMBER_OF_PARTICLE_SYSTEM_UPDATE_PHYSICS
};

/* old_particle_system_type.physics_flags, particle_system_definition.system_physics_flags */
enum
{
	NUMBER_OF_OLD_PARTICLE_SYSTEM_PHYSICS_FLAGS = 0
};

/* old_particle_system_type.flags */
enum
{
	_particle_system_type_type_states_loop_bit = 0,
	_particle_system_type_type_states_loop_forward_backward_bit,
	_particle_system_type_particle_states_loop_bit,
	_particle_system_type_particle_states_loop_forward_backward_bit,
	_particle_system_type_dies_in_water_bit,
	_particle_system_type_dies_in_air_bit,
	_particle_system_type_dies_on_ground_bit,
	_particle_system_type_rotational_sprites_animate_sideways_bit,
	_particle_system_type_disabled_bit,
	_particle_system_type_tint_by_effect_color_bit,
	_particle_system_type_initial_count_scales_bit,
	_particle_system_type_minimum_count_scales_bit,
	_particle_system_type_creation_rate_scales_bit,
	_particle_system_type_scale_scales_bit,
	_particle_system_type_animation_rate_scales_bit,
	_particle_system_type_rotation_rate_scales_bit,
	NUMBER_OF_PARTICLE_SYSTEM_TYPE_USER_FLAGS,
	_particle_system_type_nodraw_first_person_bit = NUMBER_OF_PARTICLE_SYSTEM_TYPE_USER_FLAGS,
	_particle_system_type_nodraw_third_person_bit,
	NUMBER_OF_PARTICLE_SYSTEM_TYPE_FLAGS
};

enum
{
	_particle_system_complex_sprite_render_mode_simple = 0,
	_particle_system_complex_sprite_render_mode_rotational,
	NUMBER_OF_PARTICLE_SYSTEM_COMPLEX_SPRITE_RENDER_MODES
};

enum
{
	_explosion_type_definition_physics_constant_xy_spread = 0,
	_explosion_type_definition_physics_constant_z_spread,
	_explosion_type_definition_physics_constant_intensity,
	NUMBER_OF_EXPLOSION_TYPE_PHYSICS_CONSTANTS
};

enum
{
	_jet_type_definition_physics_constant_velocity = 0,
	_jet_type_definition_physics_constant_spread_fraction,
	_jet_type_definition_physics_constant_rotates_up,
	NUMBER_OF_JET_TYPE_PHYSICS_CONSTANTS
};

/* ---------- macros */

#define particle_system_definition_get(index) ((particle_system_definition *)tag_get(PARTICLE_SYSTEM_DEFINITION_TAG, index))

/* ---------- types */

/* The particle systems of Halo 1, before c_particle_system_definition. */
struct old_particle_system_type_particle_state_interpolated_randomized_variables
{
	real scale;
	real animation_rate;
	real rotation_rate;
	real_argb_color color;
};

struct old_particle_system_type_particle_state_interpolated_variables
{
	real radius;
};

struct old_particle_system_type_state_interpolated_variables
{
	old_particle_system_type_particle_state_interpolated_randomized_variables particle_state_randomized_multipliers;
	old_particle_system_type_particle_state_interpolated_variables particle_state_multipliers;
	real minimum_particle_count;
	real particle_creation_rate;
};

struct old_particle_system_type_particle_state
{
	char name[32];
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_time_lower_bound;
	real transition_time_upper_bound;
	tag_reference bitmaps;
	short sequence_index;
	word pad;
	long unused0[1];
	real scale_lower_bound;
	real scale_upper_bound;
	real animation_rate_lower_bound;
	real animation_rate_upper_bound;
	real rotation_rate_lower_bound;
	real rotation_rate_upper_bound;
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	old_particle_system_type_particle_state_interpolated_variables variables;
	tag_reference point_physics;
	long unused1[9];
	shader_effect shader;
	tag_block physics_constants;
};

struct old_particle_system_type_state
{
	char name[32];
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_time_lower_bound;
	real transition_time_upper_bound;
	unsigned long flags;
	old_particle_system_type_state_interpolated_variables variables;
	long unused[21];
	short particle_creation_physics;
	short particle_update_physics;
	tag_block physics_constants;
};

struct old_particle_system_type
{
	char name[32];
	unsigned long flags;
	short initial_particle_count;
	word pad;
	short complex_sprite_render_mode;
	short sprite_render_mode;
	old_particle_system_type_particle_state_interpolated_variables variables;
	long unused[9];
	short initial_particle_creation_physics;
	word pad2;
	unsigned long physics_flags;
	tag_block physics_constants;
	tag_block type_states;
	tag_block particle_states;
};

struct particle_system_definition
{
	unsigned long flags;
	long unused[13];
	tag_reference system_update_point_physics;
	short system_update_physics;
	word pad;
	unsigned long system_physics_flags;
	tag_block physics_constants;
	tag_block types;
};

#endif // __OLD_PARTICLE_SYSTEM_DEFINITIONS_H__
