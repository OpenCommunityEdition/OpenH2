/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

/* Told the ai when its blocks of the scenario got new elements or lost some. There is no ai in this program: it does nothing. */
class ai_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();
};

/* Marks the elements with invalid references in the block that is shown. The checks were those of the ai, so all are valid. */
class c_ai_verify_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
public:
	c_ai_verify_update_handler();

private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();

	bool item_is_valid(long index) const;

	tag_field const *m_fields;
	bit_vector m_invalid_items;
};

/* ---------- globals */

static ai_update_handler global_ai_update_handler;
static c_ai_verify_update_handler global_ai_verify_update_handler;

/* ---------- code */

bool ai_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.block;
	tag_field const *fields = block ? block->get_fields() : NULL;

	return fields != NULL;
}

void ai_update_handler::process_post(field_editing_message const &message)
{
	switch (message.type)
	{
	default:
		break;
	}
}

void ai_update_handler::cleanup_handler()
{
}

c_ai_verify_update_handler::c_ai_verify_update_handler() :
	m_invalid_items(0)
{
}

bool c_ai_verify_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.block;

	m_fields = block ? block->get_fields() : NULL;

	bool can_handle = descriptor.active && m_fields;

	if (can_handle)
	{
		m_invalid_items.resize(block->count());

		for (long index = 0; index < block->count(); ++index)
		{
			m_invalid_items.set_flag(index, !item_is_valid(index));
		}

		global_editor_facade->invalidate_items(m_invalid_items);
	}

	return can_handle;
}

void c_ai_verify_update_handler::process_post(field_editing_message const &message)
{
	bool changed = true;

	switch (message.type)
	{
	case _field_editing_message_item_added:
		m_invalid_items.insert(message.focus_index, !item_is_valid(message.focus_index));
		break;

	case _field_editing_message_items_deleted:
		{
			for (long index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
			{
				m_invalid_items.remove(index);
			}
		}
		break;

	case _field_editing_message_views_updated:
		{
			for (long index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
			{
				m_invalid_items.set_flag(index, !item_is_valid(index));
			}
		}
		break;

	default:
		changed = false;
		break;
	}

	if (changed)
	{
		global_editor_facade->invalidate_items(m_invalid_items);
	}
}

void c_ai_verify_update_handler::cleanup_handler()
{
	m_fields = NULL;
}

bool c_ai_verify_update_handler::item_is_valid(long index) const
{
	bool valid = true;

	return valid;
}
