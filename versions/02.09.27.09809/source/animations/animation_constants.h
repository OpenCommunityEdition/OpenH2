#ifndef __ANIMATION_CONSTANTS_H__
#define __ANIMATION_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_allow_weapon_change_bit = 0,
	_allow_default_state_bit,
	_animation_not_required_bit,
	_do_not_play_animation_bit,
	_stop_current_animation_bit,
	_transfer_relative_frame_position_bit,
	_transfer_inverted_relative_frame_position_bit,
	_ignore_weapon_bit,
	_disable_analog_blending_bit,
	_disable_transitions_bit,
	_allow_transition_delays_bit
};

enum
{
	_animation_playback_autoplay_bit = 0,
	_animation_playback_loop_bit,
	_animation_playback_allow_random_start_bit,
	_animation_playback_allow_random_speed_bit,
	_animation_playback_allow_random_variation_bit,
	_animation_playback_random_variation_on_loop_bit,
	_animation_playback_force_subframe_interpolation,
	_animation_playback_ignore_frame_events_bit,
	_animation_playback_ignore_sound_events_bit,
	_animation_playback_ignore_effect_events_bit,
	_animation_playback_right_arm_only_bit,
	_animation_playback_left_arm_only_bit,
	_animation_playback_right_arm_sounds_allowed_bit,
	_animation_playback_left_arm_sounds_allowed_bit,
	_animation_playback_custom_animation_bit,
	_animation_playback_delay_start_bit
};

enum
{
	_animation_frame_event_primary_key_frame_bit = 0,
	_animation_frame_event_secondary_key_frame_bit,
	_animation_frame_event_left_foot_bit,
	_animation_frame_event_right_foot_bit,
	_animation_frame_event_allow_interruption_bit,
	_animation_frame_event_transition_frame_a_bit,
	_animation_frame_event_transition_frame_b_bit,
	_animation_frame_event_transition_frame_c_bit,
	_animation_frame_event_transition_frame_d_bit,
	_animation_frame_event_both_feet_shuffle_bit,
	_animation_frame_event_body_impact_bit,
	k_total_animation_frame_event_types
};

/* Flags of the graph's sound and effect references, and of the events they cause */
enum
{
	_key_event_allow_on_player_bit = 0,
	_key_event_left_arm_only_bit,
	_key_event_right_arm_only_bit,
	_key_event_first_person_only_bit,
	_key_event_forward_only_bit,
	_key_event_backwards_only_bit
};

enum
{
	k_max_nodes_per_animation = 255,
	k_animation_frames_per_second = 30
};

enum e_orientation_components
{
	_orientation_component_rotation = 0,
	_orientation_component_translation,
	_orientation_component_scale,
	k_total_orientation_components
};

enum e_animation_node_model_flags
{
	k_animation_node_primary_model_bit = 0,
	k_animation_node_secondary_model_bit,
	k_animation_node_model_root_bit,
	k_animation_node_model_left_hand_bit,
	k_animation_node_model_right_hand_bit,
	k_animation_node_model_left_arm_bit,
	k_total_animation_node_model_flags
};

enum
{
	_animation_base = 0,
	_animation_overlay,
	_animation_replacement,
	NUMBER_OF_ANIMATION_TYPES
};

enum
{
	_animation_frame_info_none = 0,
	_animation_frame_info_xy_translation,
	_animation_frame_info_xy_translation_yaw_rotation,
	_animation_frame_info_xyz_translation_yaw_rotation,
	NUMBER_OF_ANIMATION_FRAME_INFO_TYPES
};

/* c_model_animation.playback_flags */
enum e_animation_playback_flags
{
	_disable_interpolation_in_bit = 0,
	_disable_interpolation_out_bit,
	_disable_mode_ik_bit,
	_disable_weapon_ik_bit,
	_disable_weapon_aiming_screen_bit,
	_disable_look_aiming_screen_bit,
	_disable_transition_adjustments_bit
};

enum e_acceleration_impulses
{
	_accel_impulse_front_back = 0,
	_accel_impulse_left_right,
	_accel_impulse_up_down,
	k_total_acceleration_impulses
};

enum e_animation_graph_location
{
	_animation_graph_action = 0,
	_animation_graph_overlay,
	_animation_graph_death_and_damage,
	_animation_graph_transition,
	_animation_graph_vehicle_suspension,
	_animation_graph_object_overlay
};

enum
{
	_animation_damage_direction_front = 0,
	_animation_damage_direction_left,
	_animation_damage_direction_right,
	_animation_damage_direction_back,
	NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS
};

/* object_overlay_iterator.mode */
enum
{
	_object_overlay_mode_frame = 0,
	_object_overlay_mode_scale
};

enum
{
	_animation_damage_type_soft_ping = 0,
	_animation_damage_type_hard_ping,
	_animation_damage_type_soft_kill,
	_animation_damage_type_hard_kill,
	NUMBER_OF_ANIMATION_DAMAGE_TYPES
};

#endif // __ANIMATION_CONSTANTS_H__
