#ifndef __ANIMATION_CHANNEL_H__
#define __ANIMATION_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define ANIMATION_CHANNEL_H "e:\\h2v\\main\\source\\animations\\animation_channel.h"

enum
{
	_animation_state_paused_bit = 0,
	_animation_state_reached_last_frame_bit,
	_animation_state_playback_complete_bit,
	_animation_state_change_requested_bit
};

/* s_animation_key_event.type */
enum
{
	_animation_event_key_frame = 0,
	_animation_event_sound_trigger,
	_animation_event_effect_trigger
};

/* ---------- forward declarations */

enum string_id;
class c_animation_data;
class c_animation_manager;
class c_model_animation;
class c_model_animation_graph;
struct animation_aiming_screen_bounds;
struct render_model_definition;
struct real_orientation;
struct s_animation_inheritence;
struct s_animation_key_event;
union real_point3d;
union real_vector3d;

/* ---------- types */

struct s_animation_key_event
{
	short type;
	short frame_index;
	long sound_or_effect_index;
	long key_frame_type;
	unsigned long flags;
	string_id marker_name;
};

class c_animation_channel
{
public:
	c_animation_channel();
	c_animation_channel(c_animation_channel const &channel);
	~c_animation_channel();
	c_animation_channel &operator=(c_animation_channel const &channel);

	void initialize();
	void reset();

	c_model_animation const *get_animation() const;
	s_animation_inheritence const *get_node_remap_data() const;
	long get_total_graph_nodes() const;
	void release_animation();

	void set_frame_time_to_last_frame();
	void set_frame_time(real frame_time);
	void set_animation_time(real animation_time);
	void set_fractional_time(real fractional_time);
	real get_frame_time_step() const;
	void update_frame_time(real frame_time, c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param);
	void update(c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param);
	void update_fractional_time(real fractional_time, c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param);
	void pause_playback(bool pause_setting);

	animation_aiming_screen_bounds const *get_aiming_screen_bounds() const;
	string_id get_impulse_name() const;
	char get_graph_location() const;
	short get_subindex_a() const;
	short get_subindex_b() const;

	bool get_pill_offset_data(real_point3d *position, real_vector3d *velocity) const;
	bool contains_motion_data() const;
	void get_motion_data(real_vector3d *velocity, real *yaw_rate) const;

	real get_fractional_time() const;
	real get_animation_time() const;
	real get_animation_duration() const;
	real get_primary_key_time() const;
	real get_secondary_key_time() const;

	void append_debug_string(char const *prefix, char const *suffix, char *debug_string, int string_size) const;

	void apply_node_orientations(render_model_definition const *model, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	void apply_weighted_node_orientations(render_model_definition const *model, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	void apply_blend_screen_node_orientations(real yaw, real pitch, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *orientation_list, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	void apply_weighted_blend_screen_node_orientations(real yaw, real pitch, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *orientation_list, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	void apply_node_orientations_at_fractional_time(render_model_definition const *model, real fractional_time, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);
	void apply_weighted_node_orientations_at_fractional_time(render_model_definition const *model, real fractional_time, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data);

	bool aiming_screen_attached() const;
	bool animation_allows_interpolation_in() const;
	bool animation_allows_interpolation_out() const;
	bool animation_allows_transition_adjustments() const;

	void get_animation_data(c_animation_data *animation_data) const;
	void get_keyframe_translation(real frame_time, short adjusted_node_index, short node_index, real_point3d *translation) const;

	bool valid() const
	{
		return m_graph_index != NONE && m_animation_id.valid();
	}

	c_animation_id get_animation_id() const
	{
		return m_animation_id;
	}

	bool looping_enabled() const
	{
		match_assert(ANIMATION_CHANNEL_H, 272, valid());

		return TEST_BIT(m_playback_flags, _animation_playback_loop_bit);
	}

	bool autoplay_enabled() const
	{
		match_assert(ANIMATION_CHANNEL_H, 278, valid());

		return TEST_BIT(m_playback_flags, _animation_playback_autoplay_bit);
	}

	bool playing() const
	{
		match_assert(ANIMATION_CHANNEL_H, 284, valid());

		return autoplay_enabled()
			&& !TEST_BIT(m_state_flags, _animation_state_paused_bit)
			&& !TEST_BIT(m_state_flags, _animation_state_change_requested_bit);
	}

	bool paused() const
	{
		match_assert(ANIMATION_CHANNEL_H, 293, valid());

		return !playing();
	}

	bool playing_custom_animation() const
	{
		return TEST_BIT(m_playback_flags, _animation_playback_custom_animation_bit);
	}

	bool playback_complete() const
	{
		match_assert(ANIMATION_CHANNEL_H, 313, valid());

		return TEST_BIT(m_state_flags, _animation_state_change_requested_bit)
			|| TEST_BIT(m_state_flags, _animation_state_reached_last_frame_bit);
	}

	real get_frame_time() const
	{
		return m_frame_time;
	}

	real playback_speed() const
	{
		return (m_playback_speed);
	}

	void set_playback_speed(real speed)
	{
		match_assert(ANIMATION_CHANNEL_H, 362, valid());
		match_assert(ANIMATION_CHANNEL_H, 365, speed>=0.0f);

		m_playback_speed = speed;
	}

	unsigned long playback_flags() const
	{
		return m_playback_flags;
	}

	void set_playback_flags(unsigned long playback_flags)
	{
		match_assert(ANIMATION_CHANNEL_H, 390, valid());

		m_playback_flags = (word)playback_flags;
	}

	unsigned long state_flags() const
	{
		return m_state_flags;
	}

	unsigned long event_flags() const
	{
		return m_event_flags;
	}

	unsigned long future_event_flags() const
	{
		return m_future_event_flags;
	}

private:
	friend class c_animation_manager;

	bool set_animation(long graph_index, c_animation_id animation_id, string_id impulse_name, short subindex_a, short subindex_b, char graph_location, unsigned long playback_flags);
	void set_animation_id(c_animation_id animation_id);
	void note_all_future_events();
	void check_range_for_events(real start_time, real end_time, void (*callback)(long, real, s_animation_key_event const *), long user_param);
	c_model_animation_graph const *get_graph() const;
	c_model_animation_graph const *get_subgraph() const;
	bool get_pill_offset_data_for_frame(real frame_time, real_point3d *position, real_vector3d *position_delta) const;
	void get_motion_data_for_frame(long frame_index, real_vector3d *translation, real *yaw) const;
	c_static_flags<k_max_nodes_per_animation> const *prepare_node_mask_flags(render_model_definition const *render_model, long node_orientations_count) const;

	long m_graph_index;
	c_animation_id m_animation_id;
	string_id m_impulse_name;
	char m_subindex_a;
	char m_subindex_b;
	short m_graph_location;
	byte m_start_delay;
	byte m_state_flags;
	word m_playback_flags;
	word m_event_flags;
	word m_future_event_flags;
	real m_playback_speed;
	real m_frame_time;
};

/* ---------- globals */

extern unsigned long const k_animation_playback_default_flags;
extern unsigned long const k_animation_transition_default_flags;
extern unsigned long const k_animation_blend_screen_default_flags;

#endif // __ANIMATION_CHANNEL_H__
