/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"

#include "ai/ai.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "sapien/assert_cast.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "toolbox/tag_helpers.h"

#include <stdio.h>

/* ---------- types */

/* A block of points that belongs to the elements of another block. */
struct ai_point_type
{
	long parent_element_size;
	tag_block_definition *parent_definition;
	tag_block_definition *definition;
	void (*handle_move)(short parent_index, short point_index);
};

/* ---------- globals */

static ai_point_type ai_point_types[] =
{
	{ sizeof(zone_definition), &zone_block, &firing_positions_block, ai_handle_firing_position_move },
	{ sizeof(cs_point_set), &cs_point_set_block, &cs_point_block, ai_handle_cs_data_point_move }
};

/* ---------- classes */

/* Sets the areas of firing positions with the wheel and with control + N, and tells the ai when points were moved. */
class ai_point_game_view_message_handler :
	public self_registered_post_handler<game_view_message, game_view_message_descriptor>,
	public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.field_extractor->get_fields();

		return fields == firing_positions_block.current_field_set->field_ptr;
	}

	virtual void process_post(game_view_message const &message)
	{
		tag_block_interface *block = message.field_extractor->get_tag_block();
		zone_definition *zone = (zone_definition *)assert_cast<block_element_field_extractor *>(message.field_extractor->get_parent())->get_address();

		if (message.type == _game_view_message_mouse_wheel)
		{
			firing_position_definition *focus_position = (firing_position_definition *)(message.focus_index != NONE ?
				block->get_element(message.focus_index) :
				message.field_extractor->get_address());
			long area_index = PIN(focus_position->area_index - SGN(message.wheel_delta), NONE, zone->areas.count - 1);
			long index;

			for (index = message.selection.first_set_flag(); index != NONE; index = message.selection.next_set_flag(index))
			{
				((firing_position_definition *)block->get_element(index))->area_index = (short)area_index;
			}

			if (message.focus_index != NONE)
			{
				editor_set_modified(NONE, true);
			}
			else
			{
				focus_position->area_index = (short)area_index;
			}

			message.view->update(true);
		}
		else if (message.type == _game_view_message_key_down)
		{
			if (block->count() && message.key == 'N' && editor_is_key_down(VK_CONTROL))
			{
				tag_block_wrapper<area_definition> areas(&zone->areas);
				long area_index = areas.append();

				if (area_index != NONE)
				{
					area_definition &area = areas[area_index];
					long index;

					_snprintf(area.name, NUMBEROF(area.name) - 1, "areas_%d", area_index);
					area.name[NUMBEROF(area.name) - 1] = '\0';

					for (index = message.selection.first_set_flag(); index != NONE; index = message.selection.next_set_flag(index))
					{
						((firing_position_definition *)block->get_element(index))->area_index = (short)area_index;
					}

					((firing_position_definition *)message.field_extractor->get_address())->area_index = (short)area_index;
					message.view->update(true);
				}
			}
		}
	}

	virtual void post_handler<game_view_message, game_view_message_descriptor>::cleanup_handler()
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.extractor->get_fields();

		for (point_type_index = 0; point_type_index < NUMBEROF(ai_point_types); point_type_index++)
		{
			if (ai_point_types[point_type_index].definition->current_field_set->field_ptr == fields)
			{
				break;
			}
		}

		if (point_type_index >= NUMBEROF(ai_point_types))
		{
			point_type_index = NONE;
		}

		return point_type_index != NONE;
	}

	virtual void process_post(field_editing_message const &message)
	{
		if (message.type == _field_editing_message_views_updated)
		{
			ai_point_type const &point_type = ai_point_types[point_type_index];
			tag_block_interface *block = message.extractor->get_tag_block();
			byte *first_parent = (byte *)block->resolve_block_reference(point_type.parent_definition)->get_element(0);
			long parent_index = ((byte *)block->resolve_element_reference(point_type.parent_definition)->get_element(0) - first_parent) / point_type.parent_element_size;
			long index;

			for (index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
			{
				point_type.handle_move((short)parent_index, (short)index);
			}
		}
	}

	virtual void post_handler<field_editing_message, field_editing_descriptor>::cleanup_handler()
	{
		point_type_index = NONE;
	}

	long point_type_index;
};

/* ---------- globals */

ai_point_game_view_message_handler firing_point_handler;
