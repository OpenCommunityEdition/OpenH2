#ifndef __CREATE_TOOL_TASKS_H__
#define __CREATE_TOOL_TASKS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_interface.h"
#include "sapien/interaction_task.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class create_tool_move_task;

/* The selected objects are dragged. */
class move_selection_task : public default_interaction_task<create_tool_interface>
{
public:
	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_mouse_move(create_tool_interface *user_interface, point2d const &point);
	virtual void render(create_tool_interface *user_interface);
	virtual void set_selection_type(create_tool_interface *user_interface, create_tool_move_task *move_task, point2d const &point);

private:
	create_tool_move_task *m_move_task;
};

/* A rectangle is drawn around the objects to select. */
class bulk_selection_task : public default_interaction_task<create_tool_interface>
{
public:
	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_mouse_move(create_tool_interface *user_interface, point2d const &point);
	virtual void render(create_tool_interface *user_interface);
	virtual void initialize(create_tool_interface *user_interface, point2d const &point, long item_count);

private:
	void select_items(point2d const &point, bool finished);

	bit_vector m_selected_items;
	bit_vector m_visible_items;
	dynamic_array_wrapper<real_point2d> m_item_positions;
	point2d m_first_corner;
	point2d m_last_corner;
};

/* No button is down. */
class no_selection_task : public default_interaction_task<create_tool_interface>
{
public:
	no_selection_task();
	~no_selection_task();

	virtual interaction_task<create_tool_interface> *on_left_button_down(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_right_button_down(create_tool_interface *user_interface, point2d const &point);
	virtual interaction_task<create_tool_interface> *on_mouse_move(create_tool_interface *user_interface, point2d const &point);

private:
	move_selection_task *m_move_selection_task;
	bulk_selection_task *m_bulk_selection_task;
};

#endif // __CREATE_TOOL_TASKS_H__
