/* ---------- headers */

#include "stdafx.h"
#include "sapien/zone_visual_info.h"

#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/fire_point_picker.h"
#include "sapien/game_view_interface.h"
#include "sapien/simple_marker_renderer.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "toolbox/tag_helpers.h"

/* ---------- code */

void zone_visual_info::reset()
{
	m_zone = NULL;

	tag_block_interface *block = global_editor_facade->get_field_extractor()->get_tag_block();
	scenario *scenario = global_scenario_get();
	tag_block_interface *zone_block = block->resolve_element_reference(scenario->ai_zones.definition);

	if (zone_block)
	{
		m_zone = (zone_definition *)zone_block->get_element(0);
	}
}

void zone_visual_info::render_firing_points(bit_vector const &areas, bit_vector const *highlighted_areas)
{
	if (m_zone)
	{
		real_point3d camera_position;

		global_game_view->get_camera_position(&camera_position);

		tag_block_wrapper<firing_position_definition> firing_points(&m_zone->firing_points);
		long count = firing_points.size();

		for (long i = 0; i < count; i++)
		{
			firing_position_definition &firing_point = firing_points[i];
			real_point3d position = firing_point.position;
			real_vector3d vector;

			position.z += 0.05f;
			vector_from_points3d(&camera_position, &position, &vector);

			if (!global_game_view->ray_hits_structure(camera_position, vector, NULL) && global_game_view->sphere_visible(position, 0.25f))
			{
				real_rgb_color color;
				bool selected = firing_point.area_index != NONE && areas[firing_point.area_index];

				if (selected)
				{
					if (highlighted_areas && (*highlighted_areas)[firing_point.area_index])
					{
						color = *global_real_rgb_aqua;
					}
					else
					{
						color = *global_real_rgb_white;
					}
				}
				else
				{
					fire_position_get_base_color(&firing_point, &color);
				}

				render_debug_quad(&position, &color, selected, NULL, 0.25f);
			}
		}
	}
}

void zone_visual_info::render()
{
	if (m_zone)
	{
		bit_vector areas(m_zone->areas.count);

		areas.clear();
		render_firing_points(areas, NULL);
	}
}
