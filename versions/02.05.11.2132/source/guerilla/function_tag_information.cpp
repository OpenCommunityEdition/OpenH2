/* ---------- headers */

#include "stdafx.h"
#include "editor/function_editor_definitions.h"
#include "guerilla/function_tag_information.h"
#include "math/function_definitions.h"
#include "tag_files/tag_group_template_definitions.h"

/* ---------- classes */

/* a field whose address does not depend on a block */
class c_function_field_information : public field_information
{
public:
	c_function_field_information(s_function_miscellaneous_value_definition const &definition, tag_information *tag) :
		field_information(NULL, definition.field, NONE, tag_field_size(definition.field), const_cast<void *>(definition.address), tag)
	{
	}

	virtual void reset_address(void *element_address);
};

/* ---------- code */

c_function_tag_information::c_function_tag_information(c_function_editor_definition *function_editor, c_function_definition *function) :
	m_function_editor(function_editor),
	m_function(function)
{
	s_tag_template_parameter parameter;

	tag_template_build_function_parameter("", function_editor, &parameter);
	m_function_field.name = "function";
	m_function_field.id = parameter.id;
	m_function_field.type = parameter.type;
	m_function_field.definition = parameter.definition;
}

bool c_function_tag_information::create_tag_fields_recursive(block_information *parent_field, field_information **first_created_field, tag_field *fields, void *address)
{
	field_information **next_field;
	long parameter_count;
	long parameter_index;

	m_function_editor->initialize();

	s_function_miscellaneous_value_definition fake_function_parameter = { &m_function_field, m_function };

	*first_created_field = new c_function_field_information(fake_function_parameter, this);
	next_field = &(*first_created_field)->next_field;

	parameter_count = m_function_editor->get_miscellaneous_parameter_count(tag_index, m_function);
	for (parameter_index = 0; parameter_index < parameter_count; parameter_index++)
	{
		s_function_miscellaneous_value_definition definition;

		if (m_function_editor->get_miscellaneous_parameter_definition(tag_index, m_function, parameter_index, &definition))
		{
			*next_field = new c_function_field_information(definition, this);
			next_field = &(*next_field)->next_field;
		}
	}

	return true;
}

void c_function_field_information::reset_address(void *element_address)
{
}
