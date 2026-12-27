/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_hint_well_picker.h"

#include "sapien/create_tool_cursor.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\ai_hint_well_picker.cpp"

/* The points of the hints cannot be picked in this version: it has lost the block of the points, and with it the tasks that moved them. */
enum
{
	MAXIMUM_POINTS_PER_WELL_HINT = 200,

	/* the numbers of the pickers: the task that draws new points, then one for each point */
	_well_hint_picker_draw = 0,
	_well_hint_picker_first_point,
	_well_hint_picker_last_point = MAXIMUM_POINTS_PER_WELL_HINT,
	NUMBER_OF_WELL_HINT_PICKERS
};

/* the names are ours */
static real const k_well_hint_point_minimum_size = 2.0f;
static real const k_well_hint_point_maximum_size = 5.0f;

/* ---------- code */

c_ai_hint_well_picker::~c_ai_hint_well_picker()
{
}

long c_ai_hint_well_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selected_type = NONE;

	if (object_index != NONE)
	{
		/* nothing sets the point any more */
		long best_point_index = 0;
		real_point3d nearest_hint_point;
		real hit_fraction = fast_vector_intersection_with_sphere(&origin, &direction, &nearest_hint_point, editor_get_world_size(nearest_hint_point, k_well_hint_point_minimum_size, k_well_hint_point_maximum_size));
		bool hit = PIN(hit_fraction, 0.0f, 1.05f) == hit_fraction;

		*hit_point = nearest_hint_point;
		*min_distsq = REAL_MAX;
		selected_type = hit ? best_point_index + 1 : NONE;
	}

	return selected_type;
}

create_tool_move_task *c_ai_hint_well_picker::get_move_task(long selection_type) const
{
	match_line_base(254);

	match_assert(THIS_FILE, __LINE__Var + 1, is_valid_selection_type(selection_type));

	return NULL;
}

bool c_ai_hint_well_picker::is_valid_selection_type(long type) const
{
	return PIN(type, 0, NUMBER_OF_WELL_HINT_PICKERS - 1) == type;
}

bool c_ai_hint_well_picker::suppress_modifier_keys_for_selection() const
{
	return true;
}

bool c_ai_hint_well_picker::ignore_sphere_center_for_culling() const
{
	return true;
}

bool c_ai_hint_well_picker::dont_clip_selection_ray() const
{
	return true;
}

long c_ai_hint_well_picker::get_default_type() const
{
	return _well_hint_picker_draw;
}

bool c_ai_hint_well_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	return object_index != NONE;
}

void c_ai_hint_well_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

bool c_ai_hint_well_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	bool success = false;

	return success;
}

void c_ai_hint_well_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
}

long c_ai_hint_well_picker::get_picker_count() const
{
	return NUMBER_OF_WELL_HINT_PICKERS;
}
