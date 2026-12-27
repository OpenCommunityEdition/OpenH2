/*
SCREEN_ONLINE_Y_MENU_COLLAPSED_TAB.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_online_y_menu_collapsed_tab.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_online_y_menu_collapsed_tab.cpp"

/* ---------- public code */

c_screen_widget *c_screen_online_menu_collapsed::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_online_menu_collapsed *screen = UI_NEW(THIS_FILE, 22)
		c_screen_online_menu_collapsed(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 23, screen != NULL);
	screen->set_allocated(true);
	screen->initialize(parameters);
	return screen;
}

c_screen_online_menu_collapsed::c_screen_online_menu_collapsed(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_online_y_menu_gameshell_collapsed, channel, window_index, controller_mask)
{
}

void c_screen_online_menu_collapsed::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}
