#ifndef __SCREEN_NETWORK_TRANSITION_PROGRESS_H__
#define __SCREEN_NETWORK_TRANSITION_PROGRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_network_transition_progress : public c_screen_widget
{
public:
	c_screen_network_transition_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_network_transition_progress();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_network_transition_progress::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

#endif // __SCREEN_NETWORK_TRANSITION_PROGRESS_H__
