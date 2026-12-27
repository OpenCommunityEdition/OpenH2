/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "guerilla/function_dialog_input_value.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\function_dialog_input_value.cpp";

#define SOURCE_FILE ".\\function_dialog_input_value.cpp"

/* ---------- code */

long c_wrapped_function_value_definition::count()
{
	long result = 0;

	switch (m_type)
	{
	case _type_block:
	{
		tag_block const *block = m_block;

		result = (block ? block->count : 0) + 1;
		break;
	}
	case _type_enum:
		result = m_enum->count;
		break;
	case _type_string_list:
	case _type_unknown3:
		result = m_string_list ? m_string_list->count : 0;
		break;
	default:
		match_unreachable(SOURCE_FILE, 49);
		break;
	}

	return result;
}

bool c_wrapped_function_value_definition::format_element(long tag_index, long element_index, wchar_t *buffer, long buffer_size)
{
	bool result = false;

	switch (m_type)
	{
	case _type_block:
	{
		tag_block const *block = m_block;
		long block_index = element_index - 1;

		if (block && IN_RANGE(block_index, 0, block->count - 1))
		{
			result = format_block_element_name(tag_index, block, block_index, buffer, buffer_size) != NULL;
		}
		else if (block_index == NONE)
		{
			csstrnzcpy(buffer, c_string_resource(21).c_str(), buffer_size);
			result = true;
		}
		break;
	}
	case _type_enum:
	{
		long string_count = count();

		if (IN_RANGE(element_index, 0, string_count - 1))
		{
			csstrnzcpy(buffer, c_string_resource(m_enum->strings[element_index]).c_str(), buffer_size);
			result = true;
		}
		break;
	}
	case _type_string_list:
	case _type_unknown3:
	{
		long string_count = count();

		if (IN_RANGE(element_index, 0, string_count - 1))
		{
			csstrnzcpy(buffer, c_string_resource(m_string_list->strings[element_index]).c_str(), buffer_size);
			result = true;
		}
		break;
	}
	default:
		match_unreachable(SOURCE_FILE, 110);
		break;
	}

	return result;
}
