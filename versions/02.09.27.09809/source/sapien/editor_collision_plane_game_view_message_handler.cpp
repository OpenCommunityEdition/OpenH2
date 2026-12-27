/* ---------- headers */

#include "stdafx.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_collision_planes.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_message.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- types */

/* Draws the collision planes of the editor; the disabled ones only while the planes are edited. */
class c_editor_collision_plane_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);
	virtual void cleanup_handler();

	bool editing_planes;
};

/* ---------- globals */

static c_editor_collision_plane_game_view_message_handler editor_collision_plane_game_view_message_handler;

/* ---------- code */

bool c_editor_collision_plane_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.field_extractor->get_tag_block();

	editing_planes = block && block->matches_real_block(&editor_collision_planes);

	return true;
}

void c_editor_collision_plane_game_view_message_handler::process_post(game_view_message const &message)
{
	if (message.type == _game_view_message_render)
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();

		for (long plane_index = 0; plane_index < editor_collision_planes.count; plane_index++)
		{
			s_editor_collision_plane const *plane = TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane);

			if (editing_planes || !TEST_FLAG(plane->flags, _editor_collision_plane_disabled_bit))
			{
				real_point3d points[4];
				real_argb_color color;

				set_real_point3d(&points[0], structure_bsp->world_bounds.x0, structure_bsp->world_bounds.y0, plane->z);
				set_real_point3d(&points[1], structure_bsp->world_bounds.x0, structure_bsp->world_bounds.y1, plane->z);
				set_real_point3d(&points[2], structure_bsp->world_bounds.x1, structure_bsp->world_bounds.y1, plane->z);
				set_real_point3d(&points[3], structure_bsp->world_bounds.x1, structure_bsp->world_bounds.y0, plane->z);
				color.alpha = 0.3f;

				if (editing_planes && message.selection.get_flag(plane_index))
				{
					color.rgb = *global_real_rgb_red;
				}
				else
				{
					color.rgb = *global_real_rgb_green;
				}

				render_debug_polygon(points, 4, &color);
			}
		}
	}
}

void c_editor_collision_plane_game_view_message_handler::cleanup_handler()
{
	editing_planes = false;
}
