#ifndef __SOUND_EFFECT_TEMPLATE_DEFINITIONS_H__
#define __SOUND_EFFECT_TEMPLATE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* The templates of the sound effects as the tag files have them. The name of this file is inferred. */

/* ---------- constants */

enum e_sound_effect_template_parameter_type
{
	_sound_effect_template_parameter_type_integer = 0,
	_sound_effect_template_parameter_type_real,
	_sound_effect_template_parameter_type_filter_type,
	k_number_of_sound_effect_template_parameter_types
};

enum e_sound_effect_template_parameter_flags
{
	_sound_effect_template_parameter_expose_as_function_bit = 0,
	k_number_of_sound_effect_template_parameter_flags
};

/* ---------- types */

struct s_sound_effect_override_parameter
{
	string_id name;
	string_id input;
	string_id range;
	real time_period;
	long integer_value;
	real real_value;
	c_function_definition function_value;
};

struct s_sound_effect_override_collection
{
	string_id sfx_category_name;
	tag_block overrides;                          /* s_sound_effect_override_parameter */
};

struct s_sound_effect_template_parameter_definition
{
	string_id name;
	c_enum<e_sound_effect_template_parameter_type, short, 0, k_number_of_sound_effect_template_parameter_types> type;
	c_flags_no_init<e_sound_effect_template_parameter_flags, unsigned short, k_number_of_sound_effect_template_parameter_flags> flags;
	long hardware_offset;
	long default_integer_value;
	real default_real_value;
	c_function_definition default_function;
	real minimum_real_value;
	real maximum_real_value;
};

struct s_sound_effect_template_sound_input_definition
{
	string_id dsp_effect_name;
	c_function_definition low_frequency_sound;
	real time_period;
};

/* The template of version 0, now an element of the collection. */
struct s_sound_effect_template_definition
{
	string_id effect_name;
	tag_data explanation;
	unsigned long flags;
	short unknown1c;
	short unknown1e;
	tag_block parameters;                         /* s_sound_effect_template_parameter_definition */
};

struct s_sound_effect_template_collection
{
	tag_block templates;                          /* s_sound_effect_template_definition */
	string_id input_effect_name;
	tag_block additional_sound_inputs;            /* s_sound_effect_template_sound_input_definition */
	tag_block platform_templates;                 /* s_platform_sound_effect_template_collection */
};

#endif // __SOUND_EFFECT_TEMPLATE_DEFINITIONS_H__
