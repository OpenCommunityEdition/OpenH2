#ifndef __OBJECT_EDITING_MESSAGE_BOARD_H__
#define __OBJECT_EDITING_MESSAGE_BOARD_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/generic_blackboard.h"

/* ---------- constants */

enum
{
	_object_edit_message_new_object = 0
};

/* ---------- types */

class field_information_extractor;

/* Which handlers get the messages: those that know the fields of the block that is edited. */
struct object_edit_message_descriptor
{
	object_edit_message_descriptor(field_information_extractor *new_extractor) :
		extractor(new_extractor)
	{
	}

	field_information_extractor *extractor;
};

struct object_edit_message
{
	long type;
	field_information_extractor *extractor;
	bit_vector selected_items;
	long index;
	long unknown_1C;
};

/* ---------- prototypes */

void initialize_object_editing_blackboard(void);

/* ---------- globals */

extern blackboard<object_edit_message, object_edit_message_descriptor> *global_object_editing_blackboard;

#endif // __OBJECT_EDITING_MESSAGE_BOARD_H__
