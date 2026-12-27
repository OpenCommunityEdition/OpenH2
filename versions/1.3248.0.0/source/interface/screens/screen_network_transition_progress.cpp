#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_network_transition_progress.cpp"

/* ---------- public code */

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

bool c_screen_network_transition_progress::handle_event(s_event_record *event)
{
	bool handled = true;
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}
