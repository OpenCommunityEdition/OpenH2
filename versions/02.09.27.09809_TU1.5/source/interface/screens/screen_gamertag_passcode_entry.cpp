/*
SCREEN_GAMERTAG_PASSCODE_ENTRY.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_gamertag_passcode_entry.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "networking/online/online_account_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_gamertag_passcode_entry.cpp"

enum
{
	_gamertag_passcode_first_digit_bitmap = 4,

	k_not_a_passcode_button = 0xff
};

/* ---------- public code */

c_screen_widget *c_screen_gamertag_passcode_entry::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_gamertag_passcode_entry *screen = UI_NEW(THIS_FILE, 24)
		c_screen_gamertag_passcode_entry(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 25, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_gamertag_passcode_entry::c_screen_gamertag_passcode_entry(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_gamertag_passcode_entry, channel, window_index, controller_mask),
	m_passcode_index(0)
{
}

void c_screen_gamertag_passcode_entry::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);

	for (short i = 0; i < NUMBEROF(m_passcode_bitmaps); i++)
	{
		m_passcode_bitmaps[i] = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, i + _gamertag_passcode_first_digit_bitmap, false);
		/* an original bug: this tests the array, not m_passcode_bitmaps[i], so a missing bitmap is never reported */
		match_vwarn(
			THIS_FILE,
			68,
			m_passcode_bitmaps != NULL,
			"failed to locate one of the passcode bitmap blocks in the screen tag");
	}

	c_user_interface_widget::initialize();
}

bool c_screen_gamertag_passcode_entry::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 81, event!=NULL);

	switch (event->component)
	{
	case _controller_component_button_b:
	case _controller_component_button_back:
		transition_out();
		break;
	case _controller_component_button_x:
	case _controller_component_button_y:
	case _controller_component_button_left_trigger:
	case _controller_component_button_right_trigger:
	case _controller_component_button_dpad_up:
	case _controller_component_button_dpad_down:
	case _controller_component_button_dpad_left:
	case _controller_component_button_dpad_right:
		if (m_passcode_index < NUMBEROF(m_passcode))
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
					c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
					if (sign_in_setup->verify_passcode(m_passcode))
					{
						sign_in_setup->sign_in(NULL);
						user_interface_go_back(get_channel(), get_render_window());
					}
					else
					{
						display_error_dialog_ok(
							_user_interface_channel_game_error,
							_ui_error_xblive_invalid_passcode,
							_console_window,
							(short)FLAG(event->controller),
							NULL,
							NULL);
						user_interface_go_back(get_channel(), get_render_window());
					}
				}
			}
		}
		break;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}
