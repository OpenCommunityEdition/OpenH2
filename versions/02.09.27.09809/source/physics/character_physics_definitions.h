#ifndef __CHARACTER_PHYSICS_DEFINITIONS_H__
#define __CHARACTER_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class hkShape;
#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_character_physics_dead_size = 0,
	k_character_physics_sentinel_size = 0
};
#endif

/* ---------- types */

struct s_character_physics_ground_definition
{
	real maximum_slope_angle;
	real downhill_falloff_angle;
	real downhill_cutoff_angle;
	real uphill_falloff_angle;
	real uphill_cutoff_angle;
	real downhill_velocity_scale;
	real uphill_velocity_scale;
	real runtime_minimum_normal_k;
	real runtime_downhill_k0;
	real runtime_downhill_k1;
	real runtime_uphill_k0;
	real runtime_uphill_k1;
};

struct s_character_physics_flying_definition
{
	real flying_bank_amount;
	real flying_bank_apply_time;
	real flying_bank_decay_time;
	real flying_pitch_amount;
	real flying_velocity;
	real flying_sidestep_velocity;
	real flying_acceleration;
	real flying_deceleration;
	real flying_angular_velocity;
	real flying_angular_acceleration;
	real flying_crouch_velocity_modifier;
};

struct s_character_physics_definition
{
	enum e_flag
	{
		_centered_at_origin_bit = 0,
		_shape_spherical_bit,
		_use_player_physics_bit,
		_climb_any_surface_bit,
		_flying_bit,
		_not_physical_bit,
		_always_dead_character_collision_group_bit,
		k_flag_count
	};

	enum e_shape_type
	{
		_shape_type_standing = 0,
		_shape_type_crouching,
		k_shape_type_count
	};

	enum
	{
		_dead_size_first = 0,
		_dead_size_last = 2,
		k_dead_size_count
	};

	c_flags_no_init<e_flag, unsigned long, k_flag_count> flags;
	real collision_height_standing;
	real collision_height_crouching;
	real collision_radius;
	real collision_mass;
	string_id collision_global_material_name;
	string_id dead_collision_global_material_name;
	c_global_material_type collision_global_material_type;
	c_global_material_type dead_collision_global_material_type;
	tag_block dead_spheres;
	tag_block pills;
	tag_block spheres;
	s_character_physics_ground_definition ground;
	s_character_physics_flying_definition flying;
};

/* ---------- prototypes */

void character_physics_definition_fixup(s_character_physics_definition *character_physics_definition);
hkShape const *character_physics_definition_get_shape(s_character_physics_definition const *character_physics_definition, s_character_physics_definition::e_shape_type type);

#ifdef TAG_BUILD
bool character_physics_ground_definition_postprocess(long tag_index, s_character_physics_ground_definition *ground_definition, bool for_editing);
bool character_physics_definition_postprocess(long tag_index, s_character_physics_definition *character_physics_definition, bool for_editing);

/* ---------- globals */

extern tag_struct_definition character_physics_struct;
extern tag_block_definition pills_block;
#endif

#endif // __CHARACTER_PHYSICS_DEFINITIONS_H__
