/* ---------- headers */

#include "stdafx.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/generic_blackboard.inl"

/* ---------- globals */

blackboard<object_edit_message, object_edit_message_descriptor> *global_object_editing_blackboard;

/* ---------- code */

void initialize_object_editing_blackboard(void)
{
	static generic_blackboard<object_edit_message, object_edit_message_descriptor> object_editing_blackboard;
	std::set<post_handler<object_edit_message, object_edit_message_descriptor> *> const *handlers;

	global_object_editing_blackboard = &object_editing_blackboard;
	handlers = &self_registered_handler_list<post_handler<object_edit_message, object_edit_message_descriptor> >::update_handler_list(NULL, false);
	std::for_each(handlers->begin(), handlers->end(), boost::bind(&blackboard<object_edit_message, object_edit_message_descriptor>::add_handler, global_object_editing_blackboard, _1));
}
