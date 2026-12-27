/* ---------- headers */

#include "stdafx.h"
#include "sapien/zone_visual_info.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"

/* ---------- code */

void zone_visual_info::reset()
{
	m_zone = NULL;

	tag_block_interface *block = global_editor_facade->get_field_extractor()->get_tag_block();
	tag_block_definition const *zone_definition = global_scenario_get()->ai_zones.definition;

	m_zone_interface = block->resolve_element_reference(zone_definition);

	if (m_zone_interface)
	{
		m_zone = (struct zone_definition *)m_zone_interface->get_element(0);
	}
}

void zone_visual_info::render()
{
}

/* The firing points are gone with the AI: nothing is drawn. */
void zone_visual_info::render_firing_points(bit_vector const &areas)
{
	if (m_zone)
	{
		real_point3d camera_pos;

		global_game_view->get_camera_position(&camera_pos);
	}
}
