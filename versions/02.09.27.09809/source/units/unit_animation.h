#ifndef __UNIT_ANIMATION_H__
#define __UNIT_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"

/* ---------- constants */

enum e_unit_animation_flags
{
	_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit = 0,
	_unit_animation_showing_acceleration_bit,
	_unit_animation_ignore_translation_bit,
	_unit_animation_fallen_on_front_bit,
	_unit_animation_custom_bit,
	_unit_animation_aiming_with_euler_screen_bit,
	_unit_animation_looking_with_euler_screen_bit,
	_unit_animation_playing_soft_ping_bit,
	_unit_animation_reattach_after_custom_animation_bit,
	k_unit_animation_flags_count
};

enum e_unit_animation_key_frame_status
{
	_unit_animation_key_frame_status_none = 0,
	_unit_animation_key_frame_status_past,
	_unit_animation_key_frame_status_future,
	k_unit_animation_key_frame_status_count
};

enum e_unit_weapon_config
{
	k_unit_animation_current_weapon_config = 0,
	k_unit_animation_dual_weapon_only,
	k_unit_animation_primary_weapon_only,
	k_unit_animation_secondary_weapon_only
};

/* s_unit_animation.auxilary_animation_ids */
enum
{
	_unit_auxilary_animation_aim_weapon_up = 0,
	_unit_auxilary_animation_aim_weapon_down,
	_unit_auxilary_animation_primary_arm_offsets,
	_unit_auxilary_animation_secondary_arm_offsets,
	_unit_auxilary_animation_primary_grip,
	_unit_auxilary_animation_secondary_grip,
	_unit_auxilary_animation_look,
	k_unit_auxilary_animation_count
};

/* ---------- forward declarations */

enum string_id;
class c_model_animation_graph;
struct real_matrix4x3;
struct real_orientation;

/* ---------- types */

/* What the unit's animation_storage holds. */
struct s_unit_animation
{
	c_flags_no_init<e_unit_animation_flags, word, k_unit_animation_flags_count> flags;
	byte blink_countdown;
	char seat_change_cache_delay;
	real_rectangle2d aiming_screen_bounds;
	real_rectangle2d looking_screen_bounds;
	long external_animation_graph_index;
	long animation_relative_object_index;
	string_id forced_animation_mode_name;
	s_lipsync_packed_data lipsync_data;
	s_emotion_animation_data emotional_data;
	short left_eye_bone_index;
	short right_eye_bone_index;
	c_interpolator_control weapon_ik_interpolator;
	c_interpolator_control mode_ik_interpolator;
	c_interpolator_control lower_weapon_interpolator;
	c_interpolator_control look_screen_interpolator;
	c_interpolator_control aim_screen_interpolator;
	string_id cached_primary_weapon_class;
	string_id cached_secondary_weapon_name;
	c_animation_channel primary_impulse_channel;
	c_animation_channel secondary_impulse_channel;
	c_animation_channel overlay_channel;
	c_animation_id auxilary_animation_ids[k_unit_auxilary_animation_count];
	c_animation_id acceleration_animation_ids[k_total_acceleration_impulses];
};

struct unit_animation_control_data
{
	string_id mode_desired;
	string_id state_desired;
	bool state_is_urgent;
	bool crouching;
	word pad;
};

/* ---------- prototypes */

string_id unit_animation_get_desired_seat(long unit_index, bool crouching, bool prevent_cache_delay);
void unit_animation_stop_animations(long unit_index);
void unit_animation_restore_graph(long unit_index);
void unit_animation_reset(long unit_index);
#ifdef DEBUG
/* the animation graph of the unit was loaded again */
bool unit_animation_handle_graph_change(long unit_index);
#endif
bool unit_animation_test_seat(long unit_index, string_id seat_name);
bool unit_animation_test_seat_and_state(long unit_index, string_id seat_name, string_id state_name);
bool unit_animation_test_seat_and_impulse(long unit_index, string_id seat_name, string_id impulse_name);
bool unit_animation_set_seat_weapons_and_state(long unit_index, string_id new_seat, string_id new_weapon_class, string_id new_weapon_type, string_id new_state, real minimum_interpolation_time, long animation_flags, bool force_interpolation);
bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, real minimum_interpolation_time, long animation_flags);
bool unit_animation_get_seat_and_state(long unit_index, string_id *current_seat, string_id *current_state);
real unit_animation_get_animation_time(long unit_index, real *animation_duration);
e_unit_animation_key_frame_status unit_animation_get_primary_key_frame_status(long unit_index);
e_unit_animation_key_frame_status unit_animation_get_secondary_key_frame_status(long unit_index);
real unit_animation_get_primary_key_time(long unit_index);
real unit_animation_get_secondary_key_time(long unit_index);
bool unit_animation_is_running_action_overlay(long unit_index);
bool unit_animation_is_running_damage_overlay(long unit_index);
string_id unit_animation_get_action_name(long unit_index);
bool unit_animation_set_animation_time(long unit_index, real animation_time, bool time_from_end);
bool unit_animation_build_root_matrix_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, bool use_default_weapon_class, long search_flags, real_matrix4x3 *matrix);
bool unit_animation_range_and_ticks_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, short *keyframe_tick_count, real *keyframe_range, short *end_tick_count, real *end_range);
bool unit_animation_test_weapon(long unit_index, string_id seat_name, string_id weapon_class_name, string_id weapon_type_name);
bool unit_animation_set_weapon(long unit_index, string_id weapon_class_name, string_id weapon_type_name, bool primary_weapon);
bool unit_animation_set_ping_animation(long unit_index, long ping_type, short damage_direction, short damage_part, bool *set_impulse, short *actual_direction, short *actual_part);
bool unit_animation_set_custom_animation(long unit_index, long animation_graph_index, string_id animation_name, bool looping, bool hold_on_last_frame);
bool unit_animation_state_interruptable(long unit_index, long new_state, bool urgent);
bool unit_animation_prevents_impulse(long unit_index);
bool unit_animation_action_loops(long unit_index);
bool unit_animation_state_loops(long unit_index);
bool unit_animation_allows_weapon_ik(long unit_index);
bool unit_animation_allows_vehicle_ik(long unit_index);
bool unit_animation_update(long unit_index, unit_animation_control_data const *control_data);
void unit_animation_preprocess_root_node_matrix(long unit_index, real_matrix4x3 *node_matrix);
void unit_enable_eye_tracking(long unit_index, bool setting);
void unit_animation_postprocess_node_matrices(long unit_index, long node_matrix_count, real_matrix4x3 *node_matrices);
bool unit_animation_eye_tracking_in_progress(long unit_index);
void append_animation_name(char const *prefix, char const *suffix, char *debug_string, int string_size, c_model_animation_graph const *graph, c_animation_id animation_id);
void unit_animation_render_debug(long unit_index);
void unit_animation_set_forced_seat(string_id seat_id);
void unit_animation_raise_weapon(long unit_index, real interpolation_time);
void unit_animation_lower_weapon(long unit_index, real interpolation_time);
bool unit_animation_weapon_raised(long unit_index);
bool unit_animation_weapon_lowered(long unit_index);
real unit_animation_weapon_height(long unit_index);
bool unit_animation_is_active(long unit_index);
bool unit_animation_start_action(long unit_index, string_id action_name, e_unit_weapon_config weapon_config, real interpolation_time, c_animation_channel const **animation_channel_reference);
bool unit_animation_is_running_action(long unit_index, string_id action_name);
bool unit_animation_stop_action(long unit_index, string_id action_name);
void unit_animation_stop_parallel_impulses(long unit_index);
bool unit_animation_validate_animation(long unit_index, long animation_name, long mode_name, e_unit_weapon_config weapon_config);
bool unit_animation_validate_state(long unit_index, long state_name, e_unit_weapon_config weapon_config);
bool unit_animation_validate_parallel_impulse(long unit_index, long impulse_name, e_unit_weapon_config weapon_config);
void unit_jump_to_end_of_current_state_animation(long unit_index);
bool unit_animation_allows_gunner_control(long unit_index);
string_id unit_animation_get_state(long unit_index);
void unit_animation_preprocess_node_orientations(long unit_index, c_static_flags<255> const *node_mask, long node_orientations_count, real_orientation *node_orientations);
void unit_animation_apply_eye_tracking(long unit_index, c_static_flags<255> const *adjustable_nodes, long total_matrices, real_matrix4x3 *node_matrices);

/* ---------- globals */

extern bool enable_eye_tracking;
extern bool enable_player_transitions;
extern bool unit_animation_report_missing_animations;

#endif // __UNIT_ANIMATION_H__
