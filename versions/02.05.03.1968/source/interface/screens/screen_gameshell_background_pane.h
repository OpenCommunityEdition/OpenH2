#ifndef __SCREEN_GAMESHELL_BACKGROUND_PANE_H__
#define __SCREEN_GAMESHELL_BACKGROUND_PANE_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_background_pane : public c_screen_widget
{
public:
	c_screen_background_pane(e_user_interface_channel channel, e_window_index window_index);

	virtual void allocate_interactive_child_widget_objects()
	{
	}

	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);
	static void set_animations_to_not_automatically_advance_keyframes(c_user_interface_widget *widget);
};

#endif // __SCREEN_GAMESHELL_BACKGROUND_PANE_H__
