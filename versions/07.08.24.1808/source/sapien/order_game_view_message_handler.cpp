/* ---------- headers */

#include "stdafx.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/single_element_block_interface.h"
#include "sapien/tag_block_interface.h"

#include <map>

/* ---------- types */

/* The types of an order's areas by the index of the area, and those by the index of the zone. */
typedef std::map<long, short> area_type_map;
typedef std::map<long, area_type_map> zone_area_type_map;

/* In 2004 it showed the areas of the selected order in the game view, and a click on a firing point added or removed its area. The orders, zones and
firing points are gone: nothing fills the zones that the loops go through. */
class orders_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		bool can_handle = false;

		return can_handle;
	}

	virtual void process_post(game_view_message const &message)
	{
		if (orders_interface->count())
		{
			bool one_order_selected = message.focus_index != NONE && message.selection.set_flag_count() == 1;

			switch (message.type)
			{
			case _game_view_message_left_button_down:
				if (one_order_selected && orders_interface->can_edit())
				{
					bit_vector active_zones;

					active_zones.clear();

					single_element_block_interface current_zone_interface(zones_interface);

					for (long zone_index = active_zones.first_set_flag(); zone_index != NONE; zone_index = active_zones.next_set_flag(zone_index))
					{
						current_zone_interface.reset_index(zone_index);

						scenario_object_collection firing_point_collection;
						long selection_type;
						long firing_point_index = firing_point_collection.index_from_ray(message.ray_origin, message.ray_vector, &selection_type, NULL);
					}
				}
				break;

			case _game_view_message_render:
				if (one_order_selected)
				{
					zone_area_type_map zone_area_map;
					zone_area_type_map::iterator iter;
					zone_area_type_map::iterator end = zone_area_map.end();

					for (iter = zone_area_map.begin(); iter != end; ++iter)
					{
						single_element_block_interface zone_element_interface(zones_interface);

						zone_element_interface.reset_index(iter->first);
					}
				}
				break;
			}
		}
	}

	virtual void cleanup_handler();
	virtual void on_render();

	tag_block_interface *orders_interface;
	tag_block_interface *zones_interface;
};

/* ---------- globals */

orders_game_view_message_handler orders_handler;

/* ---------- code */

void orders_game_view_message_handler::cleanup_handler()
{
	orders_interface = NULL;
	zones_interface = NULL;
}

void orders_game_view_message_handler::on_render()
{
}
