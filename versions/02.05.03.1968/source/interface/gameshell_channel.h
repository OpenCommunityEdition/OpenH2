#ifndef __GAMESHELL_CHANNEL_H__
#define __GAMESHELL_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"

/* ---------- classes */

/* Remembers the screens that lead to the one that is shown. */
class c_gameshell_channel : public c_user_interface_channel
{
public:
	struct s_widget_stack_node
	{
		s_widget_stack_node *next;
		s_screen_widget_setup_parameters parameters;
	};

	c_gameshell_channel();
	virtual void initialize();
	virtual void dispose_from_old_map();
	virtual void go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters);
	virtual void go_backward();
	virtual c_user_interface_process *get_active_process();

	void push_widget(s_screen_widget_setup_parameters *parameters);
	void pop_widget(s_screen_widget_setup_parameters *parameters);
	void dispose_widget_stack();

private:
	s_widget_stack_node *m_widget_stack;
};

#endif // __GAMESHELL_CHANNEL_H__
