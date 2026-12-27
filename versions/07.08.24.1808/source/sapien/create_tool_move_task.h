#ifndef __CREATE_TOOL_MOVE_TASK_H__
#define __CREATE_TOOL_MOVE_TASK_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "sapien/create_tool_interface.h"
#include "sapien/game_view_interface.h"
#include "sapien/interaction_task.h"

/* ---------- types */

/* What the create tool does with the selected objects while the mouse moves with a button held down. */
class create_tool_move_task : public default_interaction_task<create_tool_interface>
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &point) = 0;
};

class create_tool_default_move_task : public create_tool_move_task
{
public:
	virtual void move_to(create_tool_interface *tool, point2d const &point) = 0;

	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_mouse_move(create_tool_interface *user_interface, point2d const &point);

	virtual void render(create_tool_interface *user_interface);

	virtual void debug_render()
	{
	}
};

#endif // __CREATE_TOOL_MOVE_TASK_H__
