/* ---------- headers */

#include "stdafx.h"

#include "sapien/generic_scenario_object_pickers.h"

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_marker_renderer.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\generic_scenario_object_pickers.cpp"

/* ---------- code */

generic_scenario_object_picker_container::generic_scenario_object_picker_container(scenario_object_collection &collection, bool ignore_marker_options) :
	m_collection(collection),
	m_ignore_marker_options(ignore_marker_options),
	m_free_move_task(new generic_free_move_task(collection)),
	m_translate_task(new generic_translate_task(collection)),
	m_rotate_task(new generic_rotate_task(collection))
{
}

generic_scenario_object_picker_container::~generic_scenario_object_picker_container()
{
}

long generic_scenario_object_picker_container::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *out_hit_point, real *min_distsq) const
{
	match_line_base(51);

	match_vassert(THIS_FILE, __LINE__Var + 1, &m_collection, "collection");
	match_assert(THIS_FILE, __LINE__Var + 2, out_hit_point);

	long selection_type = NONE;
	unsigned long flags = m_collection.get_movement_flags(object_index);
	generic_object_picker_datum picker_datum;

	if (m_collection.position_from_index(object_index, &picker_datum.position))
	{
		real_point3d hit_pt;
		long type;

		m_collection.active_basis_from_index(object_index, &picker_datum.orientation);
		picker_datum.radius = m_collection.get_object_radius(object_index);

		for (type = 0; type < NUMBER_OF_GENERIC_OBJECT_PICKERS; type++)
		{
			if (TEST_FLAG(flags, type) && simple_marker_hit_test(picker_datum.position, picker_datum.orientation, origin, direction, picker_datum.radius, type, m_ignore_marker_options, &hit_pt))
			{
				update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
			}
		}

		if (selection_type != NONE)
		{
			*out_hit_point = hit_pt;
		}
	}

	return selection_type;
}

create_tool_move_task *generic_scenario_object_picker_container::get_move_task(long selection_type) const
{
	match_line_base(92);

	create_tool_move_task *task = NULL;

	switch (selection_type)
	{
		case _generic_object_picker_free_move:
			task = m_free_move_task.get();
			break;
		case _generic_object_picker_translate_x:
		case _generic_object_picker_translate_y:
		case _generic_object_picker_translate_z:
			m_translate_task->set_axis(selection_type - _generic_object_picker_translate_x);
			task = m_translate_task.get();
			break;
		case _generic_object_picker_rotate_x:
		case _generic_object_picker_rotate_y:
		case _generic_object_picker_rotate_z:
			m_rotate_task->set_plane(selection_type - _generic_object_picker_rotate_x);
			task = m_rotate_task.get();
			break;
		case _generic_object_picker_rotate_world_z:
			m_rotate_task->set_world_plane(selection_type - _generic_object_picker_rotate_world_z);
			task = m_rotate_task.get();
			break;
		default:
			match_unreachable(THIS_FILE, __LINE__Var + 29);
	}

	return task;
}

long generic_scenario_object_picker_container::get_picker_count() const
{
	return NUMBER_OF_GENERIC_OBJECT_PICKERS;
}

long generic_scenario_object_picker_container::get_default_type() const
{
	return _generic_object_picker_free_move;
}

bool generic_scenario_object_picker_container::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	match_line_base(130);

	if (marker_config.random_yaw || marker_config.random_pitch || marker_config.random_roll)
	{
		game_object_orientation orientation;
		real_euler_angles3d angles;
		real_point3d unused_position;
		real_matrix4x3 matrix;

		m_collection.orientation_from_index(object_index, &orientation);
		matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &orientation.forward, &orientation.up);
		matrix4x3_rotation_to_angles(&matrix, &angles);

		if (marker_config.random_yaw)
		{
			angles.yaw = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 14, -_pi, _pi);
		}
		if (marker_config.random_pitch)
		{
			angles.pitch = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 19, -_pi / 2.0f, _pi / 2.0f);
		}
		if (marker_config.random_roll)
		{
			angles.roll = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 24, -_pi, _pi);
		}

		matrix4x3_rotation_from_angles(&matrix, angles.yaw, angles.pitch, angles.roll);
		matrix4x3_to_point_and_vectors(&matrix, &unused_position, &orientation.forward, &orientation.up);
		m_collection.set_item_orientation(object_index, orientation);
	}

	return true;
}

void generic_scenario_object_picker_container::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

bool generic_scenario_object_picker_container::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(177);

	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	bool result = false;

	if (m_collection.position_from_index(object_index, position))
	{
		*radius = marker_config.axis_handle_size;
		result = true;
	}

	return result;
}

void generic_scenario_object_picker_container::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	if (m_collection.is_visible(object_index))
	{
		real radius = m_collection.get_object_radius(object_index);
		real_point3d position;

		if (m_collection.position_from_index(object_index, &position))
		{
			real_quaternion basis;
			unsigned long flags;

			m_collection.active_basis_from_index(object_index, &basis);
			flags = m_collection.get_movement_flags(object_index);

			/* a marker without any handle for moving still shows the one in the center */
			if (TEST_FLAG(flags, 9) && !TEST_FLAG(flags, _generic_object_picker_free_move))
			{
				SET_FLAG(flags, _generic_object_picker_free_move, true);
			}

			render_simple_marker(position, basis, radius, camera_position, flags, selected_type, selected, highlighted);

			if (TEST_FLAG(flags, _generic_object_picker_rotate_x) && !TEST_FLAG(flags, _generic_object_picker_rotate_y))
			{
				game_object_orientation orientation;

				m_collection.orientation_from_index(object_index, &orientation);
				render_debug_vector(true, &position, &orientation.forward, editor_get_world_size(position, radius * 1.5, marker_config.axis_length * 1.5), global_real_argb_white);
			}
			if (TEST_FLAG(flags, 8))
			{
				wchar_t name[256];

				m_collection.get_element_name(object_index, name, NUMBEROF(name));
				render_debug_string_at_point(&position, name, global_real_argb_red);
			}
		}
	}
}

bool generic_scenario_object_picker_container::is_valid_selection_type(long type) const
{
	return type >= 0 && type < NUMBER_OF_GENERIC_OBJECT_PICKERS;
}
