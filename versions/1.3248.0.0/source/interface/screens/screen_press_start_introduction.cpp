#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cache/tnp_cache_engine.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_press_start_introduction.cpp"

enum
{
	k_fade_in_delay_milliseconds = 500,
	k_fade_in_milliseconds = 2000
};

/* ---------- prototypes */

extern "C" unsigned long __stdcall XNotifyDelayUI(unsigned long milliseconds);

bool confirmed_exit_game(e_controller_index controller_index);
bool start_screen_signin_callback(e_controller_index controller_index);

/* ---------- globals */

static bool g_notification_ui_enabled = false;
static bool g_fading_in = true;

/* ---------- public code */

c_screen_widget *c_screen_press_start_introduction::load(c_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);

	c_screen_press_start_introduction *screen = UI_NEW(THIS_FILE, 38)
		c_screen_press_start_introduction(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 39, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_press_start_introduction::c_screen_press_start_introduction(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_press_start_introduction, channel, window_index, controller_mask),
	m_start_button(0, controller_mask),
	m_start_button_pressed_slot(this, &c_screen_press_start_introduction::start_button_pressed),
	m_start_pressed(false)
{
}

bool c_screen_press_start_introduction::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 487, event!=NULL);
	match_assert(THIS_FILE, 489, event->type==_event_type_automation);

	if (event->event_value == _automation_mode_matchmaking)
	{
		_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS];
		long available_account_count = online_enumerate_accounts(k_any_controller, accounts);
		long desired_local_user_count = user_interface_get_automation_desired_local_user_count();
		long signed_in_live_account_count = user_interface_controller_get_signed_in_live_account_count();

		if (available_account_count >= desired_local_user_count)
		{
			if (signed_in_live_account_count < desired_local_user_count)
			{
				e_controller_index available_controller = k_no_controller;
				for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
					controller != k_no_controller;
					controller = user_interface_controller_get_next_controller(controller))
				{
					if (!user_interface_controller_xbox_live_account_signed_in(controller))
					{
						available_controller = controller;
						break;
					}
				}

				user_interface_set_automation_desired_controller_player_profile(available_controller, "player", "fakeplayer");
			}
		}
		else
		{
			error(
				_error_silent,
				"###automation error: attempting to log on %d live account users but only found %d live accountson the local box",
				desired_local_user_count,
				available_account_count);
			user_interface_set_automation_mode(_automation_mode_none);
		}

		handled = true;
	}

	return handled;
}

void c_screen_press_start_introduction::start_button_pressed(s_event_record *const &event, short const &button_index)
{
	m_start_pressed = true;
	m_start_event = *event;
}
