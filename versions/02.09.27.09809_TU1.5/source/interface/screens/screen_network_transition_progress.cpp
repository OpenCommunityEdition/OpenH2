/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "interface/screens/screen_network_transition_progress.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "simulation/simulation.h"
#include "sound/sound_classes.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_network_transition_progress.cpp"

/* ---------- public code */

c_screen_widget *c_screen_network_transition_progress::load(c_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);
	c_screen_network_transition_progress *screen = UI_NEW(THIS_FILE, 23)
		c_screen_network_transition_progress(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 24, screen!=NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_network_transition_progress::c_screen_network_transition_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_network_transition_progress, channel, window_index, controller_mask)
{
	if (game_is_multiplayer())
	{
		real fade_time = 1.0f;
		sound_class_set_gain("", 0.0f, fade_time);
	}
}

c_screen_network_transition_progress::~c_screen_network_transition_progress(void)
{
	if (game_is_multiplayer())
	{
		real fade_time = 1.0f;
		sound_class_set_gain("", 1.0f, fade_time);
	}
}

void c_screen_network_transition_progress::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

void c_screen_network_transition_progress::update()
{
	if (!get_current_animation_transitioning())
	{
		if (simulation_starting_up())
		{
			c_text_widget *status_text = try_and_get_nth_text_widget(1);
			c_bitmap_widget *progress_bitmap = try_and_get_nth_bitmap_widget(0);
			string_id status_string = _string_id_empty_string;
			real progress = 0.0f;
			user_interface_simulation_describe_status(&status_string, &progress);
			if (status_text != NULL && status_string != _string_id_empty_string)
			{
				status_text->set_string_from_string_id(status_string);
			}
			if (progress_bitmap != NULL)
			{
				progress_bitmap->set_progress(progress);
			}
		}
		else
		{
			transition_out();
		}
	}
	c_user_interface_widget::update();
}

bool c_screen_network_transition_progress::handle_event(s_event_record *event)
{
	bool handled = true;
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}
