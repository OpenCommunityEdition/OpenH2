/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_gameshell_background_pane.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_gameshell_background_pane.cpp"

/* ---------- public code */

c_screen_background_pane::c_screen_background_pane(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE)
{
	m_id = _screen_gameshell_background_pane;
}

void c_screen_background_pane::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(_screen_gameshell_background_pane);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}

	c_user_interface_widget::initialize();
	set_current_animation_from_tag_recursive(_widget_animation_state_idle);
	set_animations_to_not_automatically_advance_keyframes(this);
}

c_screen_widget *c_screen_background_pane::load(s_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 63, !"this should never be called - this isn't a normal ui screen");

	return NULL;
}

void c_screen_background_pane::set_animations_to_not_automatically_advance_keyframes(c_user_interface_widget *widget)
{
	match_assert(THIS_FILE, 71, widget != NULL);

	widget->set_animation_flag(_widget_animation_dont_auto_advance_keyframes_bit, true);

	for (c_user_interface_widget *child = widget->get_children(); child != NULL; child = child->get_next())
	{
		set_animations_to_not_automatically_advance_keyframes(child);
	}
}
