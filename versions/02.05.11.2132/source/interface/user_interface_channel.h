#ifndef __USER_INTERFACE_CHANNEL_H__
#define __USER_INTERFACE_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "input/controllers.h"
#include "interface/user_interface.h"
#include "math/integer_math.h"

/* ---------- constants */

enum e_user_interface_channel
{
	_error_dialog_channel = 0,
	_gameshell_dialog_channel,
	_gameshell_screen_channel,
	_gameshell_background_channel,
	k_number_of_user_interface_channels
};

/* ---------- forward declarations */

class c_screen_widget;
class c_user_interface_process;
class c_user_interface_widget;
struct s_event_record;

/* ---------- classes */

/* The screens of one kind in one window: the one that is shown and those that come and go. */
class c_user_interface_channel
{
public:
	c_user_interface_channel();
	virtual void initialize();
	virtual void dispose();
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update();
	virtual void render(rectangle2d const *bounds);
	virtual void go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters);
	virtual void go_backward();
	virtual c_user_interface_process *get_active_process();
	virtual void dispose_screen(c_screen_widget *screen);

	bool process_one_event(s_event_record *event);
	void force_transition_out();
	bool can_handle_events();

	void set_window_index(e_window_index window_index)
	{
		m_window_index = window_index;
	}

	bool active()
	{
		return m_active_screen != NULL;
	}

	c_user_interface_widget *get_focused_widget()
	{
		return m_focused_widget;
	}

	void set_focused_widget(c_user_interface_widget *widget)
	{
		m_focused_widget = widget;
	}

protected:
	e_window_index m_window_index;
	c_screen_widget *m_active_screen;
	c_screen_widget *m_incoming_screen;
	s_screen_widget_setup_parameters m_incoming_screen_parameters;
	c_screen_widget *m_outgoing_screen;
	c_user_interface_widget *m_focused_widget;
};

#endif // __USER_INTERFACE_CHANNEL_H__
