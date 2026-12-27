/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_editor_tasks.h"
#include "math/real_math.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\function_editor_tasks.cpp"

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

		match_assert(THIS_FILE, 32, control_point);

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

c_function_editor_task* c_default_function_task::on_left_button_down(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (controller->find_function_point(point, &function_point, false))
	{
		return new c_move_function_point_task(controller, function_point, point);
	}

	controller->unselect_point();

	return this;
}

c_function_editor_task* c_default_function_task::on_left_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point)
{
	s_function_point function_point;

	if (controller->find_function_point(point, &function_point, true))
	{
		return new c_move_function_point_task(controller, function_point, point);
	}

	controller->unselect_point();

	return this;
}

c_function_editor_task* c_default_function_task::on_right_button_down(c_function_editor_task_controller* controller, const real_point2d& point)
{
	controller->get_function();

	return this;
}

c_function_editor_task* c_default_function_task::on_right_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point)
{
	controller->get_function();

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
