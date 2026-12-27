/* ---------- headers */

#include "stdafx.h"
#include "sapien/cinematic_toolbox.h"

#include "sapien/editor_renderer.h"
#include "sapien/game_view_interface.h"

#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "units/units.h"

/* ---------- code */

short name_index_from_screen_point(point2d const &point, bool units_only)
{
	short name_index = NONE;
	real_point3d pos;
	real_vector3d ray;

	global_game_view->inverse_transform_screen_point(point, &pos, &ray);

	collision_result result = { 0 };

	if (collision_test_vector(
		_collision_test_for_projectiles_flags,
		&pos, &ray, NONE, &result) &&
		result.object_index != NONE &&
		(!units_only || unit_try_and_get(result.object_index)))
	{
		name_index = name_index_from_object_index(result.object_index);
	}

	return name_index;
}
