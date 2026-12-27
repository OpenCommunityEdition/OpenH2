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
	_field_editing_message_items_deleted,
	_field_editing_message_data_changed,
	_field_editing_message_views_updated,

	NUMBER_OF_FIELD_EDITING_MESSAGES
};

/* ---------- types */

struct tag_field;
class field_information_extractor;
template<typename message_type, typename descriptor_type> class blackboard;

struct field_editing_descriptor
{
	field_information_extractor *extractor;
};

struct field_editing_message
{
	field_editing_message(long type, field_information_extractor *extractor, tag_field const *field, void *data, bit_vector const &items, long index) :
		type(type),
		extractor(extractor),
		field(field),
		data(data),
		items(items),
		index(index)
	{
	}

	long type;
	field_information_extractor *extractor;
	tag_field const *field;
	void *data;
	bit_vector items;
	long index;
};

/* ---------- prototypes */

void initialize_field_editing_blackboard();

/* ---------- globals */

extern blackboard<field_editing_message, field_editing_descriptor> *global_field_editing_blackboard;

#endif // __FIELD_EDITING_BLACKBOARD_H__
