/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_navigator.h"
#include "cseries/profile.h"
#include "math/random_math.h"
#include "models/model_animation_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\animations\\animation_navigator.cpp"

/* ---------- code */

c_animation2_weapon_type_definition *c_animation2_graph_navigator::find_weapon_type(string_id name) const
{
	c_animation2_graph_definition *graph = get_graph();
	long weapon_type_index = graph->rig_find_weapon_type(m_rig_index, name);

	return graph->get_weapon_type(weapon_type_index);
}

c_animation2_weapon_class_definition *c_animation2_graph_navigator::find_weapon_class(string_id name) const
{
	c_animation2_graph_definition *graph = get_graph();
	long weapon_class_index = graph->rig_find_weapon_class(m_rig_index, name);

	return graph->get_weapon_class(weapon_class_index);
}

void c_indexing_reference::internal_use_the_macros_instead_of_this_function_to_find_name(c_indexing_list_definition const *list, bool sorted, tag_block const *block, long element_size, long name_offset, string_id name, long begin_index)
{
	static profile_section profile_section_animation2_general_indexing_list_search = { "animation2_general_indexing_list_search", NONE, true };

	profile_enter(profile_section_animation2_general_indexing_list_search);

	clear();

	if (name != _string_id_invalid && ((list && sorted == true) || (!list && !sorted)))
	{
		match_assert(THIS_FILE, 0x36, block);

		if (name != _string_id_invalid && block->count > 0)
		{
			long index;
			long list_count = sorted ? list->m_elements.count : block->count;

			match_assert(THIS_FILE, 0x3c, list_count == 0 || begin_index < list_count);

			for (index = begin_index; index < list_count; index++)
			{
				long const *block_index = sorted ? list->get_element(index) : &index;

				match_assert(THIS_FILE, 0x40, block_index != NULL);

				if (*block_index != NONE)
				{
					string_id element_name = *(string_id *)((byte *)block->address + element_size * *block_index + name_offset);

					if (name == element_name)
					{
						m_offset = index;
						m_value = *block_index;
						break;
					}
				}
			}
		}
	}

	profile_exit(profile_section_animation2_general_indexing_list_search);
}

c_indexing_reference::c_indexing_reference()
{
	clear();
}

void c_indexing_reference::clear()
{
	m_offset = NONE;
	m_value = NONE;
}

animation_aiming_screen_bounds *c_animation2_impulse_navigator::get_blend_screen(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon) const
{
	c_animation2_graph_definition *graph;
	animation_aiming_screen_bounds *blend_screen = NULL;

	navigator->get_graph_classes(&graph, NULL);

	long blend_screen_index = graph->impulse_get_blend_screen(get_impulse_index(), weapon);

	if (blend_screen_index != NONE)
	{
		blend_screen = graph->get_blend_screen(blend_screen_index);
	}

	return blend_screen;
}

void c_animation2_impulse_navigator::get_blend_screen_node_orientations(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon, real yaw, real pitch, real_orientation *node_orientations) const
{
	animation_aiming_screen_bounds *blend_screen = get_blend_screen(navigator, weapon);
	c_animation2_rig_definition *rig;

	navigator->get_graph_classes(NULL, &rig);
	rig->animation_get_blend_screen_node_orientations(m_animation_index, yaw, pitch, blend_screen, node_orientations);
}

void c_animation2_impulse_navigator::get_node_orientations(c_animation2_graph_navigator const *navigator, render_model_definition const *render_model, real scale, real_orientation *node_orientations) const
{
	c_animation2_rig_definition *rig;

	navigator->get_graph_classes(NULL, &rig);
	rig->animation_get_node_orientations(m_animation_index, m_frame_time, scale, render_model, node_orientations);
}

real c_animation2_graph_navigator::predict_frame_duration_to_goal() const
{
	return 1.0f;
}

bool c_animation2_graph_navigator::internal_set_validated_goal(bool set_mode, bool default_mode, string_id mode_name, bool set_state, bool default_state, string_id state_name, bool use_default)
{
	match_assert(THIS_FILE, 0xb6, set_mode || set_state);

	bool result = false;
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;
	long mode_index;
	long state_index;

	get_graph_classes(&graph, &rig);

	if (set_mode)
	{
		if (default_mode)
		{
			mode_name = rig->m_default_mode_name;
		}

		mode_index = graph->rig_find_mode(m_rig_index, mode_name);

		if (default_mode && mode_index == NONE)
		{
			c_animation2_mode_definition *mode = graph->get_mode(0);

			mode_index = 0;
			mode_name = mode->m_name;
			match_assert(THIS_FILE, 0xcd, rig->m_mode_list.m_elements.count > 0);
		}
	}
	else
	{
		mode_name = m_goal_mode_name;
		mode_index = graph->rig_find_mode(m_rig_index, mode_name);
	}

	if (mode_index != NONE)
	{
		if (set_state)
		{
			if (default_state)
			{
				state_name = graph->m_default_state_name;
			}

			state_index = graph->mode_find_state(mode_index, state_name);
		}
		else
		{
			state_index = graph->mode_find_state(mode_index, m_goal_state_name);
			state_name = m_goal_state_name;
		}

		if (state_index == NONE && (use_default || default_state))
		{
			state_name = graph->m_default_state_name;
			state_index = graph->mode_find_state(mode_index, state_name);

			if (state_index == NONE)
			{
				c_animation2_mode_definition *mode = graph->get_mode(mode_index);

				if (mode->m_state_list.m_elements.count > 0)
				{
					state_index = *graph->get_mode(mode_index)->m_state_list.get_element(0);
					c_animation2_state_definition *state = graph->get_state(state_index);
					state_name = state->m_name;
				}
			}
		}

		if (state_index != NONE)
		{
			result = true;
			m_goal_mode_name = mode_name;
			m_goal_state_name = state_name;
		}
	}

	return result;
}

bool c_animation2_graph_navigator::internal_set_goal(bool set_mode, bool default_mode, string_id mode_name, bool set_state, bool default_state, string_id state_name, bool use_default)
{
	match_assert(THIS_FILE, 0x10e, set_mode || set_state);

	bool result = false;
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;

	if (set_mode)
	{
		result = internal_set_validated_goal(set_mode, default_mode, mode_name, set_state, default_state, state_name, use_default);
	}

	if (set_state)
	{
		switch (state_name)
		{
		case _string_id_h_ping:
		case _string_id_opening:
		case _string_id_closing:
			return internal_set_validated_goal(set_mode, default_mode, mode_name, set_state, default_state, state_name, use_default);
		}
	}

	get_graph_classes(&graph, &rig);

	if (set_mode)
	{
		if (default_mode)
		{
			mode_name = rig->m_default_mode_name;
		}
	}
	else
	{
		mode_name = m_goal_mode_name;
	}

	if (set_state)
	{
		if (default_state)
		{
			state_name = graph->m_default_state_name;
		}
	}
	else
	{
		state_name = m_goal_state_name;
	}

	result = true;
	m_goal_mode_name = mode_name;
	m_goal_state_name = state_name;

	return result;
}

bool c_animation2_graph_navigator::internal_next_transition(real *out_accumulative_interpolation_duration)
{
	match_assert(THIS_FILE, 0x1bb, out_accumulative_interpolation_duration);

	bool result = false;
	real duration = 0.0f;
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;
	c_animation2_mode_definition *mode;
	c_animation2_state_definition *state;
	c_animation2_transition_definition *transition;
	long transition_index;

	get_graph_classes(&graph, &rig);
	get_stage_classes(NULL, &state, &transition);

	if (m_transition_index != NONE)
	{
		internal_jump_to_stage(transition->m_mode_name, transition->m_state_name);
		get_stage_classes(&mode, &state, NULL);

		if (mode->m_name != m_goal_mode_name || state->m_name != m_goal_state_name)
		{
			transition_index = graph->state_find_transition(m_state_index, m_goal_mode_name, m_goal_state_name);

			if (transition_index == NONE)
			{
				if (state->m_name != graph->m_default_state_name)
				{
					transition_index = graph->state_find_transition(m_state_index, mode->m_name, graph->m_default_state_name);
					duration = MAX(duration, mode->m_interpolation_duration);
				}
				else
				{
					match_assert(THIS_FILE, 0x1e0, state->m_name != graph->m_default_state_name);
					transition_index = graph->state_find_transition(m_state_index, m_goal_mode_name, graph->m_default_state_name);
					duration = MAX(duration, rig->m_default_interpolation_duration);
				}
			}

			if (transition_index != NONE)
			{
				c_animation2_transition_definition *new_transition = graph->get_transition(transition_index);

				if (new_transition->m_interpolation_duration != -1.0f)
				{
					duration = new_transition->m_interpolation_duration;
				}
			}

			result = true;
		}
		else
		{
			transition_index = NONE;
			result = false;
		}

		m_transition_index = transition_index;
		*out_accumulative_interpolation_duration = MAX(*out_accumulative_interpolation_duration, duration);
		m_impulse.reset();
	}

	return result;
}

bool c_animation2_graph_navigator::next_impulse(c_animation2_weapon_navigator *weapon, string_id impulse_name, real *out_interpolation_duration)
{
	bool result = false;

	if (m_state_index != NONE)
	{
		c_animation2_graph_definition *graph = get_graph();
		real interpolation_duration = 0.0f;
		long transition_count = 0;
		long impulse_index;

		while (internal_next_transition(&interpolation_duration))
		{
			transition_count++;
		}

		if (out_interpolation_duration)
		{
			*out_interpolation_duration = interpolation_duration;
		}

		if (m_transition_index != NONE)
		{
			impulse_index = graph->transition_find_impulse(m_transition_index, impulse_name);
		}
		else
		{
			impulse_index = graph->state_find_impulse(m_state_index, impulse_name);
		}

		m_impulse.set_impulse(this, weapon, impulse_index);
	}

	return result;
}

bool c_animation2_weapon_navigator::set_weapon(c_animation2_graph_navigator const *navigator, string_id weapon_name)
{
	bool return_value = false;
	c_animation2_graph_definition *graph = navigator->get_graph();
	c_indexing_reference weapon_class;
	c_indexing_reference weapon_type = graph->mode_find_weapon_type(navigator->get_mode_index(), weapon_name);

	if (weapon_type.get_value() != NONE)
	{
		c_animation2_weapon_type_definition *weapon_type_definition = graph->get_weapon_type(weapon_type.get_value());

		weapon_class = graph->mode_find_weapon_class(navigator->get_mode_index(), weapon_type_definition->m_weapon_class_name);
		return_value = true;
		m_weapon_class = weapon_class;
		m_weapon_type = weapon_type;
	}

	return return_value;
}

void c_animation2_weapon_navigator::get_classes(c_animation2_graph_navigator const *navigator, c_animation2_weapon_class_definition **out_weapon_class, c_animation2_weapon_type_definition **out_weapon_type) const
{
	match_assert(THIS_FILE, 0x250, navigator && (out_weapon_class || out_weapon_type));

	c_animation2_graph_definition *graph = navigator->get_graph();

	if (out_weapon_type && m_weapon_type.get_value() != NONE)
	{
		*out_weapon_type = graph->get_weapon_type(m_weapon_type.get_value());
	}

	if (out_weapon_class && m_weapon_class.get_value() != NONE)
	{
		*out_weapon_class = graph->get_weapon_class(m_weapon_class.get_value());
	}
}

animation const *c_animation2_impulse_navigator::get_animation(c_animation2_graph_navigator const *navigator) const
{
	animation const *result = NULL;

	if (m_animation_index != NONE)
	{
		c_animation2_rig_definition *rig;

		navigator->get_graph_classes(NULL, &rig);

		if (rig)
		{
			result = rig->get_animation(m_animation_index);
		}
	}

	return result;
}

void c_animation2_graph_navigator::get_graph_classes(c_animation2_graph_definition **out_graph, c_animation2_rig_definition **out_rig) const
{
	c_animation2_graph_definition *graph = get_graph();

	match_assert(THIS_FILE, 0x27d, graph);

	if (out_graph)
	{
		*out_graph = graph;
	}

	if (out_rig)
	{
		*out_rig = m_rig_index != NONE ? graph->get_rig(m_rig_index) : NULL;
	}
}

void c_animation2_graph_navigator::get_stage_classes(c_animation2_mode_definition **out_mode, c_animation2_state_definition **out_state, c_animation2_transition_definition **out_transition) const
{
	c_animation2_graph_definition *graph = get_graph();

	match_assert(THIS_FILE, 0x28f, graph);

	if (out_mode)
	{
		*out_mode = m_mode_index != NONE ? graph->get_mode(m_mode_index) : NULL;
	}

	if (out_state)
	{
		*out_state = m_state_index != NONE ? graph->get_state(m_state_index) : NULL;
	}

	if (out_transition)
	{
		*out_transition = m_transition_index != NONE ? graph->get_transition(m_transition_index) : NULL;
	}
}

void c_animation2_impulse_navigator::get_classes(c_animation2_graph_navigator const *navigator, c_animation2_impulse_definition **out_impulse, animation const **out_animation) const
{
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;

	navigator->get_graph_classes(&graph, &rig);
	match_assert(THIS_FILE, 0x2ab, graph && rig);

	if (out_impulse)
	{
		*out_impulse = m_impulse_index != NONE ? graph->get_impulse(m_impulse_index) : NULL;
	}

	if (out_animation)
	{
		*out_animation = m_animation_index != NONE ? rig->get_animation(m_animation_index) : NULL;
	}
}

void c_animation2_impulse_navigator::reset()
{
	m_impulse_index = NONE;
	m_animation_index = NONE;
	m_frame_time = 0.0f;
	m_frame_step = 1.0f;
}

void c_animation2_weapon_navigator::reset()
{
	m_weapon_type.clear();
	m_weapon_class.clear();
}

void c_animation2_impulse_navigator::set_frame_time(real frame_time)
{
	m_frame_time = frame_time;
}

bool c_animation2_graph_navigator::reset_stage()
{
	m_mode_index = NONE;
	m_state_index = NONE;
	m_transition_index = NONE;
	m_goal_mode_name = _string_id_invalid;
	m_goal_state_name = _string_id_invalid;

	if (valid_graph())
	{
		c_animation2_graph_definition *graph;
		c_animation2_rig_definition *rig;

		get_graph_classes(&graph, &rig);
		m_mode_index = graph->rig_find_mode(m_rig_index, rig->m_default_mode_name);

		if (m_mode_index != NONE)
		{
			m_goal_mode_name = rig->m_default_mode_name;
			m_state_index = graph->mode_find_state(m_mode_index, graph->m_default_state_name);

			if (m_state_index != NONE)
			{
				m_goal_state_name = graph->m_default_state_name;
			}
		}
	}

	m_impulse.reset();

	return m_mode_index != NONE && m_state_index != NONE;
}

bool c_animation2_graph_navigator::reset_graph(long graph_index, bool reset)
{
	bool result = false;

	m_graph_index = NONE;
	m_rig_index = NONE;

	if (graph_index != NONE)
	{
		SET_FLAG(m_flags, 1, reset);

		c_animation2_graph_definition *graph = animation2_graph_definition_get(graph_index);

		m_graph_index = graph->m_graph_index;
		m_rig_index = graph->m_default_rig_index;
	}

	reset_stage();

	return result;
}

bool c_animation2_graph_navigator::internal_jump_to_stage(string_id mode_name, string_id state_name)
{
	bool result = false;
	c_animation2_graph_definition *graph = get_graph();
	c_animation2_mode_definition *start_mode_def = NULL;
	c_animation2_state_definition *start_state_def = NULL;
	short destination_mode_index = NONE;
	short destination_state_index = NONE;

	get_stage_classes(&start_mode_def, &start_state_def, NULL);

	if (start_mode_def && (start_mode_def->m_name == mode_name || mode_name == _string_id_invalid))
	{
		destination_mode_index = (short)get_mode_index();

		if (start_state_def && (start_state_def->m_name == state_name || state_name == _string_id_invalid))
		{
			destination_state_index = (short)get_state_index();
		}
	}

	if (destination_mode_index == NONE)
	{
		destination_mode_index = (short)graph->rig_find_mode(m_rig_index, mode_name);
	}

	if (destination_state_index == NONE && destination_mode_index != NONE)
	{
		destination_state_index = (short)graph->mode_find_state(destination_mode_index, state_name);
	}

	if (destination_state_index != NONE || (destination_state_index != NONE && destination_mode_index != NONE))
	{
		result = true;

		if (destination_mode_index != NONE)
		{
			m_mode_index = destination_mode_index;
		}

		if (destination_state_index != NONE)
		{
			m_state_index = destination_state_index;
		}

		m_transition_index = NONE;
		m_impulse.reset();
	}

	return result;
}

bool c_animation2_weapon_navigator::sync_with_mode(c_animation2_graph_navigator const *navigator)
{
	bool result = false;
	c_animation2_graph_definition *graph = navigator->get_graph();

	if (m_weapon_type.get_value() != NONE)
	{
		c_animation2_weapon_type_definition *weapon_type = graph->get_weapon_type(m_weapon_type.get_value());

		result = set_weapon(navigator, weapon_type->m_name);
	}

	return result;
}

bool c_animation2_impulse_navigator::set_impulse(c_animation2_graph_navigator *navigator, c_animation2_weapon_navigator const *weapon, long impulse_index)
{
	bool result = false;

	m_impulse_index = impulse_index;

	if (m_impulse_index != NONE)
	{
		result = set_animation_from_weapon(navigator, weapon);
	}

	return result;
}

bool c_animation2_impulse_navigator::find_animation(c_animation2_graph_navigator *navigator, string_id animation_name)
{
	match_assert(THIS_FILE, 0x383, navigator);
	match_assert(THIS_FILE, 0x384, (animation_name != _string_id_invalid) && (animation_name != _string_id_empty_string));

	bool result = false;
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;

	navigator->get_graph_classes(&graph, &rig);

	long animation_index = rig->find_animation(animation_name);

	if (animation_index != NONE)
	{
		result = true;
		m_impulse_index = NONE;
		m_animation_index = animation_index;
	}

	return result;
}

bool c_animation2_graph_navigator::find_parallel_impulse(c_animation2_impulse_navigator *impulse_navigator, c_animation2_weapon_navigator const *weapon, string_id impulse_name)
{
	bool result = false;

	if (impulse_name != _string_id_invalid && impulse_name != _string_id_empty_string)
	{
		c_animation2_graph_definition *graph = get_graph();

		match_assert(THIS_FILE, 0x3a0, graph);

		short impulse_index = (short)graph->mode_find_parallel_impulse(get_mode_index(), impulse_name);

		if (impulse_index == NONE)
		{
			impulse_index = (short)graph->rig_find_parallel_impulse(get_rig_index(), impulse_name);
		}

		if (impulse_index != NONE)
		{
			result = true;

			if (impulse_navigator)
			{
				impulse_navigator->set_impulse(this, weapon, impulse_index);
			}
		}
	}

	return result;
}

bool c_animation2_graph_navigator::update_impulse_navigator(c_animation2_impulse_navigator *impulse_navigator, c_animation2_weapon_navigator const *const weapon)
{
	match_assert(THIS_FILE, 0x3e6, impulse_navigator);

	bool result = false;
	c_animation2_impulse_definition *impulse = impulse_navigator->get_impulse(this);

	if (impulse && TEST_FLAG(impulse->m_flags, _impulse_parallel_impulse_bit))
	{
		if (!TEST_FLAG(impulse->m_flags, _impulse_modeless_bit))
		{
			result = find_parallel_impulse(impulse_navigator, weapon, impulse->m_name);
		}
		else
		{
			result = true;
		}
	}

	if (!result)
	{
		impulse_navigator->reset();
	}

	return result;
}

void c_animation2_impulse_navigator::set_animation(c_animation2_graph_navigator const *navigator, long animation_index)
{
	m_animation_index = animation_index;

	if (navigator && animation_index != NONE)
	{
		c_animation2_rig_definition *rig;

		navigator->get_graph_classes(NULL, &rig);

		if (rig && animation_index != NONE)
		{
			animation const *animation = rig->get_animation(animation_index);

			if (animation && animation->pad >= 0)
			{
				long max_frame = MIN(animation->pad, animation->frame_count - 1);

				if (max_frame > 0)
				{
					m_frame_time = (real)random_range(0, (short)max_frame);
				}
			}
		}
	}
}

bool c_animation2_impulse_navigator::set_animation_from_weapon(c_animation2_graph_navigator const *navigator, c_animation2_weapon_navigator const *weapon)
{
	bool success = false;
	c_animation2_impulse_definition *impulse = get_impulse(navigator);

	m_animation_index = NONE;
	m_frame_time = 0.0f;

	if (impulse && impulse->m_type_animation != 3 && impulse->m_type_animation != NONE)
	{
		success = true;
		m_animation_index = impulse->get_animation_index(weapon);
		set_animation(navigator, m_animation_index);
	}

	return success;
}

c_animation2_impulse_definition *c_animation2_impulse_navigator::get_impulse(c_animation2_graph_navigator const *navigator) const
{
	c_animation2_impulse_definition *impulse = NULL;
	c_animation2_graph_definition *graph = navigator->get_graph();

	match_assert(THIS_FILE, 0x42d, graph);

	impulse = graph->get_impulse(m_impulse_index);

	return impulse;
}
