/* ---------- headers */

#include "stdafx.h"
#include "sapien/squad_visual_info.h"

#include "ai/squads.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/simple_marker_renderer.h"
#include "sapien/tag_block_interface.h"
#include "toolbox/tag_helpers.h"

/* ---------- code */

void squad_visual_info::reset()
{
	m_squad = NULL;

	tag_block_interface *block = global_editor_facade->get_field_extractor()->get_tag_block()->resolve_element_reference(&squads_block);

	if (block)
	{
		m_squad = (squad_definition *)block->get_element(0);
	}

	return;
}

void squad_visual_info::render()
{
	if (m_squad)
	{
		real_point3d camera_position;

		global_game_view->get_camera_position(&camera_position);

		tag_block_wrapper<actor_starting_location_definition> starting_locations(&m_squad->starting_locations);
		long starting_location_count = starting_locations.size();

		for (long starting_location_index = 0; starting_location_index < starting_location_count; starting_location_index++)
		{
			actor_starting_location_definition &starting_location = starting_locations[starting_location_index];
			real_point3d position = starting_location.position;
			real_vector3d camera_to_position;

			position.z += 0.05f;
			vector_from_points3d(&camera_position, &position, &camera_to_position);

			if (!global_game_view->ray_hits_structure(camera_position, camera_to_position, NULL) &&
				global_game_view->sphere_visible(position, 0.25f))
			{
				real_rgb_color color = *global_real_rgb_aqua;
				real_matrix4x3 matrix;
				real_point3d point;
				real_vector3d forward;
				real_vector3d up;

				render_debug_quad(&position, &color, true, false, 0.25f);
				matrix4x3_rotation_from_angles(&matrix, starting_location.facing, 0.0f, 0.0f);
				matrix4x3_to_point_and_vectors(&matrix, &point, &forward, &up);
				render_debug_vector(&position, &forward, 0.5f, global_real_argb_white);
			}
		}
	}

	return;
}
