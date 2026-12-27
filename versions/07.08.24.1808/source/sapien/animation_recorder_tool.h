#ifndef __ANIMATION_RECORDER_TOOL_H__
#define __ANIMATION_RECORDER_TOOL_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/selection_user_interface.h"

#include <deque>

/* ---------- types */

/* Records what the user does with a unit in the game view as a recorded animation of the scenario. */
class animation_recorder_tool : public selection_user_interface
{
public:
	class task
	{
	public:
		virtual bool can_activate() = 0;
		virtual void initialize() = 0;
		virtual bool update(bool stop) = 0;
		virtual void dispose() = 0;
	};

	animation_recorder_tool();

	virtual void activate();
	virtual void deactivate();
	virtual void render();

	virtual void update(bit_vector const &invalid_items)
	{
	}

	virtual void reset();

	virtual void on_new_item(new_item_transaction const &transaction)
	{
	}

	virtual void on_delete_selected_items(delete_item_transaction const &transaction)
	{
	}

	virtual void on_set_selection(select_item_transaction const &transaction)
	{
	}

	virtual void on_activate_selection(select_item_transaction const &transaction)
	{
	}

	virtual void on_kill_focus();
	virtual void on_left_button_down(point2d const &point);

	virtual void on_left_button_up(point2d const &point)
	{
	}

	virtual void on_right_button_down(point2d const &point)
	{
	}

	virtual void on_right_button_up(point2d const &point)
	{
	}

	virtual void on_mouse_move(point2d const &point)
	{
	}

	virtual void on_key_down(int key);
	virtual void update_tick();

private:
	short m_object_name_index;
	short m_selection_ticks;
	std::deque<boost::shared_ptr<task> > m_tasks;
	task *m_current_task;
};

/* ---------- prototypes */

bool cinema_tool_initialize(void);
void cinema_tool_dispose(void);
void cinema_tool_update(void);
LRESULT CALLBACK cinema_tool_window_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam, BOOL *handled);
void cinema_tool_activate(void);
void cinema_tool_deactivate(void);

#endif // __ANIMATION_RECORDER_TOOL_H__
