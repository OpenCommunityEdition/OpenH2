/* ---------- headers */

#include "stdafx.h"

#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/world_measurement_game_view_message_handler.h"

/* ---------- constants */

enum
{
	AI_PATH_NODE_TAG = 'pth!'
};

/* ---------- classes */

/* Showed the path that an actor would take between the two points; without the AI only the points are left. */
class c_ai_path_game_view_message_handler : public c_world_measurement_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual unsigned long get_collision_flags();
	virtual void render_points(real_point3d const *points, long point_count, unsigned long valid_point_flags);
};

/* ---------- globals */

static c_ai_path_game_view_message_handler global_ai_path_game_view_message_handler;

/* ---------- code */

bool c_ai_path_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == AI_PATH_NODE_TAG;

	if (can_handle)
	{
		reset_points();
	}

	return can_handle;
}

unsigned long c_ai_path_game_view_message_handler::get_collision_flags()
{
	return FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_ignore_nonpathfindable_objects_bit) | FLAG(_collision_test_front_facing_surfaces_bit);
}

void c_ai_path_game_view_message_handler::render_points(real_point3d const *points, long point_count, unsigned long valid_point_flags)
{
	if (point_count >= 2)
	{
		if (TEST_FLAG(valid_point_flags, 0))
		{
			render_debug_point(true, &points[0], 0.2f, global_real_argb_red);
		}

		if (TEST_FLAG(valid_point_flags, 1))
		{
			render_debug_point(true, &points[1], 0.2f, global_real_argb_green);
		}
	}
}
