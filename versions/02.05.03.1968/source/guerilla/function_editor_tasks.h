#ifndef __FUNCTION_EDITOR_TASKS_H__
#define __FUNCTION_EDITOR_TASKS_H__
#pragma once

/* ---------- headers */

#include "math/function_definitions.h"
#include "math/real_math_types.h"

/* ---------- types */

struct s_function_point
{
	unsigned char graph_index;
	unsigned char point_index;
};

/* what a task can do with the dialog that runs it */
class c_function_editor_task_controller
{
public:
	virtual c_function_definition* get_function() = 0;
	virtual void update(bool modified) = 0;
	virtual void select_point(unsigned char graph_index, unsigned char point_index) = 0;
	virtual void hilight_point(unsigned char graph_index, unsigned char point_index) = 0;
	virtual void unselect_point() = 0;
	virtual void unhilight_point() = 0;
	virtual bool find_function_point(const real_point2d& point, s_function_point* out_function_point, bool find_next) = 0;
};

/* Each command returns the task that gets the next one. NULL ends the task. */
class c_function_editor_task
{
public:
	virtual c_function_editor_task* on_left_button_down(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_left_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_left_button_up(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_right_button_down(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_right_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_right_button_up(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual c_function_editor_task* on_mouse_move(c_function_editor_task_controller* controller, const real_point2d& point) { return NULL; }
	virtual void render(CDC* dc, CSize size) { }
};

class c_default_function_task : public c_function_editor_task
{
public:
	virtual c_function_editor_task* on_left_button_down(c_function_editor_task_controller* controller, const real_point2d& point);
	virtual c_function_editor_task* on_left_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point);
	virtual c_function_editor_task* on_right_button_down(c_function_editor_task_controller* controller, const real_point2d& point);
	virtual c_function_editor_task* on_right_button_double_click(c_function_editor_task_controller* controller, const real_point2d& point);
	virtual c_function_editor_task* on_mouse_move(c_function_editor_task_controller* controller, const real_point2d& point);
};

#endif // __FUNCTION_EDITOR_TASKS_H__
