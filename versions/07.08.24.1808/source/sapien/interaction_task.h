#ifndef __INTERACTION_TASK_H__
#define __INTERACTION_TASK_H__
#pragma once

/* ---------- types */

union point2d;

/* What the mouse does at the moment. The handlers return the task that gets the next message, or NULL for the first one of the interface. */
template<typename t_interface>
class interaction_task
{
public:
	virtual interaction_task<t_interface> *on_left_button_down(t_interface *user_interface, point2d const &point) = 0;
	virtual interaction_task<t_interface> *on_left_button_up(t_interface *user_interface, point2d const &point) = 0;
	virtual interaction_task<t_interface> *on_right_button_down(t_interface *user_interface, point2d const &point) = 0;
	virtual interaction_task<t_interface> *on_right_button_up(t_interface *user_interface, point2d const &point) = 0;
	virtual interaction_task<t_interface> *on_mouse_move(t_interface *user_interface, point2d const &point) = 0;
	virtual void render(t_interface *user_interface) = 0;
};

template<typename t_interface>
class default_interaction_task : public interaction_task<t_interface>
{
public:
	virtual interaction_task<t_interface> *on_left_button_down(t_interface *user_interface, point2d const &point)
	{
		return NULL;
	}

	virtual interaction_task<t_interface> *on_left_button_up(t_interface *user_interface, point2d const &point)
	{
		return NULL;
	}

	virtual interaction_task<t_interface> *on_right_button_down(t_interface *user_interface, point2d const &point)
	{
		return NULL;
	}

	virtual interaction_task<t_interface> *on_right_button_up(t_interface *user_interface, point2d const &point)
	{
		return NULL;
	}

	virtual interaction_task<t_interface> *on_mouse_move(t_interface *user_interface, point2d const &point)
	{
		return NULL;
	}

	virtual void render(t_interface *user_interface)
	{
	}
};

#endif // __INTERACTION_TASK_H__
