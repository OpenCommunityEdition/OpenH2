#ifndef __BIPED_DEFINITIONS_H__
#define __BIPED_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- constants */

enum e_biped_definition_flags
{
	_biped_turns_without_animating_bit = 0,
	_biped_passes_through_bipeds_bit,
	_biped_immune_to_falling_damage_bit,
	_biped_rotate_while_airborne_bit,
	_biped_uses_limp_body_physics_bit,
	_biped_unused_bit,
	_biped_random_speed_increase_bit,
	_biped_unused2_bit,
	_biped_spawn_children_on_destroy_bit,
	_biped_stunned_by_emp_damage_bit,
	_biped_dead_physics_when_stunned_bit,
	_biped_always_ragdoll_when_dead_bit,
	k_biped_definition_flags_count
};

/* _biped_definition.lock_on_flags */
enum
{
	_biped_lock_on_human_bit = 0,
	_biped_lock_on_plasma_bit,
	_biped_lock_on_plasma_always_bit
};

/* ---------- types */

struct biped_contact_point
{
	string_id marker_name;
};

struct _biped_definition
{
	real moving_turning_speed;
	c_flags_no_init<e_biped_definition_flags, unsigned long, k_biped_definition_flags_count> flags;
	real stationary_turning_threshold;
	real jump_velocity;
	real maximum_soft_landing_time;
	real maximum_hard_landing_time;
	real minimum_soft_landing_velocity;
	real minimum_hard_landing_velocity;
	real maximum_hard_landing_velocity;
	real death_hard_landing_velocity;
	real stun_duration;
	real standing_camera_height;
	real crouching_camera_height;
	real crouch_transition_time;
	real fp_camera_interpolation_start_angle;
	real fp_camera_interpolation_end_angle;
	real fp_camera_forward_move_amount;
	real fp_camera_side_move_amount;
	real fp_camera_vertical_move_amount;
	real fp_camera_exclusion_distance;
	real autoaim_width;
	unsigned long lock_on_flags;
	real lock_on_distance;
	short runtime_physics_control_node_index;
	short unused;
	real runtime_cosine_stationary_turning_threshold;
	real runtime_crouch_transition_velocity;
	short runtime_pelvis_node_index;
	short runtime_head_node_index;
	real head_shot_death_acceleration_scale;
	tag_reference area_damage_effect;
	s_character_physics_definition physics;
	tag_block contact_points;                     /* biped_contact_point */
	tag_reference reanimation_character;
	tag_reference death_spawn_character;
	short death_spawn_count;
	word death_spawn_pad;
};

struct biped_definition
{
	_object_definition object;
	_unit_definition unit;
	_biped_definition biped;
};

/* ---------- macros */

#define biped_definition_get(index) ((struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, index))

/* ---------- prototypes */

void biped_definitions_fixup(long biped_definition_index);

#endif // __BIPED_DEFINITIONS_H__
