/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_flight_hint_picker.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\ai_flight_hint_picker.cpp"

/* The points of the hints cannot be picked in this version: it has lost the block of the points, and with it the tasks that moved them. */
enum
{
	/* the handles of the marker of a point */
	NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT = 9,

	/* the numbers of the pickers; the name of the first is a guess */
	_flight_hint_picker_point = 0,
	_flight_hint_picker_draw,
	NUMBER_OF_FLIGHT_HINT_PICKERS
};

/* ---------- prototypes */

long point_index_from_selection_type(long selection_type);
long point_selection_type_from_selection_type(long selection_type);
long type_from_point_and_handle(long point_index, long point_selection_type);

/* ---------- code */

long point_index_from_selection_type(long selection_type)
{
	long point_index = NONE;

	return point_index;
}

long point_selection_type_from_selection_type(long selection_type)
{
	long point_selection_type = NONE;

	return point_selection_type;
}

long type_from_point_and_handle(long point_index, long point_selection_type)
{
	match_line_base(86);
	long selection_type = NONE;

	if (point_index != NONE)
	{
		selection_type = point_index * NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT + point_selection_type + 1;
		match_assert(THIS_FILE, __LINE__Var + 10, point_index==point_index_from_selection_type(selection_type));
		match_assert(THIS_FILE, __LINE__Var + 11, point_selection_type==point_selection_type_from_selection_type(selection_type));
	}

	return selection_type;
}

long c_ai_flight_hint_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selected_type = NONE;

	return selected_type;
}

create_tool_move_task *c_ai_flight_hint_picker::get_move_task(long selection_type) const
{
	match_line_base(292);

	match_assert(THIS_FILE, __LINE__Var + 1, is_valid_selection_type(selection_type));

	return NULL;
}

bool c_ai_flight_hint_picker::is_valid_selection_type(long type) const
{
	return PIN(type, 0, NUMBER_OF_FLIGHT_HINT_PICKERS - 1) == type;
}

bool c_ai_flight_hint_picker::suppress_modifier_keys_for_selection() const
{
	return true;
}

bool c_ai_flight_hint_picker::ignore_sphere_center_for_culling() const
{
	return true;
}

bool c_ai_flight_hint_picker::dont_clip_selection_ray() const
{
	return true;
}

long c_ai_flight_hint_picker::get_default_type() const
{
	return _flight_hint_picker_draw;
}

bool c_ai_flight_hint_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	return object_index != NONE;
}

void c_ai_flight_hint_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

bool c_ai_flight_hint_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	bool success = false;

	return success;
}

void c_ai_flight_hint_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
}

long c_ai_flight_hint_picker::get_picker_count() const
{
	return NUMBER_OF_FLIGHT_HINT_PICKERS;
}
