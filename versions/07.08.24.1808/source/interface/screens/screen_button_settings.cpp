/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_button_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_button_settings.cpp"

/* ---------- public code */

c_button_settings_edit_list::c_button_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_button_settings_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"button settings edit list",
		k_number_of_button_settings,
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

void c_button_settings_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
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
		case _button_setting_default:
			string = _string_id_default;
			break;
		case _button_setting_south_paw:
			string = _string_id_south_paw;
			break;
		case _button_setting_boxer:
			string = _string_id_boxer;
			break;
		case _button_setting_green_thumb:
			string = _string_id_green_thumb;
			break;
		default:
			string = _string_id_invalid;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_button_settings_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	gamepad_input_preferences preferences;
	byte button_preset;
	switch (index)
	{
	case _button_setting_default:
		button_preset = _button_preset_standard;
		break;
	case _button_setting_south_paw:
		button_preset = _button_preset_south_paw;
		break;
	case _button_setting_boxer:
		button_preset = _button_preset_boxer;
		break;
	case _button_setting_green_thumb:
		button_preset = _button_preset_green_thumb;
		break;
	default:
		button_preset = _button_preset_standard;
		break;
	}
	profile->controller_settings.button_preset = button_preset;
	input_abstraction_controller_settings_to_preferences(&preferences, &profile->controller_settings);
	input_abstraction_get_default_preferences(
		&preferences,
		profile->controller_settings.joystick_preset,
		button_preset,
		profile->controller_settings.keyboard_preset,
		false);
	input_abstraction_preferences_to_controller_settings(&preferences, &profile->controller_settings);
	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}
	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_button_settings_menu::update()
{
	e_controller_index controller = get_first_responding_controller();
	if (controller != k_no_controller)
	{
		e_gamepad_type gamepad_type = input_get_gamepad_type(controller);
		if (gamepad_type != m_last_gamepad_type)
		{
			switch (gamepad_type)
			{
			case _gamepad_type_s:
				set_flavor_pane_offset(5);
				break;
			default:
				set_flavor_pane_offset(0);
				break;
			}
			long focused_index = m_edit_list.get_focused_item_index();
			update_flavor_items_for_list_item_index(focused_index);
			m_last_gamepad_type = gamepad_type;
		}

		if (m_in_game)
		{
			set_tab_widgets(try_and_get_nth_bitmap_widget(6), try_and_get_nth_bitmap_widget(7));
		}
	}

	c_user_interface_widget::update();
}

void c_screen_button_settings_menu::post_initialize()
{
	if (m_in_game)
	{
		set_tab_widgets(try_and_get_nth_bitmap_widget(6), try_and_get_nth_bitmap_widget(7));
	}

	s_player_profile *profile = user_interface_get_edit_player_profile();
	if (profile != NULL)
	{
		switch (profile->controller_settings.button_preset)
		{
		case _button_preset_standard:
			m_edit_list.restore_focused_list_item_by_absolute_index(_button_setting_default);
			break;
		case _button_preset_south_paw:
			m_edit_list.restore_focused_list_item_by_absolute_index(_button_setting_south_paw);
			break;
		case _button_preset_boxer:
			m_edit_list.restore_focused_list_item_by_absolute_index(_button_setting_boxer);
			break;
		case _button_preset_green_thumb:
			m_edit_list.restore_focused_list_item_by_absolute_index(_button_setting_green_thumb);
			break;
		default:
			m_edit_list.restore_focused_list_item_by_absolute_index(_button_setting_default);
			break;
		}
	}

	c_screen_widget::post_initialize();
}

bool c_screen_button_settings_menu::handle_event(s_event_record *event)
{
	bool handled = handle_mouse_event_for_tabs(event);

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	if (!handled)
	{
		switch (event->type)
		{
		case _event_type_tab_left:
			m_edit_list.advance_list(NONE);
			handled = true;
			break;
		case _event_type_tab_right:
			m_edit_list.advance_list(1);
			handled = true;
			break;
		}
	}

	return handled;
}
