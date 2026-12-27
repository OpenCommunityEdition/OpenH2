/* ---------- headers */

#include "stdafx.h"
#include "sapien/cinematic_toolbox.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor_renderer.h"
#include "sapien/game_view_interface.h"
#include "units/units.h"

/* ---------- code */

short name_index_from_screen_point(point2d const &point, bool units_only)
{
	short name_index = NONE;
	real_point3d pos;
	real_vector3d ray;
	s_editor_collision_result result;

	global_game_view->inverse_transform_screen_point(point, &pos, &ray);

	if (editor_collision_test_vector(&pos, &ray, FLAG(_editor_collision_ignore_collision_planes_bit) | FLAG(_editor_collision_test_return_objects_bit), NONE, &result)
		&& result.object_index != NONE
		&& (!units_only || unit_try_and_get(result.object_index)))
	{
		name_index = name_index_from_object_index(result.object_index);
	}

	return name_index;
}
