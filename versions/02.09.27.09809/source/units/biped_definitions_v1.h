#ifndef __BIPED_DEFINITIONS_V1_H__
#define __BIPED_DEFINITIONS_V1_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum e_biped_definition_flags_v1
{
	_biped_v1_turns_without_animating_bit = 0,
	_biped_v1_uses_player_physics_bit,
	_biped_v1_flying_bit,
	_biped_v1_pill_centered_at_origin_bit,
	_biped_v1_spherical_bit,
	_biped_v1_passes_through_bipeds_bit,
	_biped_v1_climbs_anything_bit,
	_biped_v1_immune_to_falling_damage_bit,
	_biped_v1_rotate_while_airborne_bit,
	_biped_v1_uses_limp_body_physics_bit,
	_biped_v1_has_no_dying_airborne_bit,
	_biped_v1_random_speed_increase_bit,
	_biped_v1_uses_old_player_physics_bit,
	k_biped_definition_flags_v1_count
};

enum e_biped_function_mode_v1
{
	_biped_function_none = 0,
	_biped_function_flying_speed,
	k_biped_function_mode_v1_count
};

enum
{
	k_biped_function_v1_count = 4
};

/* ---------- types */

struct biped_contact_point_v1
{
	unsigned long pad[8];
	c_old_string_id marker_name;
};

struct _biped_definition_v1
{
	real moving_turning_speed;
	unsigned long flags;
	real stationary_turning_threshold;
	unsigned long pad0[4];
	short function_modes[k_biped_function_v1_count];
	tag_reference unused_damage_effect;
	real bank_angle;
	real bank_apply_time;
	real bank_decay_time;
	real pitch_ratio;
	real maximum_velocity;
	real maximum_sidestep_velocity;
	real acceleration;
	real deceleration;
	real angular_velocity_maximum;
	real angular_acceleration_maximum;
	real crouch_velocity_modifier;
	unsigned long pad1[2];
	real maximum_slope_angle;
	real downhill_falloff_angle;
	real downhill_cutoff_angle;
	real downhill_velocity_scale;
	real uphill_falloff_angle;
	real uphill_cutoff_angle;
	real uphill_velocity_scale;
	unsigned long pad2[6];
	tag_reference material_effects;
	unsigned long pad3[6];
	real jump_velocity;
	unsigned long pad4[7];
	real maximum_soft_landing_time;
	real maximum_hard_landing_time;
	real minimum_soft_landing_velocity;
	real minimum_hard_landing_velocity;
	real maximum_hard_landing_velocity;
	real death_hard_landing_velocity;
	unsigned long pad5[5];
	real standing_camera_height;
	real crouching_camera_height;
	real crouch_transition_time;
	real fp_camera_interpolation_start_angle;
	real fp_camera_interpolation_end_angle;
	real fp_camera_forward_move_amount;
	real fp_camera_side_move_amount;
	real fp_camera_vertical_move_amount;
	real fp_camera_exclusion_distance;
	real collision_height_standing;
	real collision_height_crouching;
	real collision_radius;
	real collision_mass;
	string_id collision_global_material_name;
	short collision_global_material_type;
	short dead_collision_global_material_type;
	string_id dead_collision_global_material_name;
	unsigned long pad6[6];
	real autoaim_width;
	unsigned long pad7[35];
	tag_block contact_points;                     /* biped_contact_point_v1 */
	tag_block pills;
};

struct biped_definition_v1
{
	_object_definition object;
	_unit_definition unit;
	_biped_definition_v1 biped;
};

/* ---------- prototypes */

bool convert_biped_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern tag_field biped_definition_tags_v1[];

#endif // TAG_BUILD

#endif // __BIPED_DEFINITIONS_V1_H__
