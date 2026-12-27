/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_editor_tasks.h"
#include "math/real_math.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\function_editor_tasks.cpp";

#define SOURCE_FILE ".\\function_editor_tasks.cpp"

/* ---------- types */

class c_move_function_point_task : public c_function_editor_task
{
public:
	c_move_function_point_task(c_function_editor_task_controller* controller, s_function_point function_point, const real_point2d& point) :
		m_function_point(function_point)
	{
		c_function_definition* function = controller->get_function();

		controller->select_point(m_function_point.graph_index, m_function_point.point_index);

		const real_point2d* control_point = function->get_control_point(m_function_point.graph_index, m_function_point.point_index);

		match_assert(SOURCE_FILE, 32, control_point);

		m_offset = *global_zero_vector2d;
	}

	virtual c_function_editor_task* on_mouse_move(c_function_editor_task_controller* controller, const real_point2d& point)
	{
		c_function_definition* function = controller->get_function();

		if (function)
		{
			function->set_control_point_x(m_function_point.graph_index, m_function_point.point_index, point.x - m_offset.i);
			function->set_control_point_y(m_function_point.graph_index, m_function_point.point_index, point.y - m_offset.j);
			controller->update(true);
		}

		return this;
	}

	virtual c_function_editor_task* on_left_button_up(c_function_editor_task_controller* controller, const real_point2d& point)
	{
		return release_focus(controller, point);
	}

	virtual c_function_editor_task* on_right_button_up(c_function_editor_task_controller* controller, const real_point2d& point)
	{
		return release_focus(controller, point);
	}

private:
	c_function_editor_task* release_focus(c_function_editor_task_controller* controller, const real_point2d& point)
	{
		c_function_definition* function = controller->get_function();

		if (function)
		{
			function->set_control_point_x(m_function_point.graph_index, m_function_point.point_index, point.x - m_offset.i);
			function->set_control_point_y(m_function_point.graph_index, m_function_point.point_index, point.y - m_offset.j);
			controller->update(true);
		}

		return NULL;
	}

	s_function_point m_function_point;
	real_vector2d m_offset;
};

/* ---------- code */

/* does nothing; the name is a guess */
inline bool find_right_button_function_point(c_function_definition* function, const real_point2d& point, s_function_point* out_function_point)
{
	return false;
}

c_function_editor_task* c_default_function_task::on_left_button_down(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (controller->find_function_point(point, &function_point, false))
	{
		return match_debug_new(101) c_move_function_point_task(controller, function_point, point);
	}
	else
	{
		controller->unselect_point();
	}

	return this;
}

c_function_editor_task* c_default_function_task::on_left_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (controller->find_function_point(point, &function_point, true))
	{
		return match_debug_new(119) c_move_function_point_task(controller, function_point, point);
	}
	else
	{
		controller->unselect_point();
	}

	return this;
}

c_function_editor_task* c_default_function_task::on_right_button_down(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (find_right_button_function_point(controller->get_function(), point, &function_point))
	{
		return match_debug_new(137) c_move_function_point_task(controller, function_point, point);
	}

	return this;
}

c_function_editor_task* c_default_function_task::on_right_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (find_right_button_function_point(controller->get_function(), point, &function_point))
	{
		return match_debug_new(151) c_move_function_point_task(controller, function_point, point);
	}

	return this;
}

c_function_editor_task* c_default_function_task::on_mouse_move(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (controller->find_function_point(point, &function_point, false))
	{
		controller->hilight_point(function_point.graph_index, function_point.point_index);
	}
	else
	{
		controller->unhilight_point();
	}

	return this;
}
