/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_aim_assist_setting.h"
#include "interface/screens/screen_invert_dual_wield_setting.h"
#include "interface/screens/screen_invert_look_setting.h"
#include "interface/screens/screen_keyboard_settings.h"
#include "interface/screens/screen_keyboard_settings_menu.h"
#include "interface/screens/screen_look_sensitivity.h"
#include "interface/screens/screen_restore_controller_defaults.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text_block.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_keyboard_settings_menu.cpp"

/* s_controller_settings.keyboard_preset, as in input_abstraction.cpp */
enum
{
	_keyboard_preset_standard = 0,
	_keyboard_preset_alternate,
	_keyboard_preset_left_handed,
	_keyboard_preset_left_handed_alternate,
	k_keyboard_preset_custom
};

/* ---------- public code */

c_keyboard_settings_menu_edit_list::c_keyboard_settings_menu_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_keyboard_settings_menu_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"keyboard settings edit list",
		k_number_of_keyboard_settings_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_keyboard_settings_menu_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 47, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	c_text_widget *setting_name_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	c_text_widget *setting_value_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false);
	string_id title_id;
	string_id value_id;

	switch (index)
	{
	case _keyboard_settings_menu_item_keyboard:
		title_id = _string_id_keyboard_settings_menu;
		switch (profile->controller_settings.keyboard_preset)
		{
		case _keyboard_preset_standard:
			value_id = _string_id_keyboard_settings_right_hold;
			break;
		case _keyboard_preset_alternate:
			value_id = _string_id_keyboard_settings_right_split;
			break;
		case _keyboard_preset_left_handed:
			value_id = _string_id_keyboard_settings_left_hold;
			break;
		case _keyboard_preset_left_handed_alternate:
			value_id = _string_id_keyboard_settings_left_split;
			break;
		case k_keyboard_preset_custom:
			value_id = _string_id_keyboard_settings_custom;
			break;
		default:
			value_id = _string_id_empty_string;
			break;
		}
		break;
	case _keyboard_settings_menu_item_look_sensitivity:
		title_id = _string_id_look_sensitivity;
		{
			short sensitivity = PIN(profile->controller_settings.mouse_look_sensitivity, 1, 10);
			switch (sensitivity)
			{
			case 1:
				value_id = _string_id_look_sensitivity_1;
				break;
			case 2:
				value_id = _string_id_look_sensitivity_2;
				break;
			case 3:
				value_id = _string_id_look_sensitivity_3;
				break;
			case 4:
				value_id = _string_id_look_sensitivity_4;
				break;
			case 5:
				value_id = _string_id_look_sensitivity_5;
				break;
			case 6:
				value_id = _string_id_look_sensitivity_6;
				break;
			case 7:
				value_id = _string_id_look_sensitivity_7;
				break;
			case 8:
				value_id = _string_id_look_sensitivity_8;
				break;
			case 9:
				value_id = _string_id_look_sensitivity_9;
				break;
			case 10:
				value_id = _string_id_look_sensitivity_10;
				break;
			default:
				value_id = _string_id_empty_string;
				break;
			}
		}
		break;
	case _keyboard_settings_menu_item_invert_look:
		title_id = _string_id_invert_look;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_mouse_invert_look) ?
			_string_id_enable :
			_string_id_disable;
		break;
	case _keyboard_settings_menu_item_invert_dual_wield:
		title_id = _string_id_mouse_button_inversion_menu_item;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_invert_dual_wield) ?
			_string_id_enable :
			_string_id_disable;
		break;
	case _keyboard_settings_menu_item_auto_level:
		title_id = _string_id_auto_center;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_mouse_autolevel) ?
			_string_id_enable :
			_string_id_disable;
		break;
	case _keyboard_settings_menu_item_restore_defaults:
		title_id = _string_id_restore_controller_defaults;
		value_id = _string_id_empty_string;
		break;
	default:
		title_id = _string_id_invalid;
		value_id = _string_id_empty_string;
		break;
	}

	if (setting_name_widget != NULL)
	{
		setting_name_widget->set_string_from_string_id(title_id);
	}
	if (setting_value_widget != NULL)
	{
		setting_value_widget->set_string_from_string_id(value_id);
	}
}

void c_keyboard_settings_menu_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(
			FLAG(event->controller),
			_user_interface_channel_gameshell_screen,
			_console_window,
			NULL);

		switch (index)
		{
		case _keyboard_settings_menu_item_keyboard:
			setup_parameters.m_load_function = c_screen_keyboard_settings_menu::load;
			break;
		case _keyboard_settings_menu_item_look_sensitivity:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_look_sensitivity_menu::load_for_mouse;
			break;
		case _keyboard_settings_menu_item_invert_look:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_invert_look_setting_menu::load_for_mouse;
			break;
		case _keyboard_settings_menu_item_invert_dual_wield:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_invert_dual_wield_setting_menu::load;
			break;
		case _keyboard_settings_menu_item_auto_level:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_auto_level_setting_menu::load_for_mouse;
			break;
		case _keyboard_settings_menu_item_restore_defaults:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_restore_controller_defaults_setting_menu::load_for_mouse;
			break;
		default:
			match_unreachable(THIS_FILE, 181);
			break;
		}

		if (setup_parameters.m_load_function != NULL)
		{
			setup_parameters.load();
		}
	}
}
