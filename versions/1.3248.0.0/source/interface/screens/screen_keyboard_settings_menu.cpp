#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_keyboard_settings_menu.cpp"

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
