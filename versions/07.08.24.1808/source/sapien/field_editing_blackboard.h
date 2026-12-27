#ifndef __FIELD_EDITING_BLACKBOARD_H__
#define __FIELD_EDITING_BLACKBOARD_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"

/* ---------- constants */

/* The names are ours: only the values are known. */
enum
{
	_field_editing_message_item_added,
	_field_editing_message_item_duplicated,
	_field_editing_message_items_deleted,
	_field_editing_message_data_changed,
	_field_editing_message_views_updated,
	_field_editing_message_undone,
	_field_editing_message_redone,
	_field_editing_message_items_moved,

	NUMBER_OF_FIELD_EDITING_MESSAGES
};

/* ---------- types */

struct tag_field;
class c_selection_updater;
class tag_block_interface;
template<typename message_type, typename descriptor_type> class blackboard;

struct field_editing_descriptor
{
	field_editing_descriptor(tag_block_interface *new_block, bool new_active) :
		block(new_block),
		active(new_active)
	{
	}

	tag_block_interface *block;
	bool active;
};

struct field_editing_message
{
	field_editing_message(long type, tag_block_interface *block, tag_field const *field, void const *address, c_selection_updater const *updater, bit_vector const &items, long focus_index) :
		type(type),
		block(block),
		field(field),
		address(address),
		updater(updater),
		items(items),
		focus_index(focus_index)
	{
	}

	long type;
	tag_block_interface *block;
	tag_field const *field;
	void const *address;
	c_selection_updater const *updater;
	bit_vector items;
	long focus_index;
};

/* ---------- prototypes */

void initialize_field_editing_blackboard();

/* ---------- globals */

extern blackboard<field_editing_message, field_editing_descriptor> *global_field_editing_blackboard;

#endif // __FIELD_EDITING_BLACKBOARD_H__
