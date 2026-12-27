/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_hint_line_picker.h"

#include "ai/path.h"
#include "sapien/ai_hint_point_task.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/render_z_fail_primitives.h"

/* ---------- constants */

#define THIS_FILE ".\\ai_hint_line_picker.cpp"

enum
{
	NUMBER_OF_POINTS_PER_LINE_HINT = 2,

	/* the numbers of the pickers: the task that draws a new hint, then one for each point */
	_line_hint_picker_draw = 0,
	_line_hint_picker_first_point,
	_line_hint_picker_last_point = NUMBER_OF_POINTS_PER_LINE_HINT,
	NUMBER_OF_LINE_HINT_PICKERS
};

/* ---------- prototypes */

void user_hint_render_line_segment(user_hint_line_segment *line_segment);

/* ---------- classes */

template<> class c_ai_hint_traits<user_hint_line_segment>
{
public:
	static ai_point3d *get_point(user_hint_line_segment *hint, long point_index)
	{
		return &(&hint->point0)[point_index];
	}
};

template<> inline user_hint_line_segment *c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >::get_hint(create_tool_interface *tool)
{
	long object_index = tool->get_focus_index();
	long hint_index = m_collection.get_block_index(object_index, &user_hint_line_segment_block);

	return (user_hint_line_segment *)m_collection.resolve_block_reference(&user_hint_line_segment_block)->get_element(hint_index);
}

class c_ai_hint_line_point_move_position_task : public c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >
{
public:
	c_ai_hint_line_point_move_position_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >(collection)
	{
	}
};

/* Every click of a mouse button sets the next point. */
class c_ai_hint_line_point_draw_position_task : public c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >
{
public:
	c_ai_hint_line_point_draw_position_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >(collection)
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

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		set_point_index(0);
		c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >::initialize(tool, point);
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		c_ai_hint_point_task<user_hint_line_segment, c_ai_hint_traits<user_hint_line_segment> >::move_to(tool, point, done);
		if (done)
		{
			m_point_index++;
		}

		return (unsigned long)m_point_index < NUMBER_OF_POINTS_PER_LINE_HINT ? this : NULL;
	}
};

/* ---------- code */

bool c_ai_hint_line_picker::is_valid_selection_type(long type) const
{
	return value_in_range<long>(type, 0, NUMBER_OF_LINE_HINT_PICKERS - 1);
}

long c_ai_hint_line_picker::get_picker_count() const
{
	return NUMBER_OF_LINE_HINT_PICKERS;
}

long c_ai_hint_line_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long hint_index = m_collection.get_block_index(object_index, &user_hint_line_segment_block);
	long selected_type = NONE;

	if (hint_index != NONE)
	{
		user_hint_line_segment *hint = get_hint(hint_index);
		real best_distance = REAL_MAX;
		unsigned long best_point_index = 0;

		for (unsigned long point_index = 0; point_index < NUMBER_OF_POINTS_PER_LINE_HINT; point_index++)
		{
			real_point3d hint_point;
			real distance;

			convert(*c_ai_hint_traits<user_hint_line_segment>::get_point(hint, point_index), &hint_point);
			distance = square_root(point_to_line_distance_squared3d(&hint_point, &origin, &direction));
			if (distance < best_distance)
			{
				best_distance = distance;
				best_point_index = point_index;
			}
		}

		real_point3d point;

		convert(*c_ai_hint_traits<user_hint_line_segment>::get_point(hint, best_point_index), &point);

		bool hit = value_in_range<real>(fast_vector_intersection_with_sphere(&origin, &direction, &point, editor_get_world_size(point, 2.0f, 5.0f)), 0.0f, 1.05f);

		*hit_point = point;
		*min_distsq = SQR(best_distance);

		selected_type = hit ? best_point_index + 1 : NONE;
	}

	return selected_type;
}

create_tool_move_task *c_ai_hint_line_picker::get_move_task(long selection_type) const
{
	if (selection_type == _line_hint_picker_draw)
	{
		return m_draw_position_task.get();
	}

	m_move_position_task->set_point_index(selection_type - _line_hint_picker_first_point);

	return m_move_position_task.get();
}

bool c_ai_hint_line_picker::initialize_object(long object_index, editor_collision_result const &collision) const
{
	long hint_index = add_hint();

	if (hint_index != NONE)
	{
		bool initialized_successfully = m_collection.set_block_index(object_index, &user_hint_line_segment_block, hint_index);

		match_warn(THIS_FILE, 239, initialized_successfully);

		user_hint_line_segment *hint = get_hint(hint_index);

		for (long i = 0; i < NUMBER_OF_POINTS_PER_LINE_HINT; i++)
		{
			convert_back(collision.point, c_ai_hint_traits<user_hint_line_segment>::get_point(hint, i));
		}
	}

	return hint_index != NONE;
}

bool c_ai_hint_line_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	bool success = false;
	long hint_index = m_collection.get_block_index(object_index, &user_hint_line_segment_block);

	if (hint_index != NONE)
	{
		user_hint_line_segment *hint = get_hint(hint_index);
		real_point3d point0;
		real_point3d point1;

		convert(hint->point0, &point0);
		convert(hint->point1, &point1);
		points_interpolate(&point0, &point1, 0.5f, position);
		*radius = distance3d(&point0, &point1) * 0.5f;
		success = true;
	}

	return success;
}

void c_ai_hint_line_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	long hint_index = m_collection.get_block_index(object_index, &user_hint_line_segment_block);

	if (hint_index != NONE)
	{
		user_hint_line_segment *hint = get_hint(hint_index);
		z_fail_transparent_marker_renderer renderer;
		real_point3d points[4];

		convert(hint->point0, &points[0]);
		convert(hint->point1, &points[1]);
		renderer.render_line(points[0], points[1], *global_real_argb_blue);

		if ((selected || highlighted) && value_in_range<long>(selected_type, _line_hint_picker_first_point, _line_hint_picker_last_point))
		{
			renderer.render_handle(points[selected_type - _line_hint_picker_first_point], 2.0f, 5.0f, *global_real_argb_red, true);
		}

		user_hint_render_line_segment(hint);
	}
}

c_ai_hint_line_picker::c_ai_hint_line_picker(scenario_object_collection &collection) :
	c_ai_hint_base_picker<user_hint_line_segment, user_hint_line_segment_block>(collection),
	m_move_position_task(new c_ai_hint_line_point_move_position_task(collection)),
	m_draw_position_task(new c_ai_hint_line_point_draw_position_task(collection))
{
}

c_ai_hint_line_picker::~c_ai_hint_line_picker()
{
}
