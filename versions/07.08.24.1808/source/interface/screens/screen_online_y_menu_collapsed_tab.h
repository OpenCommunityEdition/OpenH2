#ifndef __SCREEN_ONLINE_Y_MENU_COLLAPSED_TAB_H__
#define __SCREEN_ONLINE_Y_MENU_COLLAPSED_TAB_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_online_menu_collapsed : public c_screen_widget
{
public:
	c_screen_online_menu_collapsed(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

#endif // __SCREEN_ONLINE_Y_MENU_COLLAPSED_TAB_H__
