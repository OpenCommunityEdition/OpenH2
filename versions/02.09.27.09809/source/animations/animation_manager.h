#ifndef __ANIMATION_MANAGER_H__
#define __ANIMATION_MANAGER_H__
#pragma once

/* ---------- headers */

#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "math/real_math.h"

/* ---------- constants */

/* c_animation_manager.m_channels */
enum
{
	k_state_channel = 0,
	k_blend_state_channel,
	_animation_manager_transition_channel,
	NUMBER_OF_ANIMATION_MANAGER_CHANNELS
};

/* c_animation_manager.m_flags */
enum
{
	_animation_manager_pause_animation_bit = 0,
	_animation_manager_randomness_affects_game_state_bit,
	_animation_manager_prevent_analog_blending_bit,
	_animation_manager_ignore_all_transitions_bit,
	_animation_manager_interpolation_discouraged_bit,
	_animation_manager_analog_blend_events_on_bit
};

/* c_animation_manager.m_internal_flags */
enum
{
	_animation_manager_waiting_for_transition_bit = 0,
	_animation_manager_sliding_transition_bit
};

/* ---------- forward declarations */

struct render_model_definition;

/* ---------- types */

struct s_matched_animation_state
{
	string_id state_a;
	string_id state_b;
};

struct s_animation_settings
{
	string_id mode;
	string_id weapon_class;
	string_id weapon_type;
	string_id state;
};

class c_animation_manager
{
public:
	c_animation_manager();
	c_animation_manager(c_animation_manager const &source);
	~c_animation_manager();
	c_animation_manager &operator=(c_animation_manager const &source);
	void initialize();

	bool valid_graph() const
	{
		return m_graph_tag_index != NONE;
	}

	bool valid() const
	{
		return valid_graph() && m_animation_channel[k_state_channel].valid();
	}

	bool valid_impulse() const
	{
		return valid();
	}

	bool paused() const
	{
		return TEST_BIT(m_flags, _animation_manager_pause_animation_bit);
	}

	bool get_randomness_affects_game_state() const
	{
		return TEST_BIT(m_flags, _animation_manager_randomness_affects_game_state_bit);
	}

	bool interpolation_discouraged() const
	{
		return TEST_BIT(m_flags, _animation_manager_interpolation_discouraged_bit);
	}

	bool awaiting_transition() const
	{
		return TEST_BIT(m_internal_flags, _animation_manager_waiting_for_transition_bit);
	}

	bool state_channel_finished() const
	{
		bool finished = true;

		if (m_animation_channel[k_state_channel].valid())
		{
			finished = m_animation_channel[k_state_channel].playback_complete();
		}

		return finished;
	}

	bool state_channel_paused() const
	{
		bool result = paused();

		if (!result)
		{
			if (m_animation_channel[_animation_manager_transition_channel].valid())
			{
				result = m_animation_channel[_animation_manager_transition_channel].paused();
			}
			else if (m_animation_channel[k_state_channel].valid())
			{
				result = m_animation_channel[k_state_channel].paused();
			}
		}

		return result;
	}

	long get_graph_tag_index() const
	{
		return m_graph_tag_index;
	}

	string_id get_mode_name() const
	{
		return m_goal_settings.mode;
	}

	string_id get_state_name() const
	{
		return m_goal_settings.state;
	}

	real get_analog_scale() const
	{
		return m_analog_scale;
	}

	void set_analog_scale(real analog_scale)
	{
		m_analog_scale = analog_scale;
	}

	c_animation_channel const *get_animation_channel() const
	{
		return &m_animation_channel[k_state_channel];
	}

	c_model_animation const *get_current_state_animation() const
	{
		return m_animation_channel[k_state_channel].get_animation();
	}

	c_interpolator_control *animation_interpolator()
	{
		return &m_animation_node_interpolator;
	}

	bool compare_graph_indices(long graph_index) const;
	static bool validate_graph(long graph_index, long model_index);
	bool reset_graph(long graph_index, long model_index, bool randomness_affects_game_state);
	bool update_animation_channel_on_graph_change(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name) const;
#ifdef TAG_BUILD
	bool graph_is_orphan() const;
	bool update_animation_channels_on_graph_change();
#endif
	bool update_animation_channel_on_weapon_change(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name) const;
	bool setup_animation_channel_by_index(c_animation_channel *anim_channel, c_animation_id animation_id, unsigned long playback_flags) const;
	bool setup_animation_channel_by_name(c_animation_channel *anim_channel, string_id animation_name, unsigned long playback_flags) const;
	bool setup_animation_channel_by_parallel_impulse(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name, string_id impulse_name, unsigned long playback_flags) const;
	bool set_weapon(string_id weapon_class_name, string_id weapon_type_name);
	bool validate_weapon(string_id weapon_class_name, string_id weapon_type_name) const;
	void reset_weapon();
	bool weapon_is_valid() const;
	bool update_animation_channel(c_animation_channel *animation_channel, void (*callback)(long, real, s_animation_key_event const *), long user_param) const;
	void pause_playback(bool pause_setting);
	void pause_state_channel(bool pause_setting);
	bool start_interpolation(real interpolation_time, long orientation_count, real_orientation *original_orientations, real_orientation *current_orientations);
	void stop_interpolation();
	bool update_state_animation(void (*callback)(long, real, s_animation_key_event const *), long user_param, long orientation_count, real_orientation *original_orientations, real_orientation *current_orientations);
	bool validate_mode(string_id mode_name) const;
	bool validate_state(string_id weapon_class_name, string_id weapon_type_name, string_id state_name) const;
	c_animation_id find_state_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const;
	c_animation_id find_parallel_impulse_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const;
	c_model_animation const *find_impulse_or_state_animation(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const;
	c_animation_id find_impulse_or_state_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const;
	bool setup_animation_channel_by_death_or_damage(c_animation_channel *animation_channel, string_id damage_type, short desired_direction, short desired_region, short *actual_direction, short *actual_region) const;
	bool set_goal_by_death_or_damage(string_id damage_type, short desired_direction, short desired_region, short *actual_direction, short *actual_region);
	bool find_next_object_overlay(object_overlay_iterator *iterator) const;
	bool find_next_vehicle_suspension(suspension_animation_iterator *iterator) const;
	bool setup_animation_channel_from_vehicle_suspension_iterator(c_animation_channel *animation_channel, suspension_animation_iterator const *iterator) const;
	bool setup_animation_channel_from_object_overlay_iterator(c_animation_channel *animation_channel, object_overlay_iterator const *iterator) const;
	bool find_next_mode_ik_point(ik_point_iterator *iterator) const;
	bool find_next_weapon_ik_point(ik_point_iterator *iterator) const;

	c_animation_id find_animation(string_id animation_name) const;
	short get_node_count() const;
	void node_matrices_from_orientations(real_matrix4x3 *out_node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix) const;
	void node_matrices_from_orientations_with_reparenting(real_matrix4x3 *out_node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix, short child_node_index, short alternate_parent_node_index) const;
	c_model_animation const *get_animation(c_animation_id animation_id) const;
	bool build_model_mapping_table(long model_index, long *model_node_count, long *model_node_indices_to_animation_node_indices);
	long find_node(string_id node_name) const;
	animation_graph_sound_reference const *get_sound_reference(long index) const;
	s_animation_inheritence const *get_node_remap_data(c_animation_id animation_id) const;
	long get_total_graph_nodes() const;
	bool animation_get_root_starting_point(c_animation_id animation_id, real_orientation *frame_orientation) const;
	void animation_get_root_orientation(c_animation_id animation_id, real animation_time, render_model_definition const *model, real_orientation *frame_orientation) const;
	void animation_get_root_matrix(c_animation_id animation_id, real animation_time, render_model_definition const *model, real_matrix4x3 *matrix) const;
	void animation_get_root_velocity(c_animation_id animation_id, real animation_time, real playback_speed, render_model_definition const *model, real_vector3d *velocity) const;
	bool acceleration_screen_exists_in_current_mode() const;
	char const *get_graph_name() const;
	c_animation_id find_emotion_animation() const;
	c_animation_id find_mouth_replacement_animation() const;
	c_animation_id find_mouth_phoneme_animation() const;
	c_animation_id find_mouth_aperature_animation() const;
	c_animation_id find_acceleration_axis_animation(long direction_index) const;
	c_animation_id find_parallel_impulse(string_id impulse_name) const;
	string_id get_weapon_class_name() const;
	string_id get_weapon_type_name() const;
	void interpolate_node_orientations(short node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations);
	c_model_animation_graph const *get_graph() const;

	bool set_custom_goal(c_animation_id animation_id, long flags);
	real get_state_animation_fractional_time() const;
	real get_state_animation_time() const;
	real get_state_animation_duration() const;
	void set_state_animation_time(real animation_time);
	void set_state_playback_speed(real speed);
	void reset_state_channels();
	void reset_auxilary_channels();
	bool set_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags, unsigned long playback_flags);
	bool find_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags) const;
	c_animation_id find_goal_animation_id(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags) const;
	bool update_interpolators();
	c_animation_id get_currently_active_animation_id() const;
	void get_node_orientations(render_model_definition const *model, real scale, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	bool state_contains_motion_data() const;
	void read_state_motion_data(long object_index, real_vector3d *velocity, real *yaw_rate) const;
	bool update_analog_movement_from_desired_velocity(long object_index, real_vector3d const *velocity);
	bool update_analog_movement_from_throttle(long object_index, real_vector3d const *throttle);
	void append_debug_string(char *debug_string, int string_size) const;
	void enable_analog_blending(bool enable);
	bool get_pill_offset_data(real_point3d *position, real_vector3d *velocity) const;
	bool transition_animation_underway() const;
	bool blended_animation_underway() const;
	real get_animation_blend_scale() const;
	void go_to_end_of_state_animation();
	void precache_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool precache_high, bool precache_low) const;
	void precache_animation_by_id(c_animation_id animation_id) const;
	void precache_animation_by_name(string_id animation_name) const;
	void precache_current_goal(bool precache_high, bool precache_low) const;

private:
	friend class c_animation_channel;

	c_animation_id choose_random_variation(c_animation_id animation_id) const;
	real choose_random_playback_speed(c_animation_id animation_id) const;
	long choose_random_start_time(c_animation_id animation_id) const;
	bool internal_setup_animation_channel(c_animation_channel *anim_channel, c_animation_id animation_id, string_id impulse_name, short subindex_a, short subindex_b, char graph_location, unsigned long playback_flags) const;
	void update_state_keyframe_event_handlers();
	string_id filter_weapon_class_name(string_id desired_class_name, string_id desired_type_name) const;
	void internal_determine_goal_state(string_id input_mode_name, string_id input_weapon_class_name, string_id input_weapon_type_name, string_id input_state_name, s_animation_settings *filtered_result) const;
	bool internal_validate_goal_state(string_id input_mode_name, string_id input_weapon_class_name, string_id input_weapon_type_name, string_id input_state_name, long flags, s_animation_settings *filtered_settings, s_animation_settings *actual_settings, c_animation_id *animation_id) const;
	c_animation_id locate_blend_animation(string_id dest_mode_name, string_id dest_weapon_class, string_id dest_weapon_type, string_id dest_state_name, string_id *blend_state_name);
	c_animation_id locate_transition_animation(string_id dest_mode_name, string_id dest_state_name, bool *wait_required);
	bool setup_analog_blending_channel();
	bool analog_scale_is_fully_off() const;
	bool analog_scale_is_fully_on() const;
	bool analog_scale_is_blending() const;
	void setup_transition_delta();
	void apply_transition_delta(real scale, real_orientation *out_node_orientation);

	c_animation_channel m_animation_channel[NUMBER_OF_ANIMATION_MANAGER_CHANNELS];
	c_interpolator_control m_analog_blend_interpolator;
	c_interpolator_control m_animation_node_interpolator;
	long m_graph_tag_index;
	short m_flags;
	short m_internal_flags;
	s_animation_settings m_goal_settings;
	real m_analog_scale;
	real_vector3d m_transition_delta;
};

/* ---------- prototypes */

string_id find_matched_state(string_id state, s_matched_animation_state *list, long pairs);

/* ---------- globals */

extern bool enable_analog_movement;

#endif // __ANIMATION_MANAGER_H__
