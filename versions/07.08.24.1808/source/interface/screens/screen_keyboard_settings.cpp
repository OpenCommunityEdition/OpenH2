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

#define THIS_FILE "..\\interface\\screens\\screen_keyboard_settings.cpp"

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

long c_screen_keyboard_settings_menu::get_control_for_row(long row)
{
	long control = NONE;

	switch (row)
	{
	case 0:
		control = _extended_button_move_forward;
		break;
	case 1:
		control = _extended_button_move_backward;
		break;
	case 2:
		control = _extended_button_strafe_left;
		break;
	case 3:
		control = _extended_button_strafe_right;
		break;
	case 4:
		control = _button_jump;
		break;
	case 5:
		control = _button_crouch;
		break;
	case 6:
		control = _button_melee_attack;
		break;
	case 7:
		control = _button_reload;
		break;
	case 8:
		control = _button_switch_weapon;
		break;
	case 9:
		control = _button_text_chat_toggle;
		break;
	case 10:
		control = _button_pick_up_secondary_weapon;
		break;
	case 11:
		control = _button_put_away_or_drop_secondary_weapon;
		break;
	case 12:
		control = _button_enter_vehicle;
		break;
	case 13:
		control = _button_switch_grenade;
		break;
	case 14:
		control = _button_flashlight;
		break;
	case 15:
		control = _button_touch_device;
		break;
	}

	return control;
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

c_text_widget *c_screen_keyboard_settings_menu::get_text_widget_for_mouse_row(long row)
{
	return try_and_get_nth_text_widget(row + 16);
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

string_id keyboard_settings_get_control_string_id(long control)
{
	string_id string = _string_id_empty_string;

	switch (control)
	{
	case _extended_button_strafe_left:
		string = _string_id_keyboard_settings_strafe_left;
		break;
	case _extended_button_strafe_right:
		string = _string_id_keyboard_settings_strafe_right;
		break;
	case _extended_button_move_forward:
		string = _string_id_keyboard_settings_move_forward;
		break;
	case _extended_button_move_backward:
		string = _string_id_keyboard_settings_move_back;
		break;
	case _button_jump:
		string = _string_id_keyboard_settings_jump;
		break;
	case _button_crouch:
		string = _string_id_keyboard_settings_crouch;
		break;
	case _extended_button_mouse_pitch_forward:
		string = _string_id_keyboard_settings_look_up;
		break;
	case _extended_button_mouse_pitch_backward:
		string = _string_id_keyboard_settings_look_down;
		break;
	case _extended_button_mouse_yaw_left:
		string = _string_id_keyboard_settings_look_left;
		break;
	case _extended_button_mouse_yaw_right:
		string = _string_id_keyboard_settings_look_right;
		break;
	case _button_fire:
		string = _string_id_keyboard_settings_fire;
		break;
	case _button_throw_grenade:
		string = _string_id_keyboard_settings_throw_grenade;
		break;
	case _button_switch_grenade:
		string = _string_id_keyboard_settings_switch_grenade;
		break;
	case _button_switch_weapon:
		string = _string_id_keyboard_settings_switch_weapon;
		break;
	case _button_melee_attack:
		string = _string_id_keyboard_settings_melee_attack;
		break;
	case _button_pick_up_primary_weapon:
		string = _string_id_keyboard_settings_pickup_weapon;
		break;
	case _button_reload:
		string = _string_id_keyboard_settings_reload;
		break;
	case _button_dual_wield_secondary_fire:
		string = _string_id_keyboard_settings_dual_left_weapon;
		break;
	case _button_pick_up_secondary_weapon:
		string = _string_id_keyboard_settings_dual_pickup;
		break;
	case _button_trade_weapon:
		string = _string_id_keyboard_settings_exchange_weapon;
		break;
	case _button_put_away_or_drop_secondary_weapon:
		string = _string_id_keyboard_settings_drop_weapon;
		break;
	case _button_enter_vehicle:
		string = _string_id_keyboard_settings_enter_vehicle;
		break;
	case _button_exit_vehicle:
		string = _string_id_keyboard_settings_exit_vehicle;
		break;
	case _button_brake:
		string = _string_id_keyboard_settings_brake;
		break;
	case _button_e_brake:
		string = _string_id_keyboard_settings_emergency_brake;
		break;
	case _button_trick:
		string = _string_id_keyboard_settings_banshee_roll;
		break;
	case _button_vehicle_primary_fire:
		string = _string_id_keyboard_settings_vehicle_primary;
		break;
	case _button_vehicle_secondary_fire:
		string = _string_id_keyboard_settings_vehicle_secondary;
		break;
	case _button_flip_vehicle:
		string = _string_id_keyboard_settings_flip_vehicle;
		break;
	case _button_speed_boost:
		string = _string_id_keyboard_settings_ghost_boost;
		break;
	case _button_banshee_bomb:
		string = _string_id_keyboard_settings_banshee_bomb;
		break;
	case _button_touch_device:
		string = _string_id_keyboard_settings_using_device;
		break;
	case _button_flashlight:
		string = _string_id_keyboard_settings_flashlight;
		break;
	case _button_scope_zoom:
		string = _string_id_keyboard_settings_zoom;
		break;
	case _button_scope_zoom_in:
		string = _string_id_keyboard_settings_zoom_in;
		break;
	case _button_scope_zoom_out:
		string = _string_id_keyboard_settings_zoom_out;
		break;
	case _button_text_chat_toggle:
		string = _string_id_keyboard_settings_global_chat;
		break;
	case _button_text_chat_team:
		string = _string_id_keyboard_settings_team_chat;
		break;
	case _button_back:
		string = _string_id_keyboard_settings_multiplayer_scoreboard;
		break;
	case _button_team_voice:
		string = _string_id_keyboard_settings_push_to_talk;
		break;
	}

	return string;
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

void keyboard_settings_get_button_string(char control, c_static_wchar_string<512> *text, wchar_t const *hold_format, char button_index, gamepad_input_preferences const *preferences)
{
	c_static_wchar_string<512> button_text;

	text->clear();

	if (preferences->controls[control].buttons[button_index].msec_held == 0)
	{
		user_interface_get_control_button_text(preferences, control, text, 0, button_index);
	}
	else
	{
		user_interface_get_control_button_text(preferences, control, &button_text, 0, button_index);

		wchar_t *marker = (wchar_t *)wcsstr(hold_format, g_hold_format_button);

		if (marker != NULL)
		{
			*marker = L'\0';
		}

		text->append(hold_format);
		text->append(button_text);

		if (marker != NULL)
		{
			text->append(marker + wcslen(g_hold_format_button));
		}
	}
}

void c_screen_keyboard_settings_menu::post_initialize()
{
	if (m_in_game)
	{
		set_tab_widgets(try_and_get_nth_bitmap_widget(6), try_and_get_nth_bitmap_widget(7));
	}

	s_player_profile *profile = user_interface_get_edit_player_profile();

	if (profile != NULL)
	{
		switch (profile->controller_settings.keyboard_preset)
		{
		case 0:
			m_edit_list.restore_focused_list_item_by_absolute_index(_keyboard_settings_item_right_hold);
			break;
		case 1:
			m_edit_list.restore_focused_list_item_by_absolute_index(_keyboard_settings_item_right_split);
			break;
		case 2:
			m_edit_list.restore_focused_list_item_by_absolute_index(_keyboard_settings_item_left_hold);
			break;
		case k_custom_keyboard_preset:
			m_edit_list.restore_focused_list_item_by_absolute_index(_keyboard_settings_item_custom);
			break;
		default:
			m_edit_list.restore_focused_list_item_by_absolute_index(_keyboard_settings_item_right_hold);
			break;
		}
	}

	c_screen_widget::post_initialize();
}

void c_screen_keyboard_settings_menu::update()
{
	if (get_first_responding_controller() != k_no_controller)
	{
		long item_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(m_edit_list.get_focused_item_index());

		if (item_index != m_displayed_item_index)
		{
			update_flavor_items_for_list_item_index(m_edit_list.get_focused_item_index());

			bool custom = item_index == _keyboard_settings_item_custom;

			if (!custom)
			{
				input_abstraction_get_default_preferences(&m_preferences, _joystick_preset_standard, _button_preset_standard, (byte)item_index, false);
			}
			else
			{
				s_player_profile *profile = user_interface_get_edit_player_profile();

				match_assert(THIS_FILE, 220, profile);

				profile->controller_settings.keyboard_preset = k_custom_keyboard_preset;
				input_abstraction_controller_settings_to_preferences(&m_preferences, &profile->controller_settings);
			}

			c_static_wchar_string<512> button_text;
			c_static_wchar_string<512> text;

			for (long row = 0; row < k_number_of_keyboard_settings_rows; row++)
			{
				if (!m_in_game || row < 14)
				{
					c_text_widget *text_widget = get_text_widget_for_row(row);

					if (text_widget != NULL)
					{
						byte control = (byte)get_control_for_row(row);

						match_vassert(THIS_FILE, 246, control == NONE || (control >= 0 && control < NUMBEROF(m_preferences.controls)),
							"control == NONE || (control >= 0 && control < _countof(m_preferences.game_controls_to_hardware))");

						long button_index = keyboard_settings_find_button(0, control, &m_preferences, true);

						if (control != NONE && m_preferences.controls[control].button_count > button_index && button_index != NONE)
						{
							text.set(text_widget->get_text()->get_string());
							text_widget->set_string_from_string_id(_string_id_keyboard_settings_hold_button);
							keyboard_settings_get_button_string(control, &button_text, text_widget->get_text()->get_string(), (char)button_index, &m_preferences);
						}
						else
						{
							button_text.set(L"");
						}

						button_text.append(text);
						text_widget->get_text()->set_string(button_text);
					}
				}
			}

			if (custom)
			{
				for (long row = 0; row < k_number_of_keyboard_settings_mouse_rows; row++)
				{
					c_text_widget *text_widget = get_text_widget_for_mouse_row(row);

					text.set(text_widget->get_text()->get_string());

					long control = get_control_for_mouse_row(row);

					if (control == NONE)
					{
						text_widget->get_text()->set_string(L"");
					}
					else
					{
						text_widget->append_string_from_string_id(keyboard_settings_get_control_string_id(control));
					}
				}
			}

			m_displayed_item_index = item_index;
		}

		if (m_in_game)
		{
			set_tab_widgets(try_and_get_nth_bitmap_widget(6), try_and_get_nth_bitmap_widget(7));
		}
	}

	c_user_interface_widget::update();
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
