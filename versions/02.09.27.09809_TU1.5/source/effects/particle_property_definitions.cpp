/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_property_definitions.h"
#include "effects/particle_states.h"
#include "math/color_math.h"

/* ---------- public code */

real c_particle_property::evaluate(c_particle_state_list const *state_list) const
{
#ifdef DEBUG
	/* a state that is not needed may not be up to date, which get_state_value would complain about */
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);
#else
	real result = m_function.evaluate(state_list->get_state_value(m_input_index), state_list->get_state_value(m_range_input_index));
#endif

	result = m_function.map_to_output_range(result);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	return result;
}

unsigned long c_particle_property::evaluate_color(c_particle_state_list const *state_list) const
{
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	return m_function.evaluate_color(result);
}

void c_particle_property::evaluate_color(c_particle_state_list const *state_list, real_rgb_color *color) const
{
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	m_function.evaluate_color(result, color);
}

unsigned long c_particle_property::get_used_particle_states(void) const
{
	unsigned long used_states = m_function.get_function_type() != c_function_definition::_function_type_constant ? FLAG(m_input_index) : 0;

	if (m_function.get_ranged())
	{
		SET_BIT(used_states, m_range_input_index, true);
	}

	if (m_output_modifier_type != _output_modifier_none)
	{
		SET_BIT(used_states, m_output_modifier_input_index, true);
	}

	return used_states;
}
