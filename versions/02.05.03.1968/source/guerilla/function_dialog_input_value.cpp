/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "guerilla/function_dialog_input_value.h"
#include "tool/tag_block_format_element.h"

/* ---------- code */

long c_wrapped_function_value_definition::count()
{
	long result = 0;

	switch (m_type)
	{
	case _type_block:
		result = (m_block ? m_block->count : 0) + 1;
		break;
	case _type_enum:
		result = m_enum->count;
		break;
	case _type_string_list:
	case _type_unknown3:
		if (m_strings)
		{
			for (char const *const *string = m_strings; *string; string++)
			{
				result++;
			}
		}
		break;
	default:
		match_unreachable("function_dialog_input_value.cpp", 52);
		break;
	}

	return result;
}

bool c_wrapped_function_value_definition::format_element(long tag_index, long element_index, char *buffer, long buffer_size)
{
	bool result = false;

	switch (m_type)
	{
	case _type_block:
	{
		long block_index = element_index - 1;

		if (m_block && PIN(block_index, 0, m_block->count - 1) == block_index)
		{
			result = format_block_element_name(tag_index, m_block, block_index, buffer, buffer_size) != NULL;
		}
		else if (block_index == NONE)
		{
			csstrnzcpy(buffer, "NONE", buffer_size);
			result = true;
		}
		break;
	}
	case _type_enum:
	{
		long string_count = count();

		if (PIN(element_index, 0, string_count - 1) == element_index)
		{
			csstrnzcpy(buffer, m_enum->strings[element_index], buffer_size);
			result = true;
		}
		break;
	}
	case _type_string_list:
	case _type_unknown3:
		if (element_index >= 0 && element_index < count())
		{
			csstrnzcpy(buffer, m_strings[element_index], buffer_size);
			result = true;
		}
		break;
	default:
		match_unreachable("function_dialog_input_value.cpp", 113);
		break;
	}

	return result;
}
