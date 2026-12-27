#ifndef __GENERIC_BLACKBOARD_INL__
#define __GENERIC_BLACKBOARD_INL__
#pragma once

/* ---------- headers */

#include "sapien/generic_blackboard.h"

/* ---------- templates */

/* Included only by the files with a message board, which are the only ones whose objects have this function. */
template<typename handler_type>
typename self_registered_handler_list<handler_type>::handler_set const &self_registered_handler_list<handler_type>::update_handler_list(handler_type *handler, bool add)
{
	static handler_set handlers;

	if (handler)
	{
		if (add)
		{
			handlers.insert(handler);
		}
		else
		{
			handlers.erase(handler);
		}
	}

	return handlers;
}

#endif // __GENERIC_BLACKBOARD_INL__
