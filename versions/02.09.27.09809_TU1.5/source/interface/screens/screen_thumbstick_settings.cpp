/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_thumbstick_settings.h"
#include "interface/user_interface_channel.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_thumbstick_settings.cpp"

/* ---------- public code */

c_thumbstick_settings_edit_list::c_thumbstick_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_thumbstick_settings_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"thumbstick settings edit list",
		k_number_of_joystick_presets,
		sizeof(s_list_item_datum),
		THIS_FILE,
		27);
	match_assert(THIS_FILE, 28, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_thumbstick_settings_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 46, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;
	if (text_widget != NULL)
	{
		switch (index)
		{
		case 0:
			string = _string_id_default;
			break;
		case 1:
			string = _string_id_southpaw;
			break;
		case 2:
			string = _string_id_legacy;
			break;
		case 3:
			string = _string_id_legacy_southpaw;
			break;
		default:
			string = _string_id_invalid;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_thumbstick_settings_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	byte thumbstick_setting;
	switch (index)
	{
	case 0:
		thumbstick_setting = _joystick_preset_standard;
		break;
	case 1:
		thumbstick_setting = _joystick_preset_south_paw;
		break;
	case 2:
		thumbstick_setting = _joystick_preset_legacy;
		break;
	case 3:
		thumbstick_setting = _joystick_preset_legacy_south_paw;
		break;
	default:
		thumbstick_setting = _joystick_preset_standard;
		break;
	}
	profile->controller_settings.joystick_preset = thumbstick_setting;
	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}
	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_thumbstick_settings_menu::update()
{
	c_user_interface_widget::update();
	e_controller_index controller = get_first_responding_controller();
	if (controller != k_no_controller)
	{
		e_gamepad_type gamepad_type = input_get_gamepad_type(controller);
		if (gamepad_type != m_last_gamepad_type)
		{
			switch (gamepad_type)
			{
			case _gamepad_type_duke:
				set_flavor_pane_offset(4);
				break;
			default:
				set_flavor_pane_offset(0);
				break;
			}
			long focused_index = m_list.get_focused_item_index();
			update_flavor_items_for_list_item_index(focused_index);
			m_last_gamepad_type = gamepad_type;
		}
	}
}
