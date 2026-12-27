/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "networking/tools/remote_command.h"
#include "objects/object_placement.h"
#include "objects/object_types.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"

/* ---------- classes */

/* Tells the game on the console when objects of the scenario are added, deleted or changed. */
class scenario_datum_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
public:
	scenario_datum_update_handler() :
		object_type(NONE)
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		block_interface = descriptor.extractor->get_tag_block();

		if (block_interface)
		{
			scenario *scenario = global_scenario_get();

			for (long type = 0; type < NUMBER_OF_OBJECT_TYPES; type++)
			{
				if (object_type_definition_get(type)->placement_tag_block_offset != NONE && block_interface->matches_real_block(scenario_get_object_type_scenario_datums(scenario, type, NULL)))
				{
					object_block = scenario_get_object_type_scenario_datums(scenario, type, NULL);
					object_type = type;
					break;
				}
			}
		}

		return object_type != NONE;
	}

	virtual void process_post(field_editing_message const &message)
	{
		switch (message.type)
		{
		case _field_editing_message_item_added:
			remote_add_object(object_type, object_block->count - 1);
			break;
		case _field_editing_message_data_changed:
		case _field_editing_message_views_updated:
		{
			bool force_transmission = message.type == _field_editing_message_views_updated;
			long count = message.items.size();

			for (long index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
			{
				remote_modify_object(object_type, object_block->count, block_interface->get_real_block_index(index, object_block), force_transmission);
			}

			break;
		}
		case _field_editing_message_items_deleted:
		{
			long count = message.items.size();

			for (long index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
			{
				remote_delete_object(object_type, count, block_interface->get_real_block_index(index, object_block));
				count--;
			}

			break;
		}
		}
	}

	virtual void cleanup_handler()
	{
		object_type = NONE;
		block_interface = NULL;
		object_block = NULL;
	}

private:
	long object_type;
	tag_block *object_block;
	tag_block_interface *block_interface;
};

/* ---------- globals */

static scenario_datum_update_handler global_scenario_datum_update_handler;
