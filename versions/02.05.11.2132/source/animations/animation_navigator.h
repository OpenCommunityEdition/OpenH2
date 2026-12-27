#ifndef __ANIMATION_NAVIGATOR_H__
#define __ANIMATION_NAVIGATOR_H__
#pragma once

/* ---------- headers */

#include "animations/animation_graph_definitions.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "tag_files/string_ids.h"
#include "cache/cache_files.h"

/* ---------- forward declarations */

class c_animation2_graph_navigator;
struct animation_aiming_screen_bounds;
struct real_orientation;
struct render_model_definition;

/* ---------- classes */

/* Which weapon type and weapon class of the graph a unit holds. */
class c_animation2_weapon_navigator
{
public:
	void reset();
	bool set_weapon(c_animation2_graph_navigator const *navigator, string_id weapon_name);
	void get_classes(c_animation2_graph_navigator const *navigator, c_animation2_weapon_class_definition **out_weapon_class, c_animation2_weapon_type_definition **out_weapon_type) const;
	bool sync_with_mode(c_animation2_graph_navigator const *navigator);

	bool valid()
	{
		return m_weapon_type.get_value() != NONE && m_weapon_class.get_value() != NONE;
	}

	c_indexing_reference m_weapon_type;
	c_indexing_reference m_weapon_class;
};

/* An impulse of the graph with the animation that it plays. */
class c_animation2_impulse_navigator
{
public:
	void reset();
	void set_frame_time(real frame_time);
	void set_animation(c_animation2_graph_navigator const *navigator, long animation_index);
	bool set_impulse(c_animation2_graph_navigator *navigator, c_animation2_weapon_navigator const *weapon, long impulse_index);
	bool find_animation(c_animation2_graph_navigator *navigator, string_id animation_name);
	bool set_animation_from_weapon(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon);
	void get_classes(c_animation2_graph_navigator const *navigator, c_animation2_impulse_definition **out_impulse, animation const **out_animation) const;
	animation const *get_animation(c_animation2_graph_navigator const *navigator) const;
	c_animation2_impulse_definition *get_impulse(c_animation2_graph_navigator const *navigator) const;
	animation_aiming_screen_bounds *get_blend_screen(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon) const;
	void get_blend_screen_node_orientations(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon, real yaw, real pitch, real_orientation *node_orientations) const;
	void get_node_orientations(c_animation2_graph_navigator const *navigator, render_model_definition const *render_model, real scale, real_orientation *node_orientations) const;

	bool valid() const
	{
		return m_animation_index != NONE;
	}

	bool update_on_weapon_navigator_change(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon)
	{
		return set_animation_from_weapon(navigator, weapon);
	}

	string_id get_impulse_name(c_animation2_graph_navigator const *navigator)
	{
		return m_impulse_index != NONE ? get_impulse(navigator)->m_name : _string_id_invalid;
	}

	long get_impulse_index() const
	{
		return m_impulse_index;
	}

	long get_animation_index() const
	{
		return m_animation_index;
	}

	void force_animation(long animation_index)
	{
		m_animation_index = animation_index;
	}

	real get_frame_time() const
	{
		return m_frame_time;
	}

	long get_frame_index() const
	{
		return real_to_long_chop(m_frame_time);
	}

	void incriment_frame_time()
	{
		set_frame_time(m_frame_time + 1.0f);
	}

	real get_frame_step() const
	{
		return m_frame_step;
	}

private:
	long m_impulse_index;
	long m_animation_index;
	real m_frame_time;
	real m_frame_step;
};

/* Walks an animation graph from the current stage, a mode with a state, to a goal. */
class c_animation2_graph_navigator
{
public:
	bool reset_graph(long graph_index, bool reset);
	bool reset_stage();
	bool next_impulse(c_animation2_weapon_navigator *weapon, string_id impulse_name, real *out_interpolation_duration);
	bool find_parallel_impulse(c_animation2_impulse_navigator *impulse_navigator, c_animation2_weapon_navigator const *weapon, string_id impulse_name);
	bool update_impulse_navigator(c_animation2_impulse_navigator *impulse_navigator, c_animation2_weapon_navigator const *const weapon);
	real predict_frame_duration_to_goal() const;
	c_animation2_weapon_type_definition *find_weapon_type(string_id name) const;
	c_animation2_weapon_class_definition *find_weapon_class(string_id name) const;
	void get_graph_classes(c_animation2_graph_definition **out_graph, c_animation2_rig_definition **out_rig) const;
	void get_stage_classes(c_animation2_mode_definition **out_mode, c_animation2_state_definition **out_state, c_animation2_transition_definition **out_transition) const;

	bool valid() const
	{
		return valid_graph() && m_impulse.valid();
	}

	bool valid_graph() const
	{
		return m_graph_index != NONE && m_rig_index != NONE;
	}

	c_animation2_graph_definition *get_graph() const
	{
		return animation2_graph_definition_get(m_graph_index);
	}

	long get_graph_tag_index() const
	{
		return m_graph_index;
	}

	long get_rig_index() const
	{
		return m_rig_index;
	}

	long get_mode_index() const
	{
		return m_mode_index;
	}

	long get_state_index() const
	{
		return m_state_index;
	}

	string_id get_mode_name() const
	{
		return m_goal_mode_name;
	}

	string_id get_state_name() const
	{
		return m_goal_state_name;
	}

	bool has_mode(string_id mode_name) const
	{
		return get_graph()->rig_find_mode(m_rig_index, mode_name) != NONE;
	}

	bool mode_has_state(string_id state_name) const
	{
		return get_graph()->mode_find_state(m_mode_index, state_name) != NONE;
	}

	bool set_goal_mode(string_id mode_name, bool use_default)
	{
		return internal_set_goal(true, false, mode_name, false, false, _string_id_invalid, use_default);
	}

	bool set_goal_state(string_id state_name, bool use_default)
	{
		return internal_set_goal(false, false, _string_id_invalid, true, false, state_name, use_default);
	}

	bool jump_to_goal()
	{
		return internal_jump_to_stage(m_goal_mode_name, m_goal_state_name);
	}

	animation const *get_animation() const
	{
		return m_impulse.get_animation(this);
	}

	long get_animation_index() const
	{
		return m_impulse.get_animation_index();
	}

	bool valid_impulse() const
	{
		return valid();
	}

	long get_frame_index() const
	{
		return real_to_long_chop(get_frame_time());
	}

	void get_node_orientations(render_model_definition const *render_model, real scale, real_orientation *node_orientations) const
	{
		m_impulse.get_node_orientations(this, render_model, scale, node_orientations);
	}

	real get_frame_time() const
	{
		real frame_time = m_impulse.get_frame_time();

		return frame_time = clip_frame_time_and_warn(frame_time);
	}

	void set_frame_time(real frame_time)
	{
		frame_time = clip_frame_time_and_warn(frame_time);
		m_impulse.set_frame_time(frame_time);
	}

	real clip_frame_time_and_warn(real frame_time) const
	{
		if (frame_time != 0.0f)
		{
			animation const *animation = get_animation();

			if (animation && (frame_time < 0.0f || frame_time > animation->frame_count - 1))
			{
				error(_error_silent, "frame time out of bounds");
				frame_time = PIN(frame_time, 0.0f, animation->frame_count - 1);
			}
		}

		return frame_time;
	}

	unsigned long m_flags;
	c_animation2_impulse_navigator m_impulse;
	real m_interpolation_time;
	real m_interpolation_duration;

private:
	bool internal_set_validated_goal(bool set_mode, bool default_mode, string_id mode_name, bool set_state, bool default_state, string_id state_name, bool use_default);
	bool internal_set_goal(bool set_mode, bool default_mode, string_id mode_name, bool set_state, bool default_state, string_id state_name, bool use_default);
	bool internal_next_transition(real *out_accumulative_interpolation_duration);
	bool internal_jump_to_stage(string_id mode_name, string_id state_name);

	string_id m_goal_mode_name;
	string_id m_goal_state_name;
	long m_graph_index;
	long m_rig_index;
	long m_mode_index;
	long m_state_index;
	long m_transition_index;
};

#endif // __ANIMATION_NAVIGATOR_H__
