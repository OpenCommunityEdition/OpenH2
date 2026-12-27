#include "mcc/vista.h"

/*
SCREEN_KEYBOARD_SETTINGS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_keyboard_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_keyboard_settings.cpp"

/* ---------- globals */

/* where the text of a button that has to be held gets the name of the button */
static wchar_t const *g_hold_format_button = L"@";

long c_screen_keyboard_settings_menu::m_previous_keyboard_preset;
e_window_index c_screen_keyboard_settings_menu::m_advanced_window_index;
long c_screen_keyboard_settings_menu::m_keyboard_preset;

/* ---------- public code */

c_keyboard_settings_edit_list::c_keyboard_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_keyboard_settings_edit_list::setting_selected),
	m_lowercase(true)
{
	m_list_data = user_interface_data_new_tracked("keyboard settings edit list", k_number_of_keyboard_settings_items, sizeof(s_list_item_datum), THIS_FILE, 28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_keyboard_settings_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 47, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;

	if (text_widget != NULL)
	{
		if (m_lowercase)
		{
			switch (index)
			{
			case _keyboard_settings_item_right_hold:
				string = _string_id_keyboard_settings_right_hold_lowercase;
				break;
			case _keyboard_settings_item_right_split:
				string = _string_id_keyboard_settings_right_split_lowercase;
				break;
			case _keyboard_settings_item_left_hold:
				string = _string_id_keyboard_settings_left_hold_lowercase;
				break;
			case _keyboard_settings_item_custom:
				string = _string_id_keyboard_settings_custom_lowercase;
				break;
			default:
				string = _string_id_invalid;
				break;
			}
		}
		else
		{
			switch (index)
			{
			case _keyboard_settings_item_right_hold:
				string = _string_id_keyboard_settings_right_hold;
				break;
			case _keyboard_settings_item_right_split:
				string = _string_id_keyboard_settings_right_split;
				break;
			case _keyboard_settings_item_left_hold:
				string = _string_id_keyboard_settings_left_hold;
				break;
			case _keyboard_settings_item_custom:
				string = _string_id_keyboard_settings_custom;
				break;
			default:
				string = _string_id_invalid;
				break;
			}
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_keyboard_settings_edit_list::setting_selected(s_event_record * const &event, long const &data_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	byte previous_keyboard_preset = profile->controller_settings.keyboard_preset;
	byte keyboard_preset;

	switch (index)
	{
	case _keyboard_settings_item_right_hold:
		keyboard_preset = 0;
		break;
	case _keyboard_settings_item_right_split:
		keyboard_preset = 1;
		break;
	case _keyboard_settings_item_left_hold:
		keyboard_preset = 2;
		break;
	case _keyboard_settings_item_custom:
		keyboard_preset = k_custom_keyboard_preset;
		break;
	default:
		keyboard_preset = 0;
		break;
	}

	c_screen_keyboard_settings_menu::set_keyboard_preset(keyboard_preset);
	c_screen_keyboard_settings_menu::set_previous_keyboard_preset(previous_keyboard_preset);
	load_advanced_keyboard_settings(event->controller);
}

c_text_widget *c_screen_keyboard_settings_menu::get_text_widget_for_row(long row)
{
	if (row <= 12)
	{
		return try_and_get_nth_text_widget(row + 3);
	}
	else if (m_in_game && row >= 14)
	{
		return NULL;
	}
	else
	{
		return try_and_get_nth_text_widget(row + 7);
	}
}

long keyboard_settings_find_button(long n, char control, gamepad_input_preferences const *preferences, bool first_if_missing)
{
	long result = NONE;

	if (control == NONE)
	{
		return NONE;
	}

	long first = NONE;

	for (long index = 0; index < preferences->controls[control].button_count; index++)
	{
		if (preferences->controls[control].buttons[index].device == _input_device_mouse ||
			preferences->controls[control].buttons[index].device == _input_device_keyboard)
		{
			if (n == 0)
			{
				result = index;
				break;
			}

			if (first_if_missing && first == NONE)
			{
				first = index;
				result = index;
			}

			n--;
		}
	}

	return result;
}

void keyboard_settings_find_controls(long button, long device, gamepad_input_preferences const *preferences, long *controls, long maximum_control_count)
{
	for (long index = 0; index < maximum_control_count; index++)
	{
		controls[index] = NONE;
	}

	long count = 0;

	for (long control = 0; control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS && count < maximum_control_count; control++)
	{
		for (long index = 0; index < preferences->controls[control].button_count; index++)
		{
			if (preferences->controls[control].buttons[index].device == device && preferences->controls[control].buttons[index].button == button)
			{
				controls[count++] = control;
				break;
			}
		}
	}

}

bool control_is_primary_fire(long control)
{
	bool result = false;

	if (control == _button_fire || control == _button_dual_wield_secondary_fire)
	{
		result = true;
	}

	return result;
}

long c_screen_keyboard_settings_menu::get_control_for_mouse_row(long row)
{
	long controls[10];
	long button = NONE;

	switch (row)
	{
	case 0:
		button = 12;
		break;
	case 1:
		button = 1;
		break;
	case 2:
		button = 2;
		break;
	case 3:
		button = 0;
		break;
	}

	keyboard_settings_find_controls(button, _input_device_mouse, &m_preferences, controls, NUMBEROF(controls));

	long result = controls[0];

	for (long index = 0; index < 10 && controls[index] != NONE; index++)
	{
		if (control_is_primary_fire(controls[index]))
		{
			result = controls[index];
		}
	}

	return result;
}

bool c_screen_keyboard_settings_menu::handle_event(s_event_record *event)
{
	bool handled = handle_mouse_event_for_tabs(event);

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);

		if (!handled)
		{
			switch (event->type)
			{
			case _event_type_tab_left:
				m_edit_list.advance_list(-1);
				handled = true;
				break;
			case _event_type_tab_right:
				m_edit_list.advance_list(1);
				handled = true;
				break;
			}
		}
	}

	return handled;
}

c_text_widget *c_screen_keyboard_settings_menu::get_text_widget_for_mouse_row(long row)
{
	return try_and_get_nth_text_widget(row + 16);
}
