/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "math/function_definitions.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "toolbox/tag_helpers.h"
#include "architect/h2alang/h2alang.h"
#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\editor\\function_editor_definitions.cpp"

/* the ids of the custom fields in front of a function */
enum
{
	_function_editor_field_id = 'fned',
	_function_miscellaneous_parameter_field_id = 'fn**'
};

/* e_function_parameter */
static long const function_parameter_field_ids[k_function_parameter_count] =
{
	'fnin',
	'fnir',
	'fnop',
	'fnom'
};

/* ---------- prototypes */

/* tag_group_editing.cpp */

/* ---------- globals */

c_function_default_editor g_default_function_editor;

/* ---------- public code */

void c_function_default_editor_base::initialize(void)
{
	m_valid_parameters = 0;
	m_miscellaneous_parameter_count = 0;
	csmemset(m_parameter_offsets, NONE, sizeof(m_parameter_offsets));
	csmemset(m_parameter_fields, 0, sizeof(m_parameter_fields));

	/* the fields are scanned at address 1, since NULL is not an address */
	void const *base_address = (void const *)1;
	long function_offset = NONE;
	c_tag_field_scanner parameter_scanner(m_block_definition->current_field_set->field_ptr, base_address);

	parameter_scanner.add_all_scan_types();
	parameter_scanner.set_scan_flags(FLAG(_tag_field_scan_structs_bit));

	while (parameter_scanner.next())
	{
		if (parameter_scanner.id() == _function_editor_field_id)
		{
			m_editor_field = parameter_scanner.field();
		}
		else if (parameter_scanner.definition() == &mapping_function && parameter_scanner.type() == _field_struct)
		{
			match_assert(THIS_FILE, 62, function_offset==NONE);
			function_offset = pointer_difference(base_address, parameter_scanner.address());
		}
		else
		{
			long parameter = std::find(function_parameter_field_ids, function_parameter_field_ids + k_function_parameter_count, parameter_scanner.id()) - function_parameter_field_ids;

			if (IN_RANGE(parameter, 0, k_function_parameter_count - 1))
			{
				m_parameter_offsets[parameter] = pointer_difference(base_address, parameter_scanner.address());
				m_parameter_fields[parameter] = parameter_scanner.field();
			}
			else if (parameter_scanner.id() == _function_miscellaneous_parameter_field_id)
			{
				m_miscellaneous_parameter_count++;
			}
		}
	}

	match_assert(THIS_FILE, 81, function_offset!=NONE);

	m_block_offset = -function_offset;

	for (long parameter = 0; parameter < k_function_parameter_count; parameter++)
	{
		SET_FLAG(m_valid_parameters, parameter, m_parameter_offsets[parameter] != NONE);
		m_parameter_offsets[parameter] -= function_offset;
	}
}

bool c_function_default_editor_base::function_parameter_valid(long tag_index, c_function_definition *function, e_function_parameter parameter)
{
	bool valid = false;
	unsigned long valid_parameters = 0;

	if (get_valid_parameters(function, &valid_parameters) && TEST_BIT(valid_parameters, parameter))
	{
		tag_field const *parameter_field = m_parameter_fields[parameter];

		if (parameter_field)
		{
			void const *address = offset_pointer(function, m_parameter_offsets[parameter]);

			switch (tag_field_get_base_type(parameter_field))
			{
			case _tag_field_type_enum:
				{
					enum_definition const *definition = (enum_definition const *)parameter_field->definition;

					valid = _tmpl_IN_RANGE<long>(tag_field_get_enum(parameter_field, address), 0, definition->count - 1);
				}
				break;
			case _tag_field_type_string:
				valid = true;
				break;
			case _tag_field_type_block_index:
			case _tag_field_type_custom_block_index:
				{
					long block_index = tag_field_get_block_index(parameter_field, address);

					if (block_index != NONE)
					{
						tag_block const *block = tag_block_index_resolve_with_reference(tag_index, parameter_field, address, NULL, NULL);

						valid = block && IN_RANGE(block_index, 0, block->count - 1);
					}
					else
					{
						valid = true;
					}
				}
				break;
			}
		}
	}

	return valid;
}

bool c_function_default_editor_base::set_function_parameter_value_index(c_function_definition *function, e_function_parameter parameter, wchar_t const *parameter_string, long value_index)
{
	bool success = false;
	unsigned long valid_parameters = 0;

	if (get_valid_parameters(function, &valid_parameters) && TEST_BIT(valid_parameters, parameter))
	{
		tag_field const *parameter_field = m_parameter_fields[parameter];
		void *address = offset_pointer(function, m_parameter_offsets[parameter]);

		match_assert(THIS_FILE, 171, parameter_field);

		switch (tag_field_get_base_type(parameter_field))
		{
		case _tag_field_type_enum:
			tag_field_set_enum(parameter_field, address, value_index);
			success = true;
			break;
		case _tag_field_type_string:
			tag_field_set_string(parameter_field, address, c_string_converter(parameter_string).get_utf8());
			success = true;
			break;
		case _tag_field_type_block_index:
		case _tag_field_type_custom_block_index:
			/* the first value is 'none' */
			tag_field_set_block_index(parameter_field, address, MAX(value_index - 1, NONE));
			success = true;
			break;
		}
	}

	return success;
}

bool c_function_default_editor_base::get_function_parameter_value_index(long tag_index, c_function_definition *function, e_function_parameter parameter, wchar_t *out_parameter_string, long out_parameter_string_size, long *out_value_index)
{
	bool success = false;
	unsigned long valid_parameters = 0;

	if (get_valid_parameters(function, &valid_parameters) && TEST_BIT(valid_parameters, parameter))
	{
		tag_field const *parameter_field = m_parameter_fields[parameter];
		void const *address = offset_pointer(function, m_parameter_offsets[parameter]);

		match_assert(THIS_FILE, 215, parameter_field);
		match_assert(THIS_FILE, 216, out_parameter_string);
		match_assert(THIS_FILE, 217, out_value_index);

		switch (parameter_field->type)
		{
		case _field_enum:
		case _field_long_enum:
			*out_value_index = tag_field_get_enum(parameter_field, address);
			csstrnzcpy(out_parameter_string, L"", out_parameter_string_size);
			success = true;
			break;
		case _field_string:
		case _field_long_string:
		case _field_string_id:
		case _field_old_string_id:
			{
				char *ascii_buf = new char[out_parameter_string_size];

				match_assert(THIS_FILE, 236, ascii_buf);
				tag_field_get_string(parameter_field, address, ascii_buf, out_parameter_string_size);
				ascii_string_to_wchar_string(ascii_buf, out_parameter_string, out_parameter_string_size);
				delete[] ascii_buf;
			}
			*out_value_index = NONE;
			success = true;
			break;
		case _field_char_block_index:
		case _field_char_block_index_custom_search:
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
			*out_value_index = tag_field_get_block_index(parameter_field, address) + 1;
			csstrnzcpy(out_parameter_string, L"", out_parameter_string_size);
			success = true;
			break;
		}
	}

	return success;
}

bool c_function_default_editor_base::get_parameter_definition(long tag_index, c_function_definition *function, e_function_parameter parameter, s_function_value_definition *out_function_definition)
{
	bool success = false;
	unsigned long valid_parameters = 0;

	if (get_valid_parameters(function, &valid_parameters) && TEST_BIT(valid_parameters, parameter))
	{
		tag_field const *parameter_field = m_parameter_fields[parameter];
		void const *address = offset_pointer(function, m_parameter_offsets[parameter]);

		match_assert(THIS_FILE, 280, parameter_field);
		match_assert(THIS_FILE, 281, out_function_definition);

		switch (parameter_field->type)
		{
		case _field_enum:
		case _field_long_enum:
			out_function_definition->type = _function_value_enum;
			out_function_definition->definition = parameter_field->definition;
			success = true;
			break;
		case _field_string:
		case _field_long_string:
		case _field_string_id:
		case _field_old_string_id:
			out_function_definition->type = _function_value_string;
			out_function_definition->definition = parameter_field->id != 'sted' ? parameter_field->definition : NULL;
			success = true;
			break;
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
			out_function_definition->type = _function_value_block_index;
			out_function_definition->definition = tag_block_index_resolve_with_reference(tag_index, parameter_field, address, NULL, NULL);
			success = true;
			break;
		}
	}

	return success;
}

bool c_function_default_editor_base::get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters)
{
	*out_valid_parameters = m_valid_parameters;

	return true;
}

long c_function_default_editor_base::get_miscellaneous_parameter_count(c_function_definition *function)
{
	return m_miscellaneous_parameter_count;
}

bool c_function_default_editor_base::get_miscellaneous_parameter_definition(c_function_definition *function, long parameter_index, s_function_miscellaneous_value_definition *out_misc_value_definition)
{
	bool success = false;

	match_assert(THIS_FILE, 344, out_misc_value_definition);

	if (parameter_index < m_miscellaneous_parameter_count)
	{
		long target_index = parameter_index;
		long index = 0;
		void const *block = offset_pointer(function, m_block_offset);
		c_tag_field_scanner parameter_scanner(m_block_definition->current_field_set->field_ptr, block);

		parameter_scanner.add_all_scan_types();
		parameter_scanner.set_scan_flags(FLAG(_tag_field_scan_structs_bit));

		while (parameter_scanner.next())
		{
			if (parameter_scanner.id() == _function_miscellaneous_parameter_field_id)
			{
				if (index == target_index)
				{
					out_misc_value_definition->field = parameter_scanner.field();
					out_misc_value_definition->address = parameter_scanner.address();
					success = true;
					break;
				}

				index++;
			}
		}
	}

	return success;
}

c_function_default_scalar_editor::c_function_default_scalar_editor(tag_block_definition const *block_definition) :
	c_function_default_editor_base(block_definition)
{
}

bool c_function_default_scalar_editor::get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types)
{
	*out_valid_color_types = FLAG(c_function_definition::_function_color_graph_type_scalar);

	return true;
}

c_function_default_scalar_editor_misc_parameters_only::c_function_default_scalar_editor_misc_parameters_only(tag_block_definition const *block_definition) :
	c_function_default_scalar_editor(block_definition)
{
}

bool c_function_default_scalar_editor_misc_parameters_only::get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters)
{
	*out_valid_parameters = 0;

	return true;
}

c_function_default_color_editor::c_function_default_color_editor(tag_block_definition const *block_definition) :
	c_function_default_editor_base(block_definition)
{
}

bool c_function_default_color_editor::get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types)
{
	*out_valid_color_types = FLAG(c_function_definition::_function_color_graph_type_two_color) | FLAG(c_function_definition::_function_color_graph_type_three_color) | FLAG(c_function_definition::_function_color_graph_type_four_color);

	return true;
}

void c_function_default_editor::initialize(void)
{
}

bool c_function_default_editor::function_parameter_valid(long tag_index, c_function_definition *function, e_function_parameter parameter)
{
	return false;
}

bool c_function_default_editor::set_function_parameter_value_index(c_function_definition *function, e_function_parameter parameter, wchar_t const *parameter_string, long value_index)
{
	return false;
}

bool c_function_default_editor::get_function_parameter_value_index(long tag_index, c_function_definition *function, e_function_parameter parameter, wchar_t *out_parameter_string, long out_parameter_string_size, long *out_value_index)
{
	return false;
}

bool c_function_default_editor::get_parameter_definition(long tag_index, c_function_definition *function, e_function_parameter parameter, s_function_value_definition *out_function_definition)
{
	return false;
}

bool c_function_default_editor::get_valid_parameters(c_function_definition *function, unsigned long *out_valid_parameters)
{
	*out_valid_parameters = 0;

	return true;
}

long c_function_default_editor::get_miscellaneous_parameter_count(c_function_definition *function)
{
	return 0;
}

bool c_function_default_editor::get_miscellaneous_parameter_definition(c_function_definition *function, long parameter_index, s_function_miscellaneous_value_definition *out_misc_value_definition)
{
	return false;
}

bool c_function_default_editor::get_valid_color_types(long tag_index, c_function_definition *function, unsigned long *out_valid_color_types)
{
	*out_valid_color_types = MASK(6);

	return true;
}
