/* ---------- headers */

#include "stdafx.h"
#include <map>
#include "cseries/cseries.h"
#include "guerilla/tag_function_information_handler.h"

/* ---------- types */

typedef std::multimap<unsigned long, c_field_information_handler*> field_information_handler_map;

/* ---------- globals */

static field_information_handler_map g_field_information_handlers;

/* ---------- code */

c_field_information_handler* c_field_information_handler::find_handler(tag_field const* field)
{
	if (g_field_information_handlers.empty())
	{
		for (c_startup_list_datum<c_field_information_handler>* datum = g_first; datum; datum = datum->get_next())
		{
			c_field_information_handler* info_handler = static_cast<c_field_information_handler*>(datum);

			g_field_information_handlers.insert(field_information_handler_map::value_type(info_handler->get_field_id(), info_handler));
		}
	}

	c_field_information_handler* result = NULL;

	if (!g_field_information_handlers.empty())
	{
		std::pair<field_information_handler_map::const_iterator, field_information_handler_map::const_iterator> handler_range = g_field_information_handlers.equal_range(field->id);

		for (; handler_range.first != handler_range.second; ++handler_range.first)
		{
			if (handler_range.first->second->handles_field(field))
			{
				result = handler_range.first->second;
				break;
			}
		}
	}

	return result;
}
