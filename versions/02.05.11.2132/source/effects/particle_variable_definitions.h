#ifndef __PARTICLE_VARIABLE_DEFINITIONS_H__
#define __PARTICLE_VARIABLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_system;

/* ---------- classes */

/* A named value that a function makes of the state of a particle or its system. The properties take these as their input. */
class c_particle_variable_definition
{
public:
	enum
	{
		k_max_variables = 16
	};

	enum
	{
		_variable_input_particle_age = 0,
		_variable_input_particle_emission_time,
		_variable_input_particle_random_seed_1,
		_variable_input_particle_random_seed_2,
		_variable_input_system_age,
		_variable_input_system_random_seed_1,
		_variable_input_system_random_seed_2,
		_variable_input_system_lod,
		_variable_input_game_time,
		_variable_input_effect_scale_a,
		_variable_input_effect_scale_b,
		k_variable_input_count
	};

	enum
	{
		_variable_threshold_bit = 0,
		k_variable_flag_count
	};

	real calculate(c_particle_system const *system, c_particle const *particle, real const *variables, unsigned long variable_count) const;

#ifdef TAG_BUILD
	static char *format_proc(long tag_index, tag_block *block, long element_index, char *string);
#endif

private:
	string_id m_name;
	unsigned long m_flags;
	unsigned short m_input_type;
	unsigned short m_pad;
	real m_threshold;
	string_id m_input_name;
	c_function_definition m_function;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition particle_variable_block;
#endif

#endif // __PARTICLE_VARIABLE_DEFINITIONS_H__
