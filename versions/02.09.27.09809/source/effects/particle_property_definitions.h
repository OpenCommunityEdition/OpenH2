#ifndef __PARTICLE_PROPERTY_DEFINITIONS_H__
#define __PARTICLE_PROPERTY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#ifdef TAG_BUILD
#include "effects/particle_states.h"
#include "math/real_math.h"
#endif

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

#ifdef TAG_BUILD
	c_function_definition &get_function(void)
	{
		return m_function;
	}

	unsigned short get_output_modifier_type(void) const
	{
		return m_output_modifier_type;
	}

	void set_input_index(short input_index)
	{
		m_input_index = input_index;
	}

	void set_range_input_index(short range_input_index)
	{
		m_range_input_index = range_input_index;
	}

	void set_output_modifier(unsigned short output_modifier_type, short output_modifier_input_index)
	{
		m_output_modifier_type = output_modifier_type;
		m_output_modifier_input_index = output_modifier_input_index;
	}

	void duplicate(c_particle_property const *property)
	{
		m_input_index = property->m_input_index;
		m_range_input_index = property->m_range_input_index;
		m_output_modifier_input_index = property->m_output_modifier_input_index;
		m_output_modifier_type = property->m_output_modifier_type;
		m_function.duplicate(&property->m_function);
	}

	void postprocess(bool scalar);
	bool same_for_all_particles(void) const;
#endif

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

#ifdef TAG_BUILD

static void particle_property_set_default(c_particle_property *property, long input_index, long range_input_index, long function_type, real range_min, real range_max)
{
	property->set_input_index((short)input_index);
	property->set_range_input_index((short)range_input_index);
	property->get_function().set_ranged(!realcmp(range_min, range_max) && function_type != c_function_definition::_function_type_identity);
	property->get_function().set_function_type((unsigned char)function_type);
	property->get_function().set_clamp_range_min(range_min);
	property->get_function().set_clamp_range_max(range_max);
}

static void particle_property_set_constant(c_particle_property *property, long input_index, long range_input_index, real range_min, real range_max)
{
	property->set_input_index((short)input_index);
	property->set_range_input_index((short)range_input_index);
	property->get_function().set_function_type(c_function_definition::_function_type_constant);
	property->get_function().set_ranged(!realcmp(range_min, range_max));
	property->get_function().set_clamp_range_min(range_min);
	property->get_function().set_clamp_range_max(range_max);
}

#endif

#endif // __PARTICLE_PROPERTY_DEFINITIONS_H__
