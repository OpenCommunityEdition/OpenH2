/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_tag_information.h"
#include "editor/function_editor_definitions.h"
#include "tag_files/tag_group_template_definitions.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\function_tag_information.cpp";

/* ---------- classes */

/* a field that the editor of a function shows; its address does not depend on the element of a block */
class c_function_field_information : public field_information
{
public:
	c_function_field_information(s_function_miscellaneous_value_definition const& value_definition, tag_information* tag_info) :
		field_information(NULL, value_definition.field, NONE, tag_field_size(value_definition.field), const_cast<void*>(value_definition.address), tag_info)
	{
	}

	virtual void reset_address(void* element_address)
	{
	}
};

/* ---------- code */

c_function_tag_information::c_function_tag_information(c_function_editor_definition* function_editor, c_function_definition* function) :
	m_function_editor(function_editor),
	m_function(function)
{
	s_tag_template_parameter function_parameter;

	tag_template_build_function_parameter("", m_function_editor, &function_parameter);
	m_function_field.name = "function";
	m_function_field.id = function_parameter.id;
	m_function_field.type = static_cast<e_field_type>(function_parameter.type);
	m_function_field.definition = function_parameter.definition;
}

bool c_function_tag_information::create_tag_fields_recursive(block_information* parent_field, field_information** first_created_field, tag_field* fields, void* address)
{
	bool result = true;
	field_information** next_field_info = first_created_field;

	m_function_editor->initialize();

	s_function_miscellaneous_value_definition fake_function_parameter;

	fake_function_parameter.field = &m_function_field;
	fake_function_parameter.address = m_function;

	field_information* function_field_info = match_debug_new(60) c_function_field_information(fake_function_parameter, this);

	*next_field_info = function_field_info;
	next_field_info = &function_field_info->next_field;

	long parameter_count = m_function_editor->get_miscellaneous_parameter_count(m_function);

	for (long parameter_index = 0; parameter_index < parameter_count; parameter_index++)
	{
		s_function_miscellaneous_value_definition misc_value;

		if (m_function_editor->get_miscellaneous_parameter_definition(m_function, parameter_index, &misc_value))
		{
			field_information* misc_field_info = match_debug_new(73) c_function_field_information(misc_value, this);

			*next_field_info = misc_field_info;
			next_field_info = &misc_field_info->next_field;
		}
	}

	return result;
}
