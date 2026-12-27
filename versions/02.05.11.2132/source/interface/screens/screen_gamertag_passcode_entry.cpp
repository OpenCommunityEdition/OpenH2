/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/processes/controller_signin_process.h"
#include "interface/screens/screen_gamertag_passcode_entry.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "math/integer_math.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_gamertag_passcode_entry.cpp"

enum
{
	_gamertag_passcode_first_digit_bitmap = 4,

	k_not_a_passcode_button = 0xff
};

/* ---------- public code */

c_screen_widget *c_screen_gamertag_passcode_entry::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_gamertag_passcode_entry *screen = UI_NEW c_screen_gamertag_passcode_entry(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 24, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_gamertag_passcode_entry::c_screen_gamertag_passcode_entry(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_passcode_index(0)
{
	m_id = _screen_gamertag_passcode_entry;
	csmemset(m_passcode, 0, sizeof(m_passcode));
	csmemset(m_passcode_bitmaps, 0, sizeof(m_passcode_bitmaps));
}

void c_screen_gamertag_passcode_entry::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);

		for (short i = 0; i < NUMBEROF(m_passcode_bitmaps); i++)
		{
			m_passcode_bitmaps[i] = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, i + _gamertag_passcode_first_digit_bitmap, false);
			/* an original bug: this tests the array, not m_passcode_bitmaps[i], so a missing bitmap is never reported */
			match_vassert(THIS_FILE, 73, m_passcode_bitmaps != NULL, "failed to locate one of the passcode bitmap blocks in the screen tag");
		}
	}

	c_user_interface_widget::initialize();
}

bool c_screen_gamertag_passcode_entry::handle_event(s_event_record *event)
{
	bool handled = false;
	bool cancel = false;

	match_assert(THIS_FILE, 88, event!=NULL);

	if (event->type == _event_type_button_press)
	{
		if (event->component == _controller_component_button_b || event->component == _controller_component_button_back)
		{
			cancel = true;
		}
		else if (m_passcode_index < NUMBEROF(m_passcode))
		{
			byte const button_map[k_number_of_controller_components] =
			{
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				_gamepad_analog_button_x,
				_gamepad_analog_button_y,
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				_gamepad_analog_button_left_trigger,
				_gamepad_analog_button_right_trigger,
				_gamepad_binary_button_dpad_up,
				_gamepad_binary_button_dpad_down,
				_gamepad_binary_button_dpad_left,
				_gamepad_binary_button_dpad_right,
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				k_not_a_passcode_button,
				k_not_a_passcode_button
			};
			byte gamepad_button = button_map[event->component];

			if (gamepad_button != k_not_a_passcode_button)
			{
				if (m_passcode_bitmaps[m_passcode_index] != NULL)
				{
					m_passcode_bitmaps[m_passcode_index]->set_current_sprite_frame(1);
				}

				m_passcode[m_passcode_index] = online_gamepad_button_to_passcode_byte(gamepad_button);
				m_passcode_index++;

				if (m_passcode_index == NUMBEROF(m_passcode))
				{
					user_interface_controller_verify_xbox_live_account_passcode(event->controller, m_passcode);

					if (user_interface_controller_xbox_live_account_passcode_verified(event->controller))
					{
						match_assert(THIS_FILE, 140, user_interface_get_active_process(get_render_window()));
						match_assert(THIS_FILE, 141, user_interface_get_active_process(get_render_window())->get_process_id()==_process_controller_sign_in);

						c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_render_window());

						process->set_selected_gamertag();
						user_interface_go_back(get_channel(), get_render_window());
					}
					else
					{
						error(_error_silent, "invalid passcode entered for xbox live account");
						cancel = true;
					}
				}
			}
		}
	}

	if (cancel)
	{
		_XONLINE_USER xbox_live_account;
		s_screen_widget_setup_parameters parameters;

		csmemset(&xbox_live_account, 0, sizeof(xbox_live_account));
		user_interface_controller_set_xbox_live_account(event->controller, &xbox_live_account);
		parameters.flags = 0;
		parameters.controller_mask = (short)FLAG(event->controller);
		parameters.channel = _gameshell_dialog_channel;
		parameters.window_index = _console_window;
		csmemset(&parameters.state, NONE, sizeof(parameters.state));
		parameters.load_function = c_screen_gamertag_select::load;

		c_screen_widget *screen = parameters.load_function(&parameters);

		handled = screen != NULL;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}
