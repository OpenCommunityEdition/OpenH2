/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_manager.h"
#include "animations/codecs/animation_codecs.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\animations\\animation_channel.cpp"

enum
{
	k_animation_start_delay_ticks = 2
};

/* ---------- prototypes */

static unsigned long check_animation_frame_range_for_events(c_model_animation_graph const *subgraph, c_model_animation const *animation, unsigned long playback_flags, real start_time, real end_time, void (*callback)(long, real, s_animation_key_event const *), long user_param);

/* ---------- globals */

unsigned long const k_animation_playback_default_flags =
	FLAG(_animation_playback_autoplay_bit) |
	FLAG(_animation_playback_loop_bit) |
	FLAG(_animation_playback_allow_random_start_bit) |
	FLAG(_animation_playback_allow_random_speed_bit) |
	FLAG(_animation_playback_allow_random_variation_bit) |
	FLAG(_animation_playback_random_variation_on_loop_bit);

unsigned long const k_animation_blend_screen_default_flags = 0;

unsigned long const k_animation_transition_default_flags =
	FLAG(_animation_playback_autoplay_bit) |
	FLAG(_animation_playback_allow_random_start_bit) |
	FLAG(_animation_playback_allow_random_variation_bit);

/* ---------- public code */

c_animation_channel::c_animation_channel()
{
	initialize();
}

void c_animation_channel::initialize()
{
	m_graph_index = NONE;
	m_animation_id.clear();
	m_frame_time = 0.0f;
	m_start_delay = 0;
	m_state_flags = 0;
	m_playback_flags = 0;
	m_playback_speed = 1.0f;
	m_event_flags = 0;
	m_future_event_flags = 0;
	m_impulse_name = _string_id_invalid;
	m_graph_location = NONE;
	m_subindex_a = NONE;
	m_subindex_b = NONE;
}

c_animation_channel::c_animation_channel(c_animation_channel const &channel) :
	m_graph_index(channel.m_graph_index),
	m_animation_id(channel.m_animation_id),
	m_impulse_name(channel.m_impulse_name),
	m_subindex_a(channel.m_subindex_a),
	m_subindex_b(channel.m_subindex_b),
	m_graph_location(channel.m_graph_location),
	m_start_delay(channel.m_start_delay),
	m_state_flags(channel.m_state_flags),
	m_playback_flags(channel.m_playback_flags),
	m_event_flags(channel.m_event_flags),
	m_future_event_flags(channel.m_future_event_flags),
	m_playback_speed(channel.m_playback_speed),
	m_frame_time(channel.m_frame_time)
{
}

c_animation_channel &c_animation_channel::operator=(c_animation_channel const &channel)
{
	m_impulse_name = channel.m_impulse_name;
	m_subindex_a = channel.m_subindex_a;
	m_subindex_b = channel.m_subindex_b;
	m_graph_location = channel.m_graph_location;
	m_graph_index = channel.m_graph_index;
	m_animation_id = channel.m_animation_id;
	m_frame_time = channel.m_frame_time;
	m_start_delay = channel.m_start_delay;
	m_state_flags = channel.m_state_flags;
	m_playback_flags = channel.m_playback_flags;
	m_playback_speed = channel.m_playback_speed;
	m_event_flags = channel.m_event_flags;
	m_future_event_flags = channel.m_future_event_flags;

	return *this;
}

c_animation_channel::~c_animation_channel()
{
	release_animation();
}

void c_animation_channel::reset()
{
	release_animation();
	m_frame_time = 0.0f;
	m_start_delay = 0;
	m_state_flags = 0;
	m_playback_flags = 0;
	m_playback_speed = 1.0f;
	m_event_flags = 0;
	m_future_event_flags = 0;
	m_impulse_name = _string_id_invalid;
	m_subindex_a = NONE;
	m_subindex_b = NONE;
	m_graph_location = NONE;
}

c_model_animation const *c_animation_channel::get_animation() const
{
	c_model_animation const *animation = NULL;

	if (m_animation_id.valid())
	{
		c_model_animation_graph const *graph = get_graph();
		match_assert(THIS_FILE, 142, graph);

		animation = graph->get_animation(m_animation_id);
	}

	return animation;
}

s_animation_inheritence const *c_animation_channel::get_node_remap_data() const
{
	match_assert(THIS_FILE, 150, valid());

	s_animation_inheritence const *remap_data = NULL;

	if (m_animation_id.valid() && m_animation_id.subgraph() != NONE)
	{
		c_model_animation_graph const *graph = get_graph();
		match_assert(THIS_FILE, 156, graph);

		remap_data = graph->get_node_remap_data_for_animation(m_graph_index, m_animation_id);
	}

	return remap_data;
}

long c_animation_channel::get_total_graph_nodes() const
{
	long total_nodes = 0;
	c_model_animation_graph const *graph = get_graph();

	if (graph)
	{
		total_nodes = graph->get_node_count();
	}

	return total_nodes;
}

bool c_animation_channel::set_animation(long graph_index, c_animation_id animation_id, string_id impulse_name, short subindex_a, short subindex_b, char graph_location, unsigned long playback_flags)
{
	if (graph_index != NONE && animation_id.valid())
	{
		match_assert(THIS_FILE, 187, subindex_a<128);
		match_assert(THIS_FILE, 188, subindex_b<128);

		release_animation();
		m_graph_index = graph_index;
		m_animation_id = animation_id;
		m_frame_time = 0.0f;
		m_state_flags = 0;
		m_event_flags = 0;
		m_future_event_flags = 0;
		m_playback_flags = (word)playback_flags;
		m_playback_speed = 1.0f;
		m_impulse_name = impulse_name;
		m_subindex_a = (char)subindex_a;
		m_subindex_b = (char)subindex_b;
		m_graph_location = graph_location;

		if (TEST_BIT(m_playback_flags, _animation_playback_delay_start_bit))
		{
			m_start_delay = k_animation_start_delay_ticks;
		}
		else
		{
			m_start_delay = 0;
		}

		return true;
	}

	return false;
}

void c_animation_channel::release_animation()
{
	m_graph_index = NONE;
	m_animation_id.clear();
	m_impulse_name = _string_id_invalid;
	m_start_delay = 0;
}

void c_animation_channel::set_frame_time_to_last_frame()
{
	match_assert(THIS_FILE, 234, valid());

	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 237, animation);

	m_frame_time = animation->get_frame_time_from_fractional_time(1.0f);
	SET_BIT(m_state_flags, _animation_state_reached_last_frame_bit, true);
	SET_BIT(m_state_flags, _animation_state_change_requested_bit, true);
	m_start_delay = 0;
}

void c_animation_channel::set_frame_time(real frame_time)
{
	match_assert(THIS_FILE, 247, valid());

	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 250, animation);

	m_frame_time = _tmpl_PIN(frame_time, 0.0f, animation->get_max_frame_time());

	if (playing())
	{
		if (get_frame_time_step() + m_frame_time >= animation->get_max_frame_time())
		{
			SET_BIT(m_state_flags, _animation_state_reached_last_frame_bit, true);
		}
		else
		{
			SET_BIT(m_state_flags, _animation_state_reached_last_frame_bit, false);
		}
	}

	note_all_future_events();
}

void c_animation_channel::set_animation_time(real animation_time)
{
	set_frame_time(animation_time * k_animation_frames_per_second);
}

void c_animation_channel::set_fractional_time(real fractional_time)
{
	match_assert(THIS_FILE, 283, valid());

	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 286, animation);

	real frame_time = animation->get_frame_time_from_fractional_time(fractional_time);
	set_frame_time(frame_time);
}

real c_animation_channel::get_frame_time_step() const
{
	return game_tick_length() * m_playback_speed * k_animation_frames_per_second;
}

void c_animation_channel::update_frame_time(real frame_time, c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param)
{
	match_assert(THIS_FILE, 311, valid());
	match_assert(THIS_FILE, 312, manager);

	c_animation_id animation_id = m_animation_id;
	c_model_animation_graph const *subgraph = get_subgraph();
	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 317, animation);

	m_event_flags = 0;
	m_future_event_flags = 0;

	real start_time = m_frame_time;
	real end_time = frame_time;
	real last_frame_time = (animation->get_max_frame_time());

	if (end_time < 0.0f)
	{
		end_time = 0.0f;
	}

	SET_BIT(m_state_flags, _animation_state_playback_complete_bit, false);
	SET_BIT(m_state_flags, _animation_state_reached_last_frame_bit, false);
	SET_BIT(m_state_flags, _animation_state_change_requested_bit, false);

	unsigned long range_event_flags = 0;
	range_event_flags = check_animation_frame_range_for_events(subgraph, animation, m_playback_flags, start_time, end_time, callback, user_param);

	/* the callback may have changed the animation */
	if (animation_id == m_animation_id)
	{
		m_event_flags |= range_event_flags;

		if (end_time >= last_frame_time)
		{
			range_event_flags = check_animation_frame_range_for_events(subgraph, animation, m_playback_flags, start_time, k_real_max, callback, user_param);

			if (animation_id == m_animation_id)
			{
				m_event_flags |= range_event_flags;

				if (looping_enabled())
				{
					if (TEST_BIT(m_playback_flags, _animation_playback_random_variation_on_loop_bit) && animation->get_loop_frame_index() == 0)
					{
						set_animation_id(manager->choose_random_variation(get_animation_id()));

						if (TEST_BIT(m_playback_flags, _animation_playback_allow_random_speed_bit))
						{
							m_playback_speed = manager->choose_random_playback_speed(get_animation_id());
						}

						animation_id = get_animation_id();
						animation = get_animation();
						match_assert(THIS_FILE, 376, animation_id.valid());
						match_assert(THIS_FILE, 377, animation);
					}

					start_time = animation->get_loop_frame_index();
					end_time = end_time - last_frame_time + start_time;
					range_event_flags = check_animation_frame_range_for_events(subgraph, animation, m_playback_flags, start_time, end_time, callback, user_param);

					if (animation_id == m_animation_id)
					{
						m_event_flags |= range_event_flags;
						SET_BIT(m_state_flags, _animation_state_playback_complete_bit, true);
					}
				}
				else
				{
					SET_BIT(m_state_flags, _animation_state_change_requested_bit, true);
					end_time = animation->get_max_frame_time();
					start_time = end_time;
				}
			}
		}

		if (animation_id == m_animation_id)
		{
			set_frame_time(end_time);
		}
	}
}

void c_animation_channel::update(c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param)
{
	match_assert(THIS_FILE, 419, valid());
	match_assert(THIS_FILE, 420, manager);

	m_event_flags = 0;
	m_future_event_flags = 0;

	if (m_start_delay > 0)
	{
		m_start_delay--;
	}
	else if (playing())
	{
		update_frame_time(get_frame_time_step() + m_frame_time, manager, callback, user_param);
	}
}

void c_animation_channel::update_fractional_time(real fractional_time, c_animation_manager const *manager, void (*callback)(long, real, s_animation_key_event const *), long user_param)
{
	match_assert(THIS_FILE, 453, valid());
	match_assert(THIS_FILE, 454, manager);

	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 457, animation);

	m_start_delay = 0;

	real frame_time = animation->get_frame_time_from_fractional_time(fractional_time);
	update_frame_time(frame_time, manager, callback, user_param);
}

void c_animation_channel::pause_playback(bool pause_setting)
{
	if (autoplay_enabled())
	{
		SET_BIT(m_state_flags, _animation_state_paused_bit, pause_setting);
	}
}

void c_animation_channel::note_all_future_events()
{
	m_future_event_flags = 0;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		match_assert(THIS_FILE, 489, animation);

		real frame_count = animation->get_frame_count();
		real start_time = m_frame_time;
		real end_time = m_playback_speed > 0.0f ? frame_count + 1.0f : 0.0f;
		real min_time = MIN(start_time, end_time);
		real max_time = MAX(start_time, end_time);
		long event_count = animation->get_total_keyframe_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_frame_event const *event = animation->get_keyframe_event(event_index);
			real key_time = event->frame_index;
			match_assert(THIS_FILE, 505, event->event_type>=0 && event->event_type<k_total_animation_frame_event_types);

			if (min_time == m_frame_time)
			{
				if (key_time > min_time && key_time <= max_time)
				{
					SET_BIT(m_future_event_flags, event->event_type, true);
				}
			}
			else
			{
				if (key_time >= min_time && key_time < max_time)
				{
					SET_BIT(m_future_event_flags, event->event_type, true);
				}
			}
		}
	}
}

void c_animation_channel::check_range_for_events(real start_time, real end_time, void (*callback)(long, real, s_animation_key_event const *), long user_param)
{
	match_assert(THIS_FILE, 531, valid());

	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 533, animation);

	real min_time = MIN(start_time, end_time);
	real max_time = MAX(start_time, end_time);

	if (!TEST_BIT(m_playback_flags, _animation_playback_ignore_frame_events_bit))
	{
		long event_count = animation->get_total_keyframe_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_frame_event const *event = animation->get_keyframe_event(event_index);
			real key_time = event->frame_index;

			if (key_time >= min_time && key_time < max_time)
			{
				match_assert(THIS_FILE, 554, event->event_type>=0 && event->event_type<k_total_animation_frame_event_types);

				SET_BIT(m_event_flags, event->event_type, true);

				if (callback)
				{
					s_animation_key_event key_event;

					key_event.type = _animation_event_key_frame;
					key_event.sound_or_effect_index = NONE;
					key_event.key_frame_type = event->event_type;
					key_event.frame_index = event->frame_index;
					key_event.marker_name = _string_id_unused;
					key_event.flags = 0;

					callback(user_param, key_time, &key_event);
				}
			}
		}
	}

	if (!TEST_BIT(m_playback_flags, _animation_playback_ignore_sound_events_bit))
	{
		c_model_animation_graph const *subgraph = get_subgraph();
		long event_count = animation->get_total_sound_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_sound_event const *event = animation->get_sound_event(event_index);
			real key_time = event->frame_index;

			if (key_time >= min_time && key_time < max_time && event->sound_index != NONE)
			{
				animation_graph_sound_reference const *sound_reference = subgraph->get_sound_reference(event->sound_index);

				if (sound_reference)
				{
					long sound_index = sound_reference->sound.index;

					if (sound_index != NONE && callback
						&& (!TEST_BIT(sound_reference->flags, _key_event_left_arm_only_bit) || TEST_BIT(m_playback_flags, _animation_playback_left_arm_sounds_allowed_bit))
						&& (!TEST_BIT(sound_reference->flags, _key_event_right_arm_only_bit) || TEST_BIT(m_playback_flags, _animation_playback_right_arm_sounds_allowed_bit)))
					{
						bool direction_valid = true;

						if (TEST_BIT(sound_reference->flags, _key_event_forward_only_bit) && start_time > end_time)
						{
							direction_valid = false;
						}

						if (TEST_BIT(sound_reference->flags, _key_event_backwards_only_bit) && start_time < end_time)
						{
							direction_valid = false;
						}

						if (direction_valid)
						{
							s_animation_key_event key_event;

							key_event.type = _animation_event_sound_trigger;
							key_event.sound_or_effect_index = sound_index;
							key_event.key_frame_type = NONE;
							key_event.frame_index = event->frame_index;
							key_event.marker_name = event->marker_name;
							key_event.flags = sound_reference->flags;

							callback(user_param, key_time, &key_event);
						}
					}
				}
			}
		}
	}

	if (!TEST_BIT(m_playback_flags, _animation_playback_ignore_effect_events_bit))
	{
		c_model_animation_graph const *subgraph = get_subgraph();
		long event_count = animation->get_total_effect_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_effect_event const *event = animation->get_effect_event(event_index);
			real key_time = event->frame_index;

			if (key_time >= min_time && key_time < max_time && event->effect_index != NONE)
			{
				animation_graph_effect_reference const *effect_reference = subgraph->get_effect_reference(event->effect_index);

				if (effect_reference)
				{
					long effect_index = effect_reference->effect.index;

					if (effect_index != NONE
						&& (!TEST_BIT(effect_reference->flags, _key_event_left_arm_only_bit) || TEST_BIT(m_playback_flags, _animation_playback_left_arm_sounds_allowed_bit))
						&& (!TEST_BIT(effect_reference->flags, _key_event_right_arm_only_bit) || TEST_BIT(m_playback_flags, _animation_playback_right_arm_sounds_allowed_bit)))
					{
						bool direction_valid = true;

						if (TEST_BIT(effect_reference->flags, _key_event_forward_only_bit) && start_time > end_time)
						{
							direction_valid = false;
						}

						if (TEST_BIT(effect_reference->flags, _key_event_backwards_only_bit) && start_time < end_time)
						{
							direction_valid = false;
						}

						if (direction_valid && callback)
						{
							s_animation_key_event key_event;

							key_event.type = _animation_event_effect_trigger;
							key_event.sound_or_effect_index = effect_index;
							key_event.key_frame_type = NONE;
							key_event.frame_index = event->frame_index;
							key_event.marker_name = _string_id_unused;
							key_event.flags = effect_reference->flags;

							callback(user_param, key_time, &key_event);
						}
					}
				}
			}
		}
	}
}

animation_aiming_screen_bounds const *c_animation_channel::get_aiming_screen_bounds() const
{
	animation_aiming_screen_bounds const *result = NULL;

	if (m_animation_id.valid())
	{
		c_model_animation_graph const *graph = get_graph();
		result = graph->get_blend_screen_bounds(m_animation_id);
	}

	return result;
}

c_model_animation_graph const *c_animation_channel::get_graph() const
{
	c_model_animation_graph const *graph = c_model_animation_graph::get(m_graph_index);

	return graph;
}

c_model_animation_graph const *c_animation_channel::get_subgraph() const
{
	c_model_animation_graph const *graph = get_graph();
	short subgraph_index = m_animation_id.subgraph();

	if (subgraph_index != NONE)
	{
		graph = graph->get_inherited_graph(subgraph_index);
	}

	return graph;
}

void c_animation_channel::set_animation_id(c_animation_id animation_id)
{
	m_animation_id = animation_id;
}

string_id c_animation_channel::get_impulse_name() const
{
	return m_impulse_name;
}

char c_animation_channel::get_graph_location() const
{
	return (char)m_graph_location;
}

short c_animation_channel::get_subindex_a() const
{
	return m_subindex_a;
}

short c_animation_channel::get_subindex_b() const
{
	return m_subindex_b;
}

bool c_animation_channel::get_pill_offset_data(real_point3d *position, real_vector3d *velocity) const
{
	match_assert(THIS_FILE, 769, position);
	match_assert(THIS_FILE, 770, velocity);

	bool result = false;

	if (valid())
	{
		real frames_per_second = m_playback_speed * k_animation_frames_per_second;
		real_vector3d position_delta;

		get_pill_offset_data_for_frame(get_frame_time(), position, &position_delta);
		scale_vector3d(&position_delta, frames_per_second, velocity);
		result = true;
	}

	return result;
}

bool c_animation_channel::get_pill_offset_data_for_frame(real frame_time, real_point3d *position, real_vector3d *position_delta) const
{
	match_assert(THIS_FILE, 796, position);
	match_assert(THIS_FILE, 797, position_delta);

	bool result = false;

	if (valid())
	{
		long nearest_frame_index = real_to_long_chop(frame_time);
		c_animation_data animation_data;

		get_animation_data(&animation_data);
		animation_data.get_pill_offset_for_frame(nearest_frame_index, position, position_delta);
		result = true;
	}

	return result;
}

bool c_animation_channel::contains_motion_data() const
{
	bool result = false;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		result = animation->contains_movement_data();
	}

	return result;
}

void c_animation_channel::get_motion_data(real_vector3d *velocity, real *yaw_rate) const
{
	match_assert(THIS_FILE, 830, velocity);
	match_assert(THIS_FILE, 831, yaw_rate);

	*velocity = *global_zero_vector3d;
	*yaw_rate = 0.0f;

	if (m_animation_id.valid())
	{
		long nearest_frame_index = real_to_long_chop(get_frame_time());
		real frames_per_second = m_playback_speed * k_animation_frames_per_second;
		real_vector3d translation;
		real yaw;

		get_motion_data_for_frame(nearest_frame_index, &translation, &yaw);
		velocity->i = translation.i * frames_per_second;
		velocity->j = translation.j * frames_per_second;
		velocity->k = translation.k * frames_per_second;
		*yaw_rate = yaw * frames_per_second;
	}
}

void c_animation_channel::get_motion_data_for_frame(long frame_index, real_vector3d *translation, real *yaw) const
{
	match_assert(THIS_FILE, 861, translation);
	match_assert(THIS_FILE, 862, yaw);

	set_real_vector3d(translation, 0.0f, 0.0f, 0.0f);
	*yaw = 0.0f;

	if (m_animation_id.valid())
	{
		c_animation_data animation_data;

		get_animation_data(&animation_data);
		animation_data.get_motion_data_for_frame(frame_index, translation, yaw);
	}
}

real c_animation_channel::get_fractional_time() const
{
	real fractional_time = 0.0f;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		match_assert(THIS_FILE, 882, animation);

		real frame_count = animation->get_frame_count();

		if (frame_count > 0.0f)
		{
			fractional_time = m_frame_time / frame_count;
			fractional_time = PIN(fractional_time, 0.0f, 1.0f);
		}
	}

	return fractional_time;
}

real c_animation_channel::get_animation_time() const
{
	return m_frame_time / k_animation_frames_per_second;
}

real c_animation_channel::get_animation_duration() const
{
	real duration = 0.0f;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		match_assert(THIS_FILE, 909, animation);

		duration = (real)animation->get_frame_count() / k_animation_frames_per_second;
	}

	return duration;
}

real c_animation_channel::get_primary_key_time() const
{
	real key_time = -1.0f;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		match_assert(THIS_FILE, 927, animation);

		long key_frame_index = animation->get_primary_key_frame_index();

		if (key_frame_index != NONE)
		{
			key_time = (real)key_frame_index / k_animation_frames_per_second;
		}
	}

	return key_time;
}

real c_animation_channel::get_secondary_key_time() const
{
	real key_time = -1.0f;

	if (m_animation_id.valid())
	{
		c_model_animation const *animation = get_animation();
		match_assert(THIS_FILE, 948, animation);

		long key_frame_index = animation->get_secondary_key_frame_index();

		if (key_frame_index != NONE)
		{
			key_time = (real)key_frame_index / k_animation_frames_per_second;
		}
	}

	return key_time;
}

void c_animation_channel::append_debug_string(char const *prefix, char const *suffix, char *debug_string, int string_size) const
{
	if (valid())
	{
		c_model_animation const *current_anim = get_animation();
		csnzappendf(debug_string, string_size, "%s= %s (%.02f) %s", prefix, current_anim->get_name(), get_frame_time(), suffix);
	}
	else
	{
		csnzappendf(debug_string, string_size, "%s= <none> %s", prefix, suffix);
	}
}

c_static_flags<k_max_nodes_per_animation> const *c_animation_channel::prepare_node_mask_flags(render_model_definition const *render_model, long node_orientations_count) const
{
	match_assert(THIS_FILE, 1034, valid());

	c_static_flags<k_max_nodes_per_animation> const *node_mask = NULL;

	if (TEST_BIT(m_playback_flags, _animation_playback_left_arm_only_bit))
	{
		c_model_animation_graph const *graph = get_graph();
		node_mask = &graph->runtime_data.left_arm_bit_vector;
	}
	else if (TEST_BIT(m_playback_flags, _animation_playback_right_arm_only_bit))
	{
		c_model_animation_graph const *graph = get_graph();
		node_mask = &graph->runtime_data.right_arm_bit_vector;
	}

	return node_mask;
}

void c_animation_channel::apply_node_orientations(render_model_definition const *model, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	apply_weighted_node_orientations(model, 1.0f, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
}

void c_animation_channel::apply_weighted_node_orientations(render_model_definition const *model, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	match_assert(THIS_FILE, 1082, valid());
	match_assert(THIS_FILE, 1083, node_orientations_count<=get_total_graph_nodes());

	c_model_animation const *animation = get_animation();

	if (m_start_delay == 0 || animation->animation_type == _animation_base)
	{
		bool subframe_accurate = TEST_BIT(m_playback_flags, _animation_playback_force_subframe_interpolation);

		if (TEST_BIT(m_playback_flags, _animation_playback_autoplay_bit)
			&& m_playback_speed != 0.0f
			&& (m_playback_speed != 1.0f || game_tick_rate() != k_animation_frames_per_second))
		{
			subframe_accurate = true;
		}

		c_static_flags<k_max_nodes_per_animation> const *local_node_mask = prepare_node_mask_flags(model, node_orientations_count);
		c_static_flags<k_max_nodes_per_animation> const *combined_mask = NULL;

		if (local_node_mask || node_mask)
		{
			combined_mask = combine_node_flag_masks(local_node_mask, node_mask);
		}

		c_stop_watch animation_timer;

		compute_node_orientations(get_graph(), get_animation_id(), node_orientations_count, m_frame_time, weight, get_node_remap_data(), combined_mask, out_node_orientations, subframe_accurate);

		if (profile_callback && combined_mask)
		{
			real time_msec = animation_timer.total_elapsed_time_in_seconds() * 1000.0f;
			profile_callback(profile_user_data, get_graph(), get_animation_id(), combined_mask->get_bits_direct(), time_msec);
		}
	}
}

void c_animation_channel::apply_blend_screen_node_orientations(real yaw, real pitch, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *orientation_list, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	apply_weighted_blend_screen_node_orientations(yaw, pitch, 1.0f, node_mask, node_orientations_count, orientation_list, profile_callback, profile_user_data);
}

void c_animation_channel::apply_weighted_blend_screen_node_orientations(real yaw, real pitch, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *orientation_list, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	match_assert(THIS_FILE, 1180, valid());

	animation_aiming_screen_bounds const *aim_bounds = get_aiming_screen_bounds();

	if (aim_bounds)
	{
		match_assert(THIS_FILE, 1185, node_orientations_count<=get_total_graph_nodes());

		c_static_flags<k_max_nodes_per_animation> const *local_node_mask = prepare_node_mask_flags(NULL, node_orientations_count);
		c_static_flags<k_max_nodes_per_animation> const *combined_mask = NULL;

		if (local_node_mask || node_mask)
		{
			combined_mask = combine_node_flag_masks(local_node_mask, node_mask);
		}

		c_stop_watch animation_timer;

		compute_node_orientations_from_blend_screen(get_graph(), get_animation_id(), node_orientations_count, yaw, pitch, aim_bounds, weight, get_node_remap_data(), combined_mask, orientation_list);

		if (profile_callback && combined_mask)
		{
			real time_msec = animation_timer.total_elapsed_time_in_seconds() * 1000.0f;
			profile_callback(profile_user_data, get_graph(), get_animation_id(), combined_mask->get_bits_direct(), time_msec);
		}
	}
}

void c_animation_channel::apply_node_orientations_at_fractional_time(render_model_definition const *model, real fractional_time, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	apply_weighted_node_orientations_at_fractional_time(model, fractional_time, 1.0f, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
}

void c_animation_channel::apply_weighted_node_orientations_at_fractional_time(render_model_definition const *model, real fractional_time, real weight, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	match_assert(THIS_FILE, 1259, valid());
	match_assert(THIS_FILE, 1260, node_orientations_count<=get_total_graph_nodes());

	c_static_flags<k_max_nodes_per_animation> const *local_node_mask = prepare_node_mask_flags(model, node_orientations_count);
	c_static_flags<k_max_nodes_per_animation> const *combined_mask = NULL;

	if (local_node_mask || node_mask)
	{
		combined_mask = combine_node_flag_masks(local_node_mask, node_mask);
	}

	c_stop_watch animation_timer;

	compute_node_orientations_at_fractional_time(get_graph(), get_animation_id(), node_orientations_count, fractional_time, weight, get_node_remap_data(), combined_mask, out_node_orientations);

	if (profile_callback && combined_mask)
	{
		real time_msec = animation_timer.total_elapsed_time_in_seconds() * 1000.0f;
		profile_callback(profile_user_data, get_graph(), get_animation_id(), combined_mask->get_bits_direct(), time_msec);
	}
}

bool c_animation_channel::aiming_screen_attached() const
{
	c_model_animation const *animation = get_animation();
	match_assert(THIS_FILE, 1303, animation);

	return animation && animation->blend_screen_index != NONE;
}

bool c_animation_channel::animation_allows_interpolation_in() const
{
	bool result = true;

	if (valid())
	{
		c_model_animation const *animation = get_animation();
		result = !TEST_BIT(animation->playback_flags, _disable_interpolation_in_bit);
	}

	return result;
}

bool c_animation_channel::animation_allows_interpolation_out() const
{
	bool result = true;

	if (valid())
	{
		c_model_animation const *animation = get_animation();
		result = !TEST_BIT(animation->playback_flags, _disable_interpolation_out_bit);
	}

	return result;
}

bool c_animation_channel::animation_allows_transition_adjustments() const
{
	bool result = true;

	if (valid())
	{
		c_model_animation const *animation = get_animation();
		result = !TEST_BIT(animation->playback_flags, _disable_transition_adjustments_bit);
	}

	return result;
}

void c_animation_channel::get_animation_data(c_animation_data *animation_data) const
{
	match_assert(THIS_FILE, 1350, animation_data);
	match_assert(THIS_FILE, 1351, valid());

	get_graph()->get_animation_data(get_animation_id(), animation_data);
}

void c_animation_channel::get_keyframe_translation(real frame_time, short adjusted_node_index, short node_index, real_point3d *translation) const
{
	match_assert(THIS_FILE, 1362, valid());

	c_animation_data animation_data;
	get_animation_data(&animation_data);

	real_orientation orientation;
	byte const *data = animation_data.get_compressed_data();
	long frame_index = real_to_long_chop(frame_time);

	codec_system_decompress_translation_component((s_animation_codec_header const *)data, adjusted_node_index, frame_index, frame_index, 1.0f, 0.0f, &orientation);
	*translation = orientation.translation;
}

/* ---------- private code */

static unsigned long check_animation_frame_range_for_events(c_model_animation_graph const *subgraph, c_model_animation const *animation, unsigned long playback_flags, real start_time, real end_time, void (*callback)(long, real, s_animation_key_event const *), long user_param)
{
	match_assert(THIS_FILE, 1383, subgraph);
	match_assert(THIS_FILE, 1384, animation);

	unsigned long event_flags = 0;
	real min_time = MIN(start_time, end_time);
	real max_time = MAX(start_time, end_time);

	if (!TEST_BIT(playback_flags, _animation_playback_ignore_frame_events_bit))
	{
		long event_count = animation->get_total_keyframe_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_frame_event const *event = animation->get_keyframe_event(event_index);
			real r_key_time = event->frame_index;

			if (r_key_time >= min_time && r_key_time < max_time)
			{
				match_assert(THIS_FILE, 1406, event->event_type>=0 && event->event_type<k_total_animation_frame_event_types);

				SET_BIT(event_flags, event->event_type, true);

				if (callback)
				{
					s_animation_key_event key_event;

					key_event.type = _animation_event_key_frame;
					key_event.sound_or_effect_index = NONE;
					key_event.key_frame_type = event->event_type;
					key_event.frame_index = event->frame_index;
					key_event.marker_name = _string_id_unused;
					key_event.flags = 0;

					callback(user_param, r_key_time, &key_event);
				}
			}
		}
	}

	if (!TEST_BIT(playback_flags, _animation_playback_ignore_sound_events_bit))
	{
		long event_count = animation->get_total_sound_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_sound_event const *event = animation->get_sound_event(event_index);
			real r_key_time = event->frame_index;

			if (r_key_time >= min_time && r_key_time < max_time && event->sound_index != NONE)
			{
				animation_graph_sound_reference const *sound_ref = subgraph->get_sound_reference(event->sound_index);

				if (sound_ref)
				{
					long sound_tag_index = sound_ref->sound.index;

					if (sound_tag_index != NONE && callback
						&& (!TEST_BIT(sound_ref->flags, _key_event_left_arm_only_bit) || TEST_BIT(playback_flags, _animation_playback_left_arm_sounds_allowed_bit))
						&& (!TEST_BIT(sound_ref->flags, _key_event_right_arm_only_bit) || TEST_BIT(playback_flags, _animation_playback_right_arm_sounds_allowed_bit)))
					{
						bool direction_valid = true;

						if (TEST_BIT(sound_ref->flags, _key_event_forward_only_bit) && start_time > end_time)
						{
							direction_valid = false;
						}

						if (TEST_BIT(sound_ref->flags, _key_event_backwards_only_bit) && start_time < end_time)
						{
							direction_valid = false;
						}

						if (direction_valid)
						{
							s_animation_key_event key_event;

							key_event.type = _animation_event_sound_trigger;
							key_event.sound_or_effect_index = sound_tag_index;
							key_event.key_frame_type = NONE;
							key_event.frame_index = event->frame_index;
							key_event.marker_name = event->marker_name;
							key_event.flags = sound_ref->flags;

							callback(user_param, r_key_time, &key_event);
						}
					}
				}
			}
		}
	}

	if (!TEST_BIT(playback_flags, _animation_playback_ignore_effect_events_bit))
	{
		long event_count = animation->get_total_effect_events();

		for (long event_index = 0; event_index < event_count; event_index++)
		{
			s_effect_event const *event = animation->get_effect_event(event_index);
			real r_key_time = event->frame_index;

			if (r_key_time >= min_time && r_key_time < max_time && event->effect_index != NONE)
			{
				animation_graph_effect_reference const *effect_ref = subgraph->get_effect_reference(event->effect_index);

				if (effect_ref)
				{
					long effect_tag_index = effect_ref->effect.index;

					if (effect_tag_index != NONE
						&& (!TEST_BIT(effect_ref->flags, _key_event_left_arm_only_bit) || TEST_BIT(playback_flags, _animation_playback_left_arm_sounds_allowed_bit))
						&& (!TEST_BIT(effect_ref->flags, _key_event_right_arm_only_bit) || TEST_BIT(playback_flags, _animation_playback_right_arm_sounds_allowed_bit)))
					{
						bool direction_valid = true;

						if (TEST_BIT(effect_ref->flags, _key_event_forward_only_bit) && start_time > end_time)
						{
							direction_valid = false;
						}

						if (TEST_BIT(effect_ref->flags, _key_event_backwards_only_bit) && start_time < end_time)
						{
							direction_valid = false;
						}

						if (direction_valid && callback)
						{
							s_animation_key_event key_event;

							key_event.type = _animation_event_effect_trigger;
							key_event.sound_or_effect_index = effect_tag_index;
							key_event.key_frame_type = NONE;
							key_event.frame_index = event->frame_index;
							key_event.marker_name = _string_id_unused;
							key_event.flags = effect_ref->flags;

							callback(user_param, r_key_time, &key_event);
						}
					}
				}
			}
		}
	}

	return event_flags;
}
