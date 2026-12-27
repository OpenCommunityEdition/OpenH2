#include "mcc/vista.h"

/*
SCREEN_ESRB_WARNING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_esrb_warning.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "main/main.h"
#include "networking/network_time.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_esrb_warning.cpp"

enum
{
	k_esrb_warning_milliseconds = 8000
};

/* ---------- public code */

c_screen_esrb_warning::c_screen_esrb_warning(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_esrb_warning, channel, window_index, controller_mask),
	m_elapsed_time(0)
{
}

void c_screen_esrb_warning::update()
{
	m_elapsed_time = network_time_since(m_start_time);

	if (m_elapsed_time >= k_esrb_warning_milliseconds || get_current_language() != _language_english)
	{
		try_and_get_nth_text_widget(1)->set_visible(false);
		main_menu_launch();
	}

	c_user_interface_widget::update();
}

bool c_screen_esrb_warning::handle_event(s_event_record *event)
{
	return true;
}

c_screen_widget *c_screen_esrb_warning::load(c_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);

	c_screen_esrb_warning *screen = UI_NEW(THIS_FILE, 28)
		c_screen_esrb_warning(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 29, screen != NULL);

	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}
