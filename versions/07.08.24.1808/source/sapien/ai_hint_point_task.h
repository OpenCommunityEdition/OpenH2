#ifndef __AI_HINT_POINT_TASK_H__
#define __AI_HINT_POINT_TASK_H__
#pragma once

/* ---------- headers */

#include "sapien/create_tool_move_task.h"
#include "sapien/game_object_orientation.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "sapien/tag_block_interface.h"

/* ---------- types */

/* get_point finds a point of a kind of hint. Only the name of the class is known. */
template<typename t_hint> class c_ai_hint_traits;

/* The names of the members of the class are guesses. Moves one point of a hint. */
template<typename t_hint, typename t_traits>
class c_ai_hint_point_task : public create_tool_move_task
{
public:
	c_ai_hint_point_task(scenario_object_collection &collection) :
		m_point_index(0),
		m_collection(collection),
		m_move_task(&m_free_move_task)
	{
	}

	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, true);
	}

	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, true);
	}

	virtual interaction_task<create_tool_interface> *on_mouse_move(create_tool_interface *user_interface, point2d const &point)
	{
		move_to(user_interface, point, false);

		return this;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		t_hint *hint = get_hint(tool);
		real_point3d position;

		convert(&position, *t_traits::get_point(hint, m_point_index));
		m_move_task->set_position(position);
		m_move_task->initialize(point);
	}

	virtual void set_point_index(long point_index)
	{
		m_point_index = point_index;
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		real_point3d position;

		m_move_task->move_to(point);
		m_move_task->get_position(&position);

		t_hint *hint = get_hint(tool);

		convert_back(position, t_traits::get_point(get_hint(tool), m_point_index));

		return NULL;
	}

	/* every kind of hint has its own */
	virtual t_hint *get_hint(create_tool_interface *tool);

	void set_free_move()
	{
		m_move_task = &m_free_move_task;
	}

	void set_axis(real_vector3d const &axis)
	{
		simple_axis_translate_task *task = &m_axis_move_task;

		task->set_axis(axis);
		m_move_task = task;
	}

protected:
	long m_point_index;
	scenario_object_collection &m_collection;
	c_simple_move_task *m_move_task;
	simple_axis_translate_task m_axis_move_task;
	simple_free_move_task m_free_move_task;
};

/* ---------- functions */

template<typename t_value> inline bool value_in_range(t_value value, t_value minimum, t_value maximum)
{
	return PIN(value, minimum, maximum) == value;
}

#endif // __AI_HINT_POINT_TASK_H__
