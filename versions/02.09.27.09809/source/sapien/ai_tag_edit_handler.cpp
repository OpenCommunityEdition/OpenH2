/* ---------- headers */

#include "stdafx.h"
#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	/* the parent of a squad or a squad group, on which the hierarchy of the squads depends */
	SQUAD_PARENT_FIELD_ID = 'sqdt'
};

/* ---------- classes */

/* Tells the ai when its blocks of the scenario get new elements or lose some. */
class ai_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();
};

/* Checks the orders and triggers of the block that is shown, and marks those with invalid references. */
class c_ai_verify_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
public:
	c_ai_verify_update_handler();

private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();

	__forceinline bool item_is_valid(long index) const;

	tag_field const *m_fields;
	bit_vector m_invalid_items;
};

/* ---------- prototypes */

bool ai_verify_order(long order_index, bool report_errors);
bool ai_verify_trigger(long trigger_index, bool report_errors);
void squads_build_hierarchy(void);

/* ---------- globals */

extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition zone_block;

static ai_update_handler global_ai_update_handler;
static c_ai_verify_update_handler global_ai_verify_update_handler;

/* ---------- code */

inline bool ai_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_field const *fields = descriptor.block ? descriptor.block->get_fields() : NULL;

	return fields &&
		(fields == orders_block.current_field_set->field_ptr ||
		fields == zone_block.current_field_set->field_ptr ||
		fields == squads_block.current_field_set->field_ptr ||
		fields == squad_groups_block.current_field_set->field_ptr);
}

inline void ai_update_handler::process_post(field_editing_message const &message)
{
	tag_field const *fields = message.block->get_fields();

	switch (message.type)
	{
	case _field_editing_message_item_duplicated:
		if (fields == orders_block.current_field_set->field_ptr)
		{
			long source_index = message.items.first_set_flag();

			if (source_index != NONE)
			{
				orders_definition const *source = (orders_definition const *)message.block->get_element(source_index);
				orders_definition *orders = (orders_definition *)message.block->get_element(message.focus_index);

				csstrnzcpy(orders->name, source->name, sizeof(orders->name));
			}
		}
		break;

	case _field_editing_message_item_added:
		if (fields == orders_block.current_field_set->field_ptr)
		{
			ai_handle_orders_addition(NONE, message.focus_index);
		}
		else if (fields == zone_block.current_field_set->field_ptr)
		{
			ai_handle_zone_addition(message.focus_index);
		}
		else if (fields == squads_block.current_field_set->field_ptr)
		{
			ai_handle_squad_addition(message.focus_index);
		}
		else if (fields == squad_groups_block.current_field_set->field_ptr)
		{
			ai_handle_squad_group_addition(message.focus_index);
		}
		break;

	case _field_editing_message_items_deleted:
		if (fields == orders_block.current_field_set->field_ptr)
		{
			ai_handle_orders_deletion(NONE, message.items.get_bits_direct());
		}
		else if (fields == zone_block.current_field_set->field_ptr)
		{
			ai_handle_zone_deletion(message.items.get_bits_direct());
		}
		else if (fields == squads_block.current_field_set->field_ptr)
		{
			ai_handle_squad_deletion(message.items.get_bits_direct());
		}
		else if (fields == squad_groups_block.current_field_set->field_ptr)
		{
			ai_handle_squad_group_deletion(message.items.get_bits_direct());
		}
		break;

	case _field_editing_message_views_updated:
		if ((fields == squads_block.current_field_set->field_ptr || fields == squad_groups_block.current_field_set->field_ptr) &&
			message.field->id == SQUAD_PARENT_FIELD_ID &&
			message.items.first_set_flag() != NONE)
		{
			squads_build_hierarchy();
		}
		break;
	}
}

void ai_update_handler::cleanup_handler()
{
}

inline c_ai_verify_update_handler::c_ai_verify_update_handler() :
	m_invalid_items(0)
{
}

__forceinline bool c_ai_verify_update_handler::item_is_valid(long index) const
{
	bool valid = true;

	if (m_fields == orders_block.current_field_set->field_ptr)
	{
		valid = ai_verify_order(index, false);
	}
	else if (m_fields == triggers_block.current_field_set->field_ptr)
	{
		valid = ai_verify_trigger(index, false);
	}

	return valid;
}

void c_ai_verify_update_handler::cleanup_handler()
{
	m_fields = NULL;
}

bool c_ai_verify_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.block;

	m_fields = block ? block->get_fields() : NULL;

	bool can_handle = descriptor.active && m_fields && (m_fields == orders_block.current_field_set->field_ptr || m_fields == triggers_block.current_field_set->field_ptr);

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
		return;
	}

	global_editor_facade->invalidate_items(m_invalid_items);
}
