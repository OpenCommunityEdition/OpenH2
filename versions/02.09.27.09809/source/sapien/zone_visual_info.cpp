/* ---------- headers */

#include "stdafx.h"
#include "sapien/zone_visual_info.h"

#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/fire_point_picker.h"
#include "sapien/game_view_interface.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "toolbox/tag_helpers.h"

/* ---------- globals */

extern tag_block_definition areas_block;

/* ---------- code */

void zone_visual_info::reset()
{
	m_zone = NULL;

	tag_block_interface *block = global_editor_facade->get_field_extractor()->get_tag_block();
	scenario *scenario = global_scenario_get();

	m_zone_interface = block->resolve_element_reference(scenario->ai_zones.definition);

	if (m_zone_interface)
	{
		m_zone = (zone_definition *)m_zone_interface->get_element(0);
	}
}

void zone_visual_info::render_firing_points(bit_vector const &areas)
{
	if (m_zone)
	{
		real_point3d camera_position;

		global_game_view->get_camera_position(&camera_position);

		tag_block_wrapper<firing_position_definition> firing_points(&m_zone->firing_points);
		tag_block_interface *areas_interface = m_zone_interface->resolve_block_reference(&areas_block);
		long count = firing_points.size();

		for (long i = 0; i < count; i++)
		{
			firing_position_definition &firing_point = firing_points[i];
			real_point3d position;
			real_vector3d vector;

			ai_point_get_position(&firing_point.position, &position);
			position.z += 0.05f;
			vector_from_points3d(&camera_position, &position, &vector);

			if (global_game_view->sphere_visible(position, 0.25f))
			{
				editor_collision_result collision;

				if (!global_game_view->collide_vector(camera_position, vector, FLAG(_editor_collision_ignore_objects_bit) | FLAG(_editor_collision_ignore_collision_planes_bit), NONE, &collision))
				{
					render_firing_position(i, &firing_point, areas_interface, &areas, camera_position, NULL);
				}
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
		render_firing_points(areas);
	}
}
