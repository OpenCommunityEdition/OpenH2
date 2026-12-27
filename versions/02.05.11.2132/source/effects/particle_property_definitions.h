#ifndef __PARTICLE_PROPERTY_DEFINITIONS_H__
#define __PARTICLE_PROPERTY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"

/* ---------- forward declarations */

union real_rgb_color;

/* ---------- classes */

/* A value that a function makes of one or two variables, with a third one added to it or multiplied by it. */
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

	real evaluate(real const *variables) const;
	unsigned long evaluate_color(real const *variables) const;
	void evaluate_color(real const *variables, real_rgb_color *color) const;

#ifdef TAG_BUILD
	static bool postprocess(long tag_index, void *element, bool for_editing);
#endif

private:
	short m_input_index;
	short m_range_input_index;
	unsigned short m_output_modifier_type;
	short m_output_modifier_input_index;
	c_function_definition m_function;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_struct_definition particle_property_scalar_struct;
extern tag_struct_definition particle_property_color_struct;
#endif

#endif // __PARTICLE_PROPERTY_DEFINITIONS_H__
