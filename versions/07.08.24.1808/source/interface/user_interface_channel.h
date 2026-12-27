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
	_user_interface_channel_none = NONE,

	_user_interface_channel_hardware_error = 0,
	_user_interface_channel_game_error,
	_user_interface_channel_virtual_keyboard,
	_user_interface_channel_gameshell_dialog,
	_user_interface_channel_online_menu,
	_user_interface_channel_gameshell_screen,
	_user_interface_channel_gameshell_background,
	k_number_of_user_interface_channels
};

/* ---------- forward declarations */

class c_screen_widget;
class c_user_interface_widget;
struct s_event_record;

/* ---------- classes */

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
	virtual void go_forward(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters);
	virtual void go_backward();
	virtual void dispose_screen(c_screen_widget *screen);
	virtual void prepare_for_tag_reload();
	virtual void recover_from_tag_load();

	bool process_one_event(s_event_record *event);
	void force_transition_out();
	bool can_handle_events_right_now();
	bool responding_to_specific_controller(e_controller_index controller_index);
	bool responding_to_specific_controller_and_not_any_controller(e_controller_index controller_index);
	void dispose_outgoing_screens_immediately();
	void set_unresponsive_to_controller(e_controller_index controller_index);
	void set_focused_widget(e_user_interface_focus focus, c_user_interface_widget *widget);

	/* the form of 2004, until user_interface.cpp is converted */
	void set_focused_widget(c_user_interface_widget *widget)
	{
		set_focused_widget(_user_interface_focus_controller, widget);
	}

	void get_mouse_focus_state(bool *has_focused_widget, bool *cursor_on_focused_widget); /* new in 2007, the names of these two are ours */
	bool update_mouse_focus();
	void transition_out();
	static void user_interface_channel_render_internal(rectangle2d const *bounds, c_screen_widget *screen);

	void set_window_index(e_window_index window_index)
	{
		m_window_index = window_index;
	}

	void clear_focused_widgets(); /* the name is ours */

	bool active()
	{
		return m_active_screen != NULL || m_incoming_screen != NULL;
	}

	c_user_interface_widget *get_focused_widget(e_user_interface_focus focus)
	{
		return m_focused_widgets[focus];
	}

	c_user_interface_widget *get_focused_widget()
	{
		return m_focused_widgets[_user_interface_focus_controller];
	}

	c_screen_widget *get_active_screen()
	{
		return m_active_screen;
	}

	c_screen_widget *get_incoming_screen()
	{
		return m_incoming_screen;
	}

	c_screen_widget *get_outgoing_screen()
	{
		return m_outgoing_screen;
	}

protected:
	e_window_index m_window_index;
	c_screen_widget *m_active_screen;
	c_screen_widget *m_incoming_screen;
	c_screen_widget_setup_parameters m_incoming_screen_parameters;
	c_screen_widget *m_outgoing_screen;
	c_user_interface_widget *m_focused_widgets[k_number_of_user_interface_focuses];
};

class c_channel_with_history : public c_user_interface_channel
{
public:
	struct s_widget_stack_node
	{
		s_widget_stack_node() :
			parameters()
		{
		}

		s_widget_stack_node *next;
		c_screen_widget_setup_parameters parameters;
		e_screen_id screen_id;
	};

	c_channel_with_history();
	virtual void initialize();
	virtual void dispose_from_old_map();
	virtual void go_forward(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters);
	virtual void go_backward();
	virtual void prepare_for_tag_reload();
	virtual void go_backward_multiple(short number_of_steps);
	virtual short go_backward_to_screen(e_screen_id screen_id);

	void push_widget(c_screen_widget_setup_parameters *parameters, e_screen_id screen_id);
	void pop_widget(c_screen_widget_setup_parameters *parameters);
	void dispose_widget_stack();
	long get_history_stack_depth();

protected:
	s_widget_stack_node *m_widget_stack;
	bool m_transition_out_when_empty;
	bool m_preparing_for_tag_reload;
};

#endif // __USER_INTERFACE_CHANNEL_H__
