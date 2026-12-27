#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_squad_join_progress_dialog.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_custom_map_text.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_squad_join_progress_dialog.cpp"

/* ---------- public code */

c_screen_widget *c_screen_squad_join_progress_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_squad_join_progress_dialog *screen = UI_NEW(THIS_FILE, 22)
		c_screen_squad_join_progress_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 23, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_squad_join_progress_dialog::c_screen_squad_join_progress_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_squad_join_progress_dialog, channel, window_index, controller_mask)
{
}
