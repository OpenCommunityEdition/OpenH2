/* ---------- headers */

#include "stdafx.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.inl"

/* ---------- types */

typedef post_handler<field_editing_message, field_editing_descriptor> field_editing_handler;

/* ---------- globals */

blackboard<field_editing_message, field_editing_descriptor> *global_field_editing_blackboard;

/* ---------- code */

void initialize_field_editing_blackboard()
{
	static generic_blackboard<field_editing_message, field_editing_descriptor> field_editing_blackboard;

	global_field_editing_blackboard = &field_editing_blackboard;

	std::set<field_editing_handler *> const &handlers = self_registered_handler_list<field_editing_handler>::update_handler_list(NULL, false);

	std::for_each(handlers.begin(), handlers.end(), boost::bind(&blackboard<field_editing_message, field_editing_descriptor>::add_handler, &field_editing_blackboard, _1));
}
