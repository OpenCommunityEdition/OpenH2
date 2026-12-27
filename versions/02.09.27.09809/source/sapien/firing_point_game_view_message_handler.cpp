/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"

#include "ai/ai.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/firing_positions.h"
#include "ai/sector_analysis.h"
#include "ai/zone.h"
#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "toolbox/tag_helpers.h"

/* ---------- types */

/* A block of points that belongs to the elements of another block. */
struct ai_point_type
{
	long parent_element_size;
	tag_block_definition *parent_definition;
	tag_block_definition *definition;
	void (*handle_move)(short parent_index, short point_index);
	void (*handle_delete)(short parent_index);
};

/* ---------- prototypes */

static void handle_firing_position_move(short zone_index, short firing_position_index);
static void delete_unused_areas(short zone_index);

/* ---------- globals */

extern tag_block_definition zone_block;
extern tag_block_definition cs_point_set_block;
extern tag_block_definition cs_point_block;

static ai_point_type ai_point_types[] =
{
	{ sizeof(zone_definition), &zone_block, &firing_positions_block, handle_firing_position_move, delete_unused_areas },
	{ sizeof(cs_point_set), &cs_point_set_block, &cs_point_block, ai_handle_cs_data_point_move, NULL }
};

/* ---------- classes */

/* Sets the areas of firing positions with the wheel and with control + N, and tells the ai when points were moved or deleted. */
class ai_point_game_view_message_handler :
	public self_registered_game_view_message_handler,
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
		if (message.field_extractor->can_edit())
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

						if (editor_is_key_down(VK_SHIFT))
						{
							csnzprintf(area.name, sizeof(area.name), "vehicle_area_%d", area_index);
							area.flags |= FLAG(_area_flags_vehicle_bit);
						}
						else
						{
							csnzprintf(area.name, sizeof(area.name), "areas_%d", area_index);
						}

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
	}

	virtual void post_handler<game_view_message, game_view_message_descriptor>::cleanup_handler()
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		return get_point_type_index(descriptor.block) != NONE;
	}

	virtual void process_post(field_editing_message const &message)
	{
		long point_type_index = get_point_type_index(message.block);

		switch (message.type)
		{
		case _field_editing_message_views_updated:
			{
				ai_point_type const &point_type = ai_point_types[point_type_index];
				tag_block_interface *block = message.block;
				tag_block_definition *parent_definition = point_type.parent_definition;
				byte *first_parent = (byte *)block->resolve_block_reference(parent_definition)->get_element(0);
				long parent_index = ((byte *)block->resolve_element_reference(point_type.parent_definition)->get_element(0) - first_parent) / point_type.parent_element_size;
				long index;

				for (index = message.items.last_set_flag(); index != NONE; index = message.items.prev_set_flag(index))
				{
					point_type.handle_move((short)parent_index, (short)index);
				}
			}
			break;

		case _field_editing_message_items_deleted:
			{
				ai_point_type const &point_type = ai_point_types[point_type_index];

				if (point_type.handle_delete)
				{
					tag_block_interface *block = message.block;
					byte *first_parent = (byte *)block->resolve_block_reference(point_type.parent_definition)->get_element(0);
					long parent_index = ((byte *)block->resolve_element_reference(point_type.parent_definition)->get_element(0) - first_parent) / point_type.parent_element_size;

					point_type.handle_delete((short)parent_index);
				}
			}
			break;
		}
	}

	virtual void post_handler<field_editing_message, field_editing_descriptor>::cleanup_handler()
	{
	}

	long get_point_type_index(tag_block_interface *block) const
	{
		tag_field const *fields = block ? block->get_fields() : NULL;
		long index;

		for (index = 0; index < NUMBEROF(ai_point_types); index++)
		{
			if (ai_point_types[index].definition->current_field_set->field_ptr == fields)
			{
				break;
			}
		}

		if (index >= NUMBEROF(ai_point_types))
		{
			index = NONE;
		}

		return index;
	}
};

/* ---------- globals */

static ai_point_game_view_message_handler firing_point_handler;

/* ---------- code */

static void handle_firing_position_move(short zone_index, short firing_position_index)
{
	firing_position_ref firing_position;
	real_vector3d normal;
	real_vector3d *surface_normal = NULL;

	firing_position.firing_position_index = firing_position_index;
	firing_position.source_index = zone_index;

	if (firing_position_get_normal(firing_position, &normal))
	{
		surface_normal = &normal;
	}

	ai_handle_firing_position_move(zone_index, firing_position_index, surface_normal);
}

static void delete_unused_areas(short zone_index)
{
	scenario *scenario = global_scenario_get();

	if (IN_RANGE(zone_index, 0, scenario->ai_zones.count - 1))
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);
		bit_vector unused_areas;
		long firing_position_index;

		unused_areas.resize(zone->areas.count);
		unused_areas.set();

		for (firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
		{
			firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);

			if (IN_RANGE(firing_position->area_index, 0, zone->areas.count - 1))
			{
				unused_areas.set_flag(firing_position->area_index, false);
			}
		}

		editor_delete_block_elements(global_scenario_index, &zone->areas, unused_areas);
	}
}
