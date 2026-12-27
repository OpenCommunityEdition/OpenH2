/* ---------- headers */

#include "stdafx.h"

#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/render_z_fail_primitives.h"
#include "sapien/world_measurement_game_view_message_handler.h"

/* ---------- constants */

enum
{
	WORLD_MEASURE_NODE_TAG = 'rul!'
};

/* ---------- classes */

/* Shows the distance between the two points. */
class c_world_measure_game_view_message_handler : public c_world_measurement_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual unsigned long get_collision_flags();

	virtual void render_points(real_point3d const *points, long point_count, unsigned long valid_point_flags)
	{
		if (point_count >= 2)
		{
			if ((valid_point_flags & MASK(2)) == MASK(2))
			{
				render_line_z_fail_transparent(points[0], points[1], *global_real_argb_yellow);

				real_point3d text_point = points[0];

				text_point.z += 0.2f;
				render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.2f", distance3d(&points[0], &points[1])), global_real_argb_yellow);
			}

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
};

/* ---------- globals */

static c_world_measure_game_view_message_handler global_world_measure_game_view_message_handler;

/* ---------- code */

bool c_world_measure_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == WORLD_MEASURE_NODE_TAG;

	return can_handle;
}

unsigned long c_world_measure_game_view_message_handler::get_collision_flags()
{
	return FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_front_facing_surfaces_bit);
}
