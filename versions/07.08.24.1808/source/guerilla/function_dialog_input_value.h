#ifndef __FUNCTION_DIALOG_INPUT_VALUE_H__
#define __FUNCTION_DIALOG_INPUT_VALUE_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- types */

/* the list from which the user chooses the input of a function: the elements of a block, the names of an enumeration or a list of strings that ends with NULL */
class c_wrapped_function_value_definition
{
public:
	enum e_type
	{
		_type_block = 0,
		_type_enum,
		_type_string_list,
		_type_unknown3,
		k_number_of_types
	};

	long count();
	bool format_element(long tag_index, long element_index, wchar_t *buffer, long buffer_size);

	e_type m_type;
	union
	{
		tag_block const *m_block;
		enum_definition const *m_enum;
		enum_definition const *m_string_list;
	};
};

#endif // __FUNCTION_DIALOG_INPUT_VALUE_H__
