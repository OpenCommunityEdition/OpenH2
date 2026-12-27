#ifndef __SCREEN_ESRB_WARNING_H__
#define __SCREEN_ESRB_WARNING_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget_window.h"

/* ---------- classes */

/* The rating of the game: the first screen of the program, in English only. */
class c_screen_esrb_warning : public c_screen_widget
{
public:
	c_screen_esrb_warning(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	unsigned long m_start_time;
	unsigned long m_elapsed_time;
};

#endif // __SCREEN_ESRB_WARNING_H__
