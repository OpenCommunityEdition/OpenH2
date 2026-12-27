/* ---------- headers */

#include "stdafx.h"
#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "sapien/block_field_extractor.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

/* Tells the ai when its blocks of the scenario get new elements or lose some. */
class ai_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();
};

/* ---------- globals */

extern tag_block_definition squad_groups_block;

static ai_update_handler global_ai_update_handler;

/* ---------- code */

inline bool ai_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	block_field_extractor *extractor = dynamic_cast<block_field_extractor *>(descriptor.extractor);
	tag_field const *fields = extractor ? extractor->get_fields() : NULL;

	return fields &&
		(fields == orders_block.current_field_set->field_ptr ||
		fields == zone_block.current_field_set->field_ptr ||
		fields == squads_block.current_field_set->field_ptr ||
		fields == squad_groups_block.current_field_set->field_ptr);
}

inline void ai_update_handler::process_post(field_editing_message const &message)
{
	tag_field const *fields = message.extractor->get_fields();

	switch (message.type)
	{
	case _field_editing_message_item_added:
		if (fields == orders_block.current_field_set->field_ptr)
		{
			ai_handle_orders_addition(NONE, message.index);
		}
		else if (fields == zone_block.current_field_set->field_ptr)
		{
			ai_handle_zone_addition(message.index);
		}
		else if (fields == squads_block.current_field_set->field_ptr)
		{
			ai_handle_squad_addition(message.index);
		}
		else if (fields == squad_groups_block.current_field_set->field_ptr)
		{
			ai_handle_squad_group_addition(message.index);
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
	}
}

void ai_update_handler::cleanup_handler()
{
}
