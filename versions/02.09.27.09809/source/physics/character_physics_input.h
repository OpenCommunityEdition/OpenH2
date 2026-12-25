#ifndef __CHARACTER_PHYSICS_INPUT_H__
#define __CHARACTER_PHYSICS_INPUT_H__
#pragma once

/* ---------- headers */

#include "physics/character_physics.h"

/* ---------- forward declarations */

class c_animation_manager;
class hkShape;

/* ---------- types */

struct s_character_physics_update_input_datum
{
	enum e_flag
	{
		_connected_to_physics_bit = 0,
		_at_rest_bit,
		_airborne_bit,
		_slipping_bit,
		_stunned_bit,
		_urgent_transition_to_idle_state_bit,
		_physically_controlled_rotation_bit,
		k_flag_count
	};

	struct s_flying
	{
		real bank;
	};

	struct s_sentinel
	{
		real_point3d position;
		real_point3d animation_position;
		real_vector3d desired_velocity;
		c_animation_id animation_id;
	};

	struct s_ground
	{
		long last_support_havok_component_index;
		real_matrix4x3 last_support_havok_component_matrix;
		real_vector3d ground_plane;
		real stun_fraction;
		real_vector3d movement_forward;
		bool effected_by_phantom_this_tick;
	};

	struct s_dead
	{
		real_vector3d resting_surface_normal;
		bool update_size;
		bool in_relaxation_state;
	};

	struct s_melee
	{
		bool has_target;
		real_point3d target_position;
		real_vector3d target_velocity;
		real target_distance;
	};

	c_character_physics_component::e_mode mode;
	bool sub_initialized;
	s_character_physics_definition const *character_physics_definition;
	long localized_physics_object_index;
	long localized_physics_in_use_object_index;
	unsigned long flags;
	long havok_component_index;
	c_animation_manager const *animation_manager;
	real movement_scale;
	e_havok_group havok_group;
	s_flying flying;
	s_sentinel sentinel;
	s_ground ground;
	s_dead dead;
	s_melee melee;
	real_vector3d throttle;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d desired_facing_vector;
	real_vector3d aiming;
	real_vector3d velocity;
	real gravity;
	real boost_power;
	real_vector3d desired_movement_speed;
	real acceleration_maximum;
	real airborne_acceleration_maximum;
	hkShape const *shape_switch_request;
};

struct s_character_physics_update_output_datum
{
	enum e_animation_state
	{
		_state_none = 0,
		_state_idle,
		_state_move_right,
		_state_move_left,
		_state_move_front,
		_state_move_back,
		_state_stunned_move_right,
		_state_stunned_move_left,
		_state_stunned_move_front,
		_state_stunned_move_back,
		_state_climb_up,
		_state_climb_down,
		k_state_count
	};

	enum e_flag
	{
		_slipping_bit = 0,
		_can_swap_shape_bit,
		_mode_failed_bit,
		_in_physics_local_space_bit,
		k_flag_count
	};

	struct s_sentinel
	{
		bool is_origin_translated_flag;
		real_point3d translated_origin;
	};

	struct s_ground
	{
		real_vector3d surface_velocity;
	};

	unsigned long flags;
	e_animation_state animation_state;
	bool animation_state_urgent;
	real_vector3d new_velocity;
	real_vector3d forward;
	real_vector3d up;
	real_matrix3x3 local_space_rotation;
	s_sentinel sentinel;
	s_ground ground;
};

struct s_character_physics_move_input_datum
{
	enum e_flag
	{
		_at_rest_bit = 0,
		_airborne_bit,
		_running_custom_animation_with_no_translation_bit,
		_recovering_from_jump_bit,
		_jumped_bit,
		k_flag_count
	};

	struct s_ground
	{
		long last_support_havok_component_index;
	};

	struct s_dead
	{
		bool in_relaxation_state;
	};

	struct s_sentinel
	{
		real_point3d sentinel_physics_position;
	};

	s_character_physics_definition const *character_physics_definition;
	long localized_physics_object_index;
	long localized_physics_in_use_object_index;
	long local_physics_space_object_index;
	c_character_physics_component::e_mode mode;
	bool sub_initialized;
	unsigned long flags;
	real_point3d position;
	real_vector3d aiming;
	real_vector3d throttle;
	long havok_component_index;
	s_ground ground;
	s_dead dead;
	s_sentinel sentinel;
};

struct s_character_physics_move_output_datum
{
	enum e_flag
	{
		_no_contact_with_ground_bit = 0,
		_landed_bit,
		k_flag_count
	};

	struct s_ground
	{
		long ground_contact_point_index;
		long bumped_object_index;
	};

	long localized_physics_in_use_object_index;
	unsigned long flags;
	s_ground ground;
};

/* ---------- prototypes */

void character_physics_update_input_datum_initialize(long object_index, s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, s_character_physics_definition const *character_physics_definition, long havok_component_index, c_animation_manager const *animation_manager, real movement_scale, e_havok_group havok_group, bool connected_to_physics, bool playing_turning_animation, bool animation_control_exact_facing, bool ignore_animation_translation, bool at_rest, bool airborne, bool slipping, bool stunned, real gravity, real boost_power, real_vector3d const *throttle, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *desired_facing_vector, real_vector3d const *aiming, real_vector3d const *velocity, hkShape const *shape_switch_request);
void character_physics_update_input_datum_initialize_flying(long object_index, s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, real bank, real crouch);
void character_physics_update_input_datum_initialize_ground(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool disable_player_physics, bool walking, bool effected_by_phantom_this_tick, real stun_fraction, real crouch);
void character_physics_move_input_datum_initialize(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, s_character_physics_definition const *character_physics_definition, long havok_component_index, long local_physics_space_object_index, bool at_rest, bool airborne, bool running_custom_animation_with_no_translation, bool recovering_from_jump, bool jumped, real_point3d const *position, real_vector3d const *aiming, real_vector3d const *throttle);
void character_physics_move_input_datum_initialize_flying(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component);
void character_physics_move_input_datum_initialize_ground(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component);
void character_physics_update_input_datum_initialize_dead(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool update_size, bool in_relaxation_state);
void character_physics_update_input_datum_initialize_sentinel(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, c_animation_id animation_id, real_point3d const *position, real_point3d const *animation_position, real_vector3d const *desired_velocity);
void character_physics_update_input_datum_initialize_melee(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool has_target, real_point3d const *target_position, real_vector3d const *target_velocity, real target_distance);
void character_physics_move_input_datum_initialize_dead(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool in_relaxation_state);
void character_physics_move_input_datum_initialize_sentinel(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, real_point3d const *sentinel_physics_position);
void character_physics_move_input_datum_initialize_melee(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component);

#endif // __CHARACTER_PHYSICS_INPUT_H__
