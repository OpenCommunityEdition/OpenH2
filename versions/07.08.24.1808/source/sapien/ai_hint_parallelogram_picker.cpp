/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_hint_parallelogram_picker.h"

#include "ai/path.h"
#include "sapien/ai_hint_point_task.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/render_z_fail_primitives.h"

/* ---------- constants */

#define THIS_FILE ".\\ai_hint_parallelogram_picker.cpp"

enum
{
	NUMBER_OF_POINTS_PER_QUAD_HINT = 4,

	/* the numbers of the pickers: the task that draws a new hint, then one for each point */
	_quad_hint_picker_draw = 0,
	_quad_hint_picker_first_point,
	_quad_hint_picker_last_point = NUMBER_OF_POINTS_PER_QUAD_HINT,
	NUMBER_OF_QUAD_HINT_PICKERS
};

/* ---------- prototypes */

void user_hint_render_parallelogram(user_hint_parallelogram *parallelogram);

/* ---------- classes */

template<> class c_ai_hint_traits<user_hint_parallelogram>
{
public:
	static ai_point3d *get_point(user_hint_parallelogram *hint, long point_index)
	{
		return &(&hint->point0)[point_index];
	}
};

template<> inline user_hint_parallelogram *c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >::get_hint(create_tool_interface *tool)
{
	long object_index = tool->get_focus_index();
	long hint_index = m_collection.get_block_index(object_index, &user_hint_parallelogram_block);

	return (user_hint_parallelogram *)m_collection.resolve_block_reference(&user_hint_parallelogram_block)->get_element(hint_index);
}

class c_ai_hint_quad_point_move_position_task : public c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >
{
public:
	c_ai_hint_quad_point_move_position_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >(collection)
	{
	}
};

/* Every click of a mouse button sets the next point. */
class c_ai_hint_quad_point_draw_position_task : public c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >
{
public:
	c_ai_hint_quad_point_draw_position_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >(collection)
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
		c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >::initialize(tool, point);
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		c_ai_hint_point_task<user_hint_parallelogram, c_ai_hint_traits<user_hint_parallelogram> >::move_to(tool, point, done);
		if (done)
		{
			m_point_index++;
		}
		if (m_point_index == 2)
		{
			user_hint_parallelogram *hint = get_hint(tool);

			hint->point3 = hint->point2;
		}

		return (unsigned long)m_point_index < NUMBER_OF_POINTS_PER_QUAD_HINT ? this : NULL;
	}
};

/* ---------- code */

bool c_ai_hint_quad_picker::is_valid_selection_type(long type) const
{
	return value_in_range<long>(type, 0, NUMBER_OF_QUAD_HINT_PICKERS - 1);
}

long c_ai_hint_quad_picker::get_picker_count() const
{
	return NUMBER_OF_QUAD_HINT_PICKERS;
}

long c_ai_hint_quad_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long hint_index = m_collection.get_block_index(object_index, &user_hint_parallelogram_block);
	long selected_type = NONE;

	if (hint_index != NONE)
	{
		user_hint_parallelogram *hint = get_hint(hint_index);
		real best_distance = REAL_MAX;
		unsigned long best_point_index = 0;

		for (unsigned long point_index = 0; point_index < NUMBER_OF_POINTS_PER_QUAD_HINT; point_index++)
		{
			real_point3d hint_point;
			real distance;

			convert(*c_ai_hint_traits<user_hint_parallelogram>::get_point(hint, point_index), &hint_point);
			distance = square_root(point_to_line_distance_squared3d(&hint_point, &origin, &direction));
			if (distance < best_distance)
			{
				best_distance = distance;
				best_point_index = point_index;
			}
		}

		real_point3d point;

		convert(*c_ai_hint_traits<user_hint_parallelogram>::get_point(hint, best_point_index), &point);

		bool hit = value_in_range<real>(fast_vector_intersection_with_sphere(&origin, &direction, &point, editor_get_world_size(point, 2.0f, 5.0f)), 0.0f, 1.05f);

		*hit_point = point;
		*min_distsq = SQR(best_distance);

		selected_type = hit ? best_point_index + 1 : NONE;
	}

	return selected_type;
}

create_tool_move_task *c_ai_hint_quad_picker::get_move_task(long selection_type) const
{
	if (selection_type == _quad_hint_picker_draw)
	{
		return m_draw_position_task.get();
	}

	m_move_position_task->set_point_index(selection_type - _quad_hint_picker_first_point);

	return m_move_position_task.get();
}

bool c_ai_hint_quad_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	long hint_index = add_hint();

	if (hint_index != NONE)
	{
		bool initialized_successfully = m_collection.set_block_index(object_index, &user_hint_parallelogram_block, hint_index);

		match_warn(THIS_FILE, 247, initialized_successfully);

		user_hint_parallelogram *hint = get_hint(hint_index);

		for (long i = 0; i < NUMBER_OF_POINTS_PER_QUAD_HINT; i++)
		{
			convert_back(collision.point, c_ai_hint_traits<user_hint_parallelogram>::get_point(hint, i));
		}
	}

	return hint_index != NONE;
}

bool c_ai_hint_quad_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	long hint_index = m_collection.get_block_index(object_index, &user_hint_parallelogram_block);

	if (hint_index != NONE)
	{
		real_point3d points[NUMBER_OF_POINTS_PER_QUAD_HINT - 1];

		convert(get_hint(hint_index)->point0, position);
		convert(get_hint(hint_index)->point1, &points[0]);
		convert(get_hint(hint_index)->point2, &points[1]);
		convert(get_hint(hint_index)->point3, &points[2]);

		real_point3d const &point1 = points[0];
		real_point3d const &point2 = points[1];
		real_point3d const &point3 = points[2];

		real distance1 = distance_squared3d(position, &point1);
		real distance2 = distance_squared3d(position, &point2);
		real distance3 = distance_squared3d(position, &point3);

		*radius = square_root(MAX(distance1, MAX(distance2, distance3)));

		return true;
	}

	return false;
}

void c_ai_hint_quad_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	long hint_index = m_collection.get_block_index(object_index, &user_hint_parallelogram_block);

	if (hint_index != NONE)
	{
		z_fail_transparent_marker_renderer renderer;
		user_hint_parallelogram *hint = get_hint(hint_index);
		real_point3d points[NUMBER_OF_POINTS_PER_QUAD_HINT];

		convert(hint->point0, &points[0]);
		convert(hint->point1, &points[1]);
		convert(hint->point2, &points[2]);
		convert(hint->point3, &points[3]);
		renderer.render_line(points[0], points[1], *global_real_argb_blue);
		renderer.render_line(points[2], points[3], *global_real_argb_blue);
		renderer.render_line(points[1], points[3], *global_real_argb_yellow);
		renderer.render_line(points[2], points[0], *global_real_argb_yellow);

		if (highlighted || selected)
		{
			real_argb_color line_color = *global_real_argb_black;

			line_color.alpha = 0.0f;
			render_quad_z_fail_transparent(NULL, points[0], points[1], points[3], points[2], *global_real_argb_aqua, line_color, 0);

			if (value_in_range<long>(selected_type, _quad_hint_picker_first_point, _quad_hint_picker_last_point))
			{
				renderer.render_handle(points[selected_type - _quad_hint_picker_first_point], 2.0f, 5.0f, *global_real_argb_red, true);
			}
		}

		user_hint_render_parallelogram(hint);
	}
}

c_ai_hint_quad_picker::c_ai_hint_quad_picker(scenario_object_collection &collection) :
	c_ai_hint_base_picker<user_hint_parallelogram, user_hint_parallelogram_block>(collection),
	m_move_position_task(new c_ai_hint_quad_point_move_position_task(collection)),
	m_draw_position_task(new c_ai_hint_quad_point_draw_position_task(collection))
{
}

c_ai_hint_quad_picker::~c_ai_hint_quad_picker()
{
}
