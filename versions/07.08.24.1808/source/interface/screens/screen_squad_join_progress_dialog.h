#ifndef __SCREEN_SQUAD_JOIN_PROGRESS_DIALOG_H__
#define __SCREEN_SQUAD_JOIN_PROGRESS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_squad_join_progress_dialog : public c_screen_widget
{
public:
	c_screen_squad_join_progress_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual bool handle_event(s_event_record *event)
	{
		return true;
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_squad_join_progress_dialog::load;
	}

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void update();

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

/* ---------- prototypes */

void user_interface_display_squad_join_progress_dialog(void);

#endif // __SCREEN_SQUAD_JOIN_PROGRESS_DIALOG_H__
