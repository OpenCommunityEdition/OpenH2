/* ---------- headers */

#include "stdafx.h"
#include "ai/ai_orders.h"
#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor_windows.h"
#include "sapien/field_information_extractor.h"
#include "sapien/fire_point_picker.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/single_element_block_interface.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

#include <boost/shared_ptr.hpp>

/* ---------- constants */

enum
{
	MAXIMUM_ZONES_PER_ORDER = 128
};

/* orders_area_reference_definition.area_type */
enum
{
	_order_area_type_default = 0,
	_order_area_type_search,
	_order_area_type_core,
	NUMBER_OF_ORDER_AREA_TYPES
};

/* ---------- types */

/* The types of an order's areas by the index of the area, and those by the index of the zone. */
typedef std::map<long, short> area_type_map;
typedef std::map<long, area_type_map> zone_area_type_map;

/* ---------- globals */

/* in game_object_collection_helpers.cpp */
extern boost::shared_ptr<scenario_object_collection_helper> firing_position_helper;

extern tag_block_definition areas_block;
extern tag_block_definition firing_positions_block;
extern tag_block_definition orders_block;
extern tag_block_definition zone_block;

/* ---------- prototypes */

static void render_firing_points(game_view_interface *view, zone_definition *zone, tag_block_interface *areas_interface, area_type_map const &area_types);

/* ---------- types */

/* Shows the areas of the selected order in the game view; a click on a firing point adds or removes its area. */
class orders_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.field_extractor->get_fields();
		tag_field const *orders_fields = orders_block.current_field_set->field_ptr;
		bool can_handle = false;

		if (fields == orders_fields)
		{
			orders_interface = descriptor.field_extractor->get_tag_block()->resolve_block_reference(&orders_block);
			zones_interface = orders_interface->resolve_block_reference(&zone_block);
			can_handle = true;
		}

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
					orders_definition *orders = (orders_definition *)orders_interface->get_element(message.focus_index);
					tag_block_wrapper<orders_area_reference_definition> areas(editor_is_key_down(VK_CONTROL) ? &orders->secondary_area_set : &orders->primary_area_set);
					block_interface_wrapper<zone_definition> zones(zones_interface);
					bit_vector zone_flags;
					long zone_area_counts[MAXIMUM_ZONES_PER_ORDER] = { 0 };
					long area_reference_count;
					long area_reference_index;

					zone_flags.resize(zones.size());
					zone_flags.clear();
					area_reference_count = areas.size();

					for (area_reference_index = 0; area_reference_index < area_reference_count; area_reference_index++)
					{
						long zone_index = areas[area_reference_index].zone_index;

						if (IN_RANGE(zone_index, 0, zones.size() - 1))
						{
							zone_flags.set_flag(zone_index, true);
							zone_area_counts[zone_index]++;
						}
					}

					single_element_block_interface zone_interface(zones_interface);

					for (long zone_index = zone_flags.first_set_flag(); zone_index != NONE; zone_index = zone_flags.next_set_flag(zone_index))
					{
						zone_interface.reset_index(zone_index);

						tag_block_interface *firing_points = zone_interface.resolve_block_reference(&firing_positions_block);
						scenario_object_collection collection;
						fire_point_picker picker(collection);
						long selection_type;
						long firing_point_index;

						collection.set_block_information(NULL, firing_points, firing_position_helper.get(), &picker);
						firing_point_index = collection.index_from_ray(message.ray_origin, message.ray_vector, &selection_type, NULL);

						if (firing_point_index != NONE)
						{
							firing_position_definition *firing_point = (firing_position_definition *)collection.get_element_direct_only_use_for_extreme_measures(firing_point_index, &firing_positions_block);
							long area_index = firing_point->area_index;

							if (area_index != NONE)
							{
								bool found = false;
								long free_index = NONE;
								long index;
								long count = areas.size();

								for (index = 0; index < count; index++)
								{
									if (areas[index].zone_index == zone_index)
									{
										if (areas[index].area_index == NONE)
										{
											free_index = index;
										}
										else if (areas[index].area_index == area_index)
										{
											found = true;
											break;
										}
									}
								}

								if (!IN_RANGE(index, 0, areas.size() - 1))
								{
									if (free_index == NONE)
									{
										free_index = areas.append();
									}

									index = free_index;

									if (index != NONE)
									{
										areas[index].zone_index = zone_index;
										areas[free_index].area_index = area_index;
									}
								}

								if (index != NONE)
								{
									if (found)
									{
										if (editor_is_key_down(VK_SHIFT))
										{
											areas[index].area_type = (areas[index].area_type + 1) % NUMBER_OF_ORDER_AREA_TYPES;
										}
										else if (zone_area_counts[zone_index] == 1)
										{
											areas[index].area_index = NONE;
										}
										else
										{
											zone_area_counts[zone_index]--;
											areas.remove(index);
										}
									}
									else if (editor_is_key_down(VK_SHIFT))
									{
										areas[index].area_type = _order_area_type_search;
									}
									else
									{
										areas[index].area_type = _order_area_type_default;
									}

									message.view->update(true);
								}

								break;
							}
						}
					}
				}
				break;

			case _game_view_message_render:
				if (one_order_selected)
				{
					zone_area_type_map zone_area_types;
					{
						orders_definition *orders = (orders_definition *)orders_interface->get_element(message.focus_index);
						tag_block_wrapper<orders_area_reference_definition> areas(editor_is_key_down(VK_CONTROL) ? &orders->secondary_area_set : &orders->primary_area_set);
						block_interface_wrapper<zone_definition> zones(zones_interface);
						long area_reference_count = areas.size();

						for (long area_reference_index = 0; area_reference_index < area_reference_count; area_reference_index++)
						{
							orders_area_reference_definition &area_reference = areas[area_reference_index];

							if (IN_RANGE(area_reference.zone_index, 0, zones.size() - 1))
							{
								area_type_map &area_types = zone_area_types[area_reference.zone_index];

								area_types[area_reference.area_index] = area_reference.area_type;
							}
						}
					}

					zone_area_type_map::iterator iterator;
					zone_area_type_map::iterator end = zone_area_types.end();

					for (iterator = zone_area_types.begin(); iterator != end; ++iterator)
					{
						single_element_block_interface zone_interface(zones_interface);

						zone_interface.reset_index(iterator->first);

						zone_definition *zone = (zone_definition *)zones_interface->get_element(iterator->first);

						render_firing_points(message.view, zone, zone_interface.resolve_block_reference(&areas_block), iterator->second);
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

static void render_firing_points(game_view_interface *view, zone_definition *zone, tag_block_interface *areas_interface, area_type_map const &area_types)
{
	if (zone)
	{
		real_point3d camera_position;

		global_game_view->get_camera_position(&camera_position);

		tag_block_wrapper<firing_position_definition> firing_points(&zone->firing_points);
		bit_vector selected_areas(zone->areas.count);

		selected_areas.clear();

		area_type_map::const_iterator end = area_types.end();

		for (area_type_map::const_iterator iterator = area_types.begin(); iterator != end; ++iterator)
		{
			if (IN_RANGE(iterator->first, 0, zone->areas.count - 1))
			{
				selected_areas.set_flag(iterator->first, true);
			}
		}

		long firing_point_count = firing_points.size();

		for (long firing_point_index = 0; firing_point_index < firing_point_count; firing_point_index++)
		{
			firing_position_definition &firing_point = firing_points[firing_point_index];
			real_point3d position;
			real_vector3d vector;
			editor_collision_result collision;

			ai_point_get_position(&firing_point.position, &position);
			position.z += 0.05f;
			vector_from_points3d(&camera_position, &position, &vector);

			if (global_game_view->sphere_visible(position, 0.25f) && !global_game_view->collide_vector(camera_position, vector, 6, NONE, &collision))
			{
				real_rgb_color const *color = NULL;
				area_type_map::const_iterator iterator = area_types.find(firing_point.area_index);

				bool found = iterator != area_types.end();

				if (found)
				{
					switch (iterator->second)
					{
					case _order_area_type_default:
						color = global_real_rgb_white;
						break;

					case _order_area_type_search:
						color = global_real_rgb_aqua;
						break;

					case _order_area_type_core:
						color = global_real_rgb_yellow;
						break;
					}
				}

				render_firing_position(firing_point_index, &firing_point, areas_interface, &selected_areas, camera_position, color);
			}
		}
	}
}
