/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_restore_controller_defaults.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_restore_controller_defaults.cpp"

/* ---------- public code */

c_restore_controller_defaults_setting_edit_list::c_restore_controller_defaults_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_restore_controller_defaults_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("restore controller defaults list", k_number_of_restore_controller_defaults_items, sizeof(s_list_item_datum), THIS_FILE, 28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_restore_controller_defaults_setting_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 47, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		string_id string;
		switch (absolute_index)
		{
		case _restore_controller_defaults_use_default:
			string = _string_id_use_default_controller_settings;
			break;
		case _restore_controller_defaults_use_current:
			string = _string_id_use_current_controller_settings;
			break;
		default:
			string = _string_id_invalid;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_restore_controller_defaults_setting_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	bool restore_defaults = false;

	switch (absolute_index)
	{
	case _restore_controller_defaults_use_default:
		restore_defaults = true;
		break;
	case _restore_controller_defaults_use_current:
		restore_defaults = false;
		break;
	}

	if (restore_defaults)
	{
		if (m_mouse)
		{
			profile->controller_settings.mouse_look_sensitivity = k_default_look_sensitivity;
			profile->controller_settings.keyboard_preset = 0;
			profile->controller_settings.flags.set(_controller_settings_flag_invert_dual_wield, true);
			profile->controller_settings.flags.set(_controller_settings_flag_mouse_invert_look, false);
			profile->controller_settings.flags.set(_controller_settings_flag_mouse_autolevel, false);
			build_default_controls(profile);
		}
		else
		{
			profile->controller_settings.look_sensitivity = k_default_look_sensitivity;
			profile->controller_settings.flags.set(_controller_settings_flag_invert_look, false);
			profile->controller_settings.flags.set(_controller_settings_flag_vibration_disabled, false);
			profile->controller_settings.flags.set(_controller_settings_flag_autolevel, false);
			profile->controller_settings.button_preset = _button_preset_standard;
			profile->controller_settings.joystick_preset = _joystick_preset_standard;
		}

		if (m_immediate_save)
		{
			user_interface_save_edit_player_profile_nonblocking();
		}
	}

	user_interface_go_back(get_channel(), get_render_window());
}
