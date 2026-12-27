/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_aim_assist_setting.h"
#include "interface/screens/screen_button_settings.h"
#include "interface/screens/screen_controller_settings_menu.h"
#include "interface/screens/screen_controller_vibration_setting.h"
#include "interface/screens/screen_invert_look_setting.h"
#include "interface/screens/screen_look_sensitivity.h"
#include "interface/screens/screen_restore_controller_defaults.h"
#include "interface/screens/screen_thumbstick_settings.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_controller_settings_menu.cpp"

/* ---------- public code */

c_controller_settings_edit_list::c_controller_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_controller_settings_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"controller settings edit list",
		k_number_of_controller_settings_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		34);
	match_assert(THIS_FILE, 35, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_controller_settings_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 53, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	c_text_widget *setting_name_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	c_text_widget *setting_value_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false);
	string_id title_id;
	string_id value_id;

	switch (index)
	{
	case _controller_settings_menu_item_thumbsticks:
		title_id = _string_id_thumbstick_settings;
		switch (profile->controller_settings.joystick_preset)
		{
		case _joystick_preset_standard:
			value_id = _string_id_default;
			break;
		case _joystick_preset_south_paw:
			value_id = _string_id_southpaw;
			break;
		case _joystick_preset_legacy:
			value_id = _string_id_legacy;
			break;
		case _joystick_preset_legacy_south_paw:
			value_id = _string_id_legacy_southpaw;
			break;
		default:
			value_id = _string_id_empty_string;
			break;
		}
		break;
	case _controller_settings_menu_item_buttons:
		title_id = _string_id_button_settings;
		switch (profile->controller_settings.button_preset)
		{
		case _button_preset_standard:
			value_id = _string_id_default;
			break;
		case _button_preset_south_paw:
			value_id = _string_id_south_paw;
			break;
		case _button_preset_boxer:
			value_id = _string_id_boxer;
			break;
		case _button_preset_green_thumb:
			value_id = _string_id_green_thumb;
			break;
		default:
			value_id = _string_id_empty_string;
			break;
		}
		break;
	case _controller_settings_menu_item_look_sensitivity:
		title_id = _string_id_look_sensitivity;
		{
			short sensitivity = PIN(profile->controller_settings.look_sensitivity, 1, 10);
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
	case _controller_settings_menu_item_invert_look:
		title_id = _string_id_invert_look;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_invert_look) ?
			_string_id_enable :
			_string_id_disable;
		break;
	case _controller_settings_menu_item_auto_level:
		title_id = _string_id_auto_center;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_autolevel) ?
			_string_id_enable :
			_string_id_disable;
		break;
	case _controller_settings_menu_item_vibration:
		title_id = _string_id_vibration;
		value_id = profile->controller_settings.flags.test(_controller_settings_flag_vibration_disabled) ?
			_string_id_off :
			_string_id_on;
		break;
	case _controller_settings_menu_item_restore_defaults:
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

void c_controller_settings_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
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
		case _controller_settings_menu_item_thumbsticks:
			setup_parameters.m_load_function = c_screen_thumbstick_settings_menu::load;
			break;
		case _controller_settings_menu_item_buttons:
			setup_parameters.m_load_function = c_screen_button_settings_menu::load;
			break;
		case _controller_settings_menu_item_look_sensitivity:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_look_sensitivity_menu::load;
			break;
		case _controller_settings_menu_item_invert_look:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_invert_look_setting_menu::load;
			break;
		case _controller_settings_menu_item_auto_level:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_auto_level_setting_menu::load;
			break;
		case _controller_settings_menu_item_vibration:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_vibration_setting_menu::load;
			break;
		case _controller_settings_menu_item_restore_defaults:
			setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
			setup_parameters.m_load_function = c_screen_restore_controller_defaults_setting_menu::load;
			break;
		default:
			match_unreachable(THIS_FILE, 203);
			break;
		}

		if (setup_parameters.m_load_function != NULL)
		{
			setup_parameters.load();
		}
	}
}
