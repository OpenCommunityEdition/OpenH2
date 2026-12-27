#ifndef __FUNCTION_EDITOR_DEFINITIONS_H__
#define __FUNCTION_EDITOR_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* the fields beside a function that say what goes into it; the editor finds them by their ids */
enum e_function_parameter
{
	_function_parameter_input = 0,
	_function_parameter_range,
	_function_parameter_output_modifier,
	_function_parameter_output_modifier_input,
	k_function_parameter_count
};

/* s_function_value_definition.type */
enum
{
	_function_value_block_index = 0,
	_function_value_enum,
	_function_value_string = 3
};

/* ---------- forward declarations */

struct tag_block_definition;
struct tag_field;

/* ---------- types */

/* what can be chosen for a parameter */
struct s_function_value_definition
{
	long type;                                    /* _function_value_... */
	void const *definition;                       /* an enum_definition or a tag_block */
};

/* a field that has nothing to do with the function, but is shown beside it */
struct s_function_miscellaneous_value_definition
{
	tag_field const *field;
	void const *address;
};

/* ---------- classes */

/* How an editor shows the fields around a function. The custom field of a function has a pointer to one of these. */
class c_function_editor_definition
{
public:
	virtual void initialize(void) = 0;
	virtual bool function_parameter_valid(long tag_index, c_function_definition *function, e_function_parameter parameter) = 0;
	virtual bool set_function_parameter_value_index(c_function_definition *function, e_function_parameter parameter, wchar_t const *parameter_string, long value_index) = 0;
	virtual bool get_function_parameter_value_index(long tag_index, c_function_definition *function, e_function_parameter parameter, wchar_t *out_parameter_string, long out_parameter_string_size, long *out_value_index) = 0;
	virtual bool get_parameter_definition(long tag_index, c_function_definition *function, e_function_parameter parameter, s_function_value_definition *out_function_definition) = 0;
	virtual bool get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters) = 0;
	virtual long get_miscellaneous_parameter_count(c_function_definition *function) = 0;
	virtual bool get_miscellaneous_parameter_definition(c_function_definition *function, long parameter_index, s_function_miscellaneous_value_definition *out_misc_value_definition) = 0;
	virtual bool get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types) = 0;
};

/* a function without parameters */
class c_function_default_editor : public c_function_editor_definition
{
public:
	virtual void initialize(void);
	virtual bool function_parameter_valid(long tag_index, c_function_definition *function, e_function_parameter parameter);
	virtual bool set_function_parameter_value_index(c_function_definition *function, e_function_parameter parameter, wchar_t const *parameter_string, long value_index);
	virtual bool get_function_parameter_value_index(long tag_index, c_function_definition *function, e_function_parameter parameter, wchar_t *out_parameter_string, long out_parameter_string_size, long *out_value_index);
	virtual bool get_parameter_definition(long tag_index, c_function_definition *function, e_function_parameter parameter, s_function_value_definition *out_function_definition);
	virtual bool get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters);
	virtual long get_miscellaneous_parameter_count(c_function_definition *function);
	virtual bool get_miscellaneous_parameter_definition(c_function_definition *function, long parameter_index, s_function_miscellaneous_value_definition *out_misc_value_definition);
	virtual bool get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types);
};

/* a function in a block whose other fields are its parameters */
class c_function_default_editor_base : public c_function_editor_definition
{
public:
	c_function_default_editor_base(tag_block_definition const *block_definition)
	{
		m_block_definition = block_definition;
		m_valid_parameters = 0;
	}

	virtual void initialize(void);
	virtual bool function_parameter_valid(long tag_index, c_function_definition *function, e_function_parameter parameter);
	virtual bool set_function_parameter_value_index(c_function_definition *function, e_function_parameter parameter, wchar_t const *parameter_string, long value_index);
	virtual bool get_function_parameter_value_index(long tag_index, c_function_definition *function, e_function_parameter parameter, wchar_t *out_parameter_string, long out_parameter_string_size, long *out_value_index);
	virtual bool get_parameter_definition(long tag_index, c_function_definition *function, e_function_parameter parameter, s_function_value_definition *out_function_definition);
	virtual bool get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters);
	virtual long get_miscellaneous_parameter_count(c_function_definition *function);
	virtual bool get_miscellaneous_parameter_definition(c_function_definition *function, long parameter_index, s_function_miscellaneous_value_definition *out_misc_value_definition);

protected:
	tag_block_definition const *m_block_definition;
	tag_field const *m_editor_field;
	tag_field const *m_parameter_fields[k_function_parameter_count];
	long m_parameter_offsets[k_function_parameter_count];             /* from the function */
	long m_block_offset;
	long m_miscellaneous_parameter_count;
	unsigned long m_valid_parameters;
};

class c_function_default_scalar_editor : public c_function_default_editor_base
{
public:
	c_function_default_scalar_editor(tag_block_definition const *block_definition);

	virtual bool get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types);
};

/* a scalar function whose other fields are not shown as its parameters; the name of the class is not known */
class c_function_default_scalar_editor_misc_parameters_only : public c_function_default_scalar_editor
{
public:
	c_function_default_scalar_editor_misc_parameters_only(tag_block_definition const *block_definition);

	virtual bool get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters);
};

class c_function_default_color_editor : public c_function_default_editor_base
{
public:
	c_function_default_color_editor(tag_block_definition const *block_definition);

	virtual bool get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types);
};

/* ---------- globals */

extern c_function_default_editor g_default_function_editor;

#endif // __FUNCTION_EDITOR_DEFINITIONS_H__
