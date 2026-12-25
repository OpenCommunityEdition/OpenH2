#ifndef __PARTICLE_PROPERTY_DEFINITIONS_H__
#define __PARTICLE_PROPERTY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"

/* ---------- forward declarations */

class c_particle_state_list;
union real_rgb_color;

/* ---------- classes */

/* A value that a function makes of one or two particle states, with a third one added to it or multiplied by it. */
class c_particle_property
{
public:
	enum e_output_modifier
	{
		_output_modifier_none = 0,
		_output_modifier_add,
		_output_modifier_multiply,
		k_output_modifier_count
	};

	c_function_definition const &get_function(void) const
	{
		return m_function;
	}

	real evaluate(c_particle_state_list const *state_list) const;
	unsigned long evaluate_color(c_particle_state_list const *state_list) const;
	void evaluate_color(c_particle_state_list const *state_list, real_rgb_color *color) const;
	unsigned long get_used_particle_states(void) const;

private:
	short m_input_index;
	short m_range_input_index;
	unsigned short m_output_modifier_type;
	short m_output_modifier_input_index;
	c_function_definition m_function;
};

#endif // __PARTICLE_PROPERTY_DEFINITIONS_H__
