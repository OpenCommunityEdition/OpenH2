#ifndef __CREATE_TOOL_MOVE_TASK_H__
#define __CREATE_TOOL_MOVE_TASK_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"

/* ---------- types */

class create_tool_interface;

/* What the create tool does with the selected objects while the mouse moves with a button held down. */
class create_tool_move_task
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &point) = 0;
	virtual void move_to(create_tool_interface *tool, point2d const &point) = 0;

	virtual void debug_render()
	{
	}

	virtual void dispose(create_tool_interface *tool)
	{
	}
};

#endif // __CREATE_TOOL_MOVE_TASK_H__
