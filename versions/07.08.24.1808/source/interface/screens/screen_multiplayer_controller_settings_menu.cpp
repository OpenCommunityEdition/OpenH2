/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_aim_assist_setting.h"
#include "interface/screens/screen_button_settings.h"
#include "interface/screens/screen_controller_settings_menu.h"
#include "interface/screens/screen_controller_vibration_setting.h"
#include "interface/screens/screen_invert_look_setting.h"
#include "interface/screens/screen_look_sensitivity.h"
#include "interface/screens/screen_multiplayer_controller_settings_menu.h"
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

#define THIS_FILE "..\\interface\\screens\\screen_multiplayer_controller_settings_menu.cpp"

/* ---------- types */

struct s_multiplayer_controller_settings_datum : s_datum_header
{
	short setting;
};

/* ---------- public code */

c_multiplayer_controller_settings_list::c_multiplayer_controller_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_controller_settings_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"mp controller settings game list",
		k_number_of_controller_settings_menu_items,
		sizeof(s_multiplayer_controller_settings_datum),
		THIS_FILE,
		33);
	match_assert(THIS_FILE, 34, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_thumbsticks;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_buttons;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_look_sensitivity;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_invert_look;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_auto_level;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_vibration;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_controller_settings_datum)->setting = _controller_settings_menu_item_restore_defaults;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiplayer_controller_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_number_of_controller_settings_menu_items] =
	{
		{ _controller_settings_menu_item_thumbsticks, _string_id_thumbstick_settings },
		{ _controller_settings_menu_item_buttons, _string_id_button_settings },
		{ _controller_settings_menu_item_look_sensitivity, _string_id_look_sensitivity },
		{ _controller_settings_menu_item_invert_look, _string_id_invert_look },
		{ _controller_settings_menu_item_auto_level, _string_id_auto_center },
		{ _controller_settings_menu_item_vibration, _string_id_vibration },
		{ _controller_settings_menu_item_restore_defaults, _string_id_restore_controller_defaults }
	};

	format_text_item(item, skin, 0, table, NUMBEROF(table));
}

void c_multiplayer_controller_settings_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_multiplayer_controller_settings_datum *datum = DATUM_GET(m_list_data, datum_index, s_multiplayer_controller_settings_datum);
		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(
			FLAG(event->controller),
			get_channel(),
			get_render_window(),
			NULL);

		switch (datum->setting)
		{
		case _controller_settings_menu_item_thumbsticks:
			setup_parameters.m_load_function = c_screen_thumbstick_settings_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_buttons:
			setup_parameters.m_load_function = c_screen_button_settings_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_look_sensitivity:
			setup_parameters.m_load_function = c_screen_look_sensitivity_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_invert_look:
			setup_parameters.m_load_function = c_screen_invert_look_setting_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_auto_level:
			setup_parameters.m_load_function = c_screen_auto_level_setting_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_vibration:
			setup_parameters.m_load_function = c_screen_vibration_setting_menu::load_for_in_game;
			break;
		case _controller_settings_menu_item_restore_defaults:
			setup_parameters.m_load_function = c_screen_restore_controller_defaults_setting_menu::load_for_in_game;
			break;
		}

		if (setup_parameters.m_load_function != NULL)
		{
			if (user_interface_get_edit_player_profile_index() != NONE)
			{
				user_interface_end_player_profile_editing_nonblocking();
			}

			s_player_profile profile;
			long profile_index;
			user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
			user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
			setup_parameters.load();
		}
	}
}

bool c_screen_multiplayer_controller_settings::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (user_interface_get_edit_player_profile_index() != NONE)
			{
				user_interface_end_player_profile_editing_nonblocking();
			}
			break;
		}
	}

	return c_screen_with_menu::handle_event(event);
}
