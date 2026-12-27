/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_flight_hint_picker.h"

#include "ai/ai_hint_definitions.h"
#include "ai/path.h"
#include "sapien/ai_hint_point_task.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/simple_marker_renderer.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	/* the handles of the marker of a point: the free one and one for each axis are used */
	_flight_hint_handle_free_move = 0,
	_flight_hint_handle_translate_x,
	_flight_hint_handle_translate_y,
	_flight_hint_handle_translate_z,
	NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT = 9,

	MAXIMUM_POINTS_PER_FLIGHT_HINT = 10,

	/* the numbers of the pickers: the handles of all points and the task that draws new points */
	NUMBER_OF_FLIGHT_HINT_HANDLES = MAXIMUM_POINTS_PER_FLIGHT_HINT * NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT,
	_flight_hint_picker_draw = NUMBER_OF_FLIGHT_HINT_HANDLES,
	NUMBER_OF_FLIGHT_HINT_PICKERS
};

/* ---------- prototypes */

long point_selection_type_from_selection_type(long selection_type);
long point_index_from_selection_type(long selection_type);
long type_from_point_and_handle(long point_index, long point_selection_type);

void render_flight_hint(user_flight_hint *flight_hint);

/* ---------- globals */

extern tag_block_definition user_hint_flight_block;

/* ---------- classes */

template<> class c_ai_hint_traits<user_flight_hint>
{
public:
	static real_point3d *get_point(user_flight_hint *hint, long point_index)
	{
		return &TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point)->point;
	}
};

template<> inline user_flight_hint *c_ai_hint_point_task<user_flight_hint, c_ai_hint_traits<user_flight_hint> >::get_hint(create_tool_interface *tool)
{
	return (user_flight_hint *)m_collection.get_element_direct_only_use_for_extreme_measures(tool->get_focus_index(), &user_hint_flight_block);
}

class c_ai_flight_hint_point_task : public c_ai_hint_point_task<user_flight_hint, c_ai_hint_traits<user_flight_hint> >
{
public:
	c_ai_flight_hint_point_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_flight_hint, c_ai_hint_traits<user_flight_hint> >(collection)
	{
	}
};

class c_ai_flight_hint_point_move_position_task : public c_ai_flight_hint_point_task
{
public:
	c_ai_flight_hint_point_move_position_task(scenario_object_collection &collection) :
		c_ai_flight_hint_point_task(collection)
	{
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		interaction_task<create_tool_interface> *task = this;

		c_ai_flight_hint_point_task::move_to(tool, point, done);
		if (done)
		{
			task = NULL;
		}

		return task;
	}
};

/* The left button ends the hint, the right one adds another point to it. */
class c_ai_flight_hint_point_draw_position_task : public c_ai_flight_hint_point_task
{
public:
	c_ai_flight_hint_point_draw_position_task(scenario_object_collection &collection) :
		c_ai_flight_hint_point_task(collection)
	{
	}

	virtual interaction_task<create_tool_interface> *on_left_button_down(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, false);
	}

	virtual interaction_task<create_tool_interface> *on_right_button_down(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, false);
	}

	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		move_to(user_interface, point, true);

		return NULL;
	}

	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		interaction_task<create_tool_interface> *task = move_to(user_interface, point, true);

		m_point_index = tag_block_duplicate_element(&get_hint(user_interface)->points, m_point_index);

		return m_point_index != NONE ? task : NULL;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		set_point_index(0);
		c_ai_flight_hint_point_task::initialize(tool, point);
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		c_ai_flight_hint_point_task::move_to(tool, point, done);

		return this;
	}
};

/* ---------- code */

long type_from_point_and_handle(long point_index, long point_selection_type)
{
	long selection_type = NONE;

	if (point_index != NONE)
	{
		selection_type = point_index * NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT + point_selection_type + 1;
	}

	return selection_type;
}

long point_index_from_selection_type(long selection_type)
{
	long point_index = NONE;

	if (value_in_range<long>(selection_type, 0, NUMBER_OF_FLIGHT_HINT_HANDLES - 1))
	{
		point_index = selection_type / NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT;
	}

	return point_index;
}

long point_selection_type_from_selection_type(long selection_type)
{
	long point_selection_type = NONE;

	if (value_in_range<long>(selection_type, 0, NUMBER_OF_FLIGHT_HINT_HANDLES - 1))
	{
		point_selection_type = selection_type % NUMBER_OF_HANDLES_PER_FLIGHT_HINT_POINT - 1;
	}

	return point_selection_type;
}

user_flight_hint *c_ai_flight_hint_picker::get_hint(long object_index) const
{
	return (user_flight_hint *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &user_hint_flight_block);
}

bool c_ai_flight_hint_picker::is_valid_selection_type(long type) const
{
	return value_in_range<long>(type, 0, NUMBER_OF_FLIGHT_HINT_PICKERS - 1);
}

long c_ai_flight_hint_picker::get_default_type() const
{
	return _flight_hint_picker_draw;
}

long c_ai_flight_hint_picker::get_picker_count() const
{
	return NUMBER_OF_FLIGHT_HINT_PICKERS;
}

long c_ai_flight_hint_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selected_type = NONE;

	if (object_index != NONE)
	{
		user_flight_hint *hint = get_hint(object_index);

		for (long point_index = 0; point_index < hint->points.count; point_index++)
		{
			real_point3d point;
			long handle_index;

			convert(TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point)->point, &point);
			handle_index = simple_marker_hit_test_handles(point, *global_identity_quaternion, origin, direction, 2.0f, MASK(4), false, hit_point, min_distsq);
			if (handle_index != NONE)
			{
				selected_type = type_from_point_and_handle(point_index, handle_index);
			}
		}
	}

	return selected_type;
}

create_tool_move_task *c_ai_flight_hint_picker::get_move_task(long selection_type) const
{
	if (selection_type == _flight_hint_picker_draw)
	{
		return m_draw_position_task.get();
	}

	m_move_position_task->set_point_index(point_index_from_selection_type(selection_type));

	long handle_index = point_selection_type_from_selection_type(selection_type);

	if (value_in_range<long>(handle_index, _flight_hint_handle_translate_x, _flight_hint_handle_translate_z))
	{
		m_move_position_task->set_axis((&global_identity4x3->forward)[handle_index - _flight_hint_handle_translate_x]);
	}
	else if (handle_index == _flight_hint_handle_free_move)
	{
		m_move_position_task->set_free_move();
	}

	return m_move_position_task.get();
}

bool c_ai_flight_hint_picker::initialize_object(long object_index, editor_collision_result const &collision) const
{
	if (object_index != NONE)
	{
		user_flight_hint *hint = get_hint(object_index);

		tag_block_add_element(&hint->points);

		for (long point_index = 0; point_index < hint->points.count; point_index++)
		{
			convert_back(collision.point, &TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point)->point);
		}
	}

	return object_index != NONE;
}

bool c_ai_flight_hint_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	bool success = false;

	if (object_index != NONE)
	{
		user_flight_hint *hint = get_hint(object_index);

		if (hint->points.count > 0)
		{
			real radius_squared = 0.0f;

			convert(TAG_BLOCK_GET_ELEMENT(&hint->points, 0, user_hint_flight_point)->point, position);

			for (long point_index = 1; point_index < hint->points.count; point_index++)
			{
				real_point3d point;

				convert(TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point)->point, &point);
				radius_squared = MAX(radius_squared, distance_squared3d(position, &point));
			}

			*radius = square_root(radius_squared);
			success = true;
		}
	}

	return success;
}

void c_ai_flight_hint_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	if (object_index != NONE)
	{
		user_flight_hint *hint = get_hint(object_index);

		if ((highlighted || selected) && selected_type != _flight_hint_picker_draw)
		{
			long selected_point_index = point_index_from_selection_type(selected_type);
			long handle_index = point_selection_type_from_selection_type(selected_type);

			for (long point_index = 0; point_index < hint->points.count; point_index++)
			{
				bool point_selected = point_index == selected_point_index;
				real_point3d point;

				convert(TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point)->point, &point);
				render_simple_marker(point, *global_identity_quaternion, 2.0f, camera_position, MASK(4), point_selected ? handle_index : NONE, selected && point_selected, highlighted && point_selected);
			}
		}

		render_flight_hint(hint);
	}
}

c_ai_flight_hint_picker::c_ai_flight_hint_picker(scenario_object_collection &collection) :
	m_move_position_task(new c_ai_flight_hint_point_move_position_task(collection)),
	m_draw_position_task(new c_ai_flight_hint_point_draw_position_task(collection)),
	m_collection(collection)
{
}

c_ai_flight_hint_picker::~c_ai_flight_hint_picker()
{
}
