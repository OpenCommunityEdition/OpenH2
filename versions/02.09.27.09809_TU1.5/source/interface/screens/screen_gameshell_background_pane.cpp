/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_gameshell_background_pane.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_gameshell_background_pane.cpp"

/* ---------- public code */

c_screen_background_pane::c_screen_background_pane(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(_screen_gameshell_background_pane, channel, window_index, 0)
{
}

void c_screen_background_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };

	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
	set_current_animation_from_tag_recursive(_widget_animation_state_idle);
	set_animations_to_not_automatically_advance_keyframes(this);
}

c_screen_widget *c_screen_background_pane::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_background_pane *screen = UI_NEW(THIS_FILE, 56)
		c_screen_background_pane(parameters->m_channel, parameters->m_window_index);

	match_assert(THIS_FILE, 57, screen!=NULL);
	screen->set_allocated(true);
	return screen;
}

void c_screen_background_pane::set_animations_to_not_automatically_advance_keyframes(c_user_interface_widget *widget)
{
	match_assert(THIS_FILE, 66, widget != NULL);

	widget->set_animation_flag(_widget_animation_dont_auto_advance_keyframes_bit, true);

	for (c_user_interface_widget *child = widget->get_children(); child != NULL; child = child->get_next())
	{
		set_animations_to_not_automatically_advance_keyframes(child);
	}
}
