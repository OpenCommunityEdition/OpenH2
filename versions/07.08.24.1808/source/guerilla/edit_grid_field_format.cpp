/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/edit_grid_field_format.h"
#include "guerilla/tag_function_information_handler.h"
#include "tool/tag_block_format_element.h"

/* ---------- code */

wchar_t* format_field_with_handler(long tag_index, tag_field const* field, void const* data, void const* parent_element, tag_block const* parent_block, wchar_t* buffer, long buffer_size, bool verbose, wchar_t separator)
{
	wchar_t* result = NULL;
	c_field_information_handler* handler = c_field_information_handler::find_handler(field);

	if (handler)
	{
		result = handler->format(tag_index, field, data, parent_element, parent_block, buffer, buffer_size, verbose, separator);
	}
	else
	{
		result = format_field_name_with_block_reference(tag_index, field, data, parent_element, parent_block, buffer, buffer_size, verbose, separator);
	}

	return result;
}
