#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_multiplayer_audio_settings_menu.h"
#include "interface/screens/screen_multiplayer_controller_settings_menu.h"
#include "interface/screens/screen_multiplayer_keyboard_settings_menu.h"
#include "interface/screens/screen_multiplayer_video_settings_menu.h"
#include "interface/screens/screen_pause_settings.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_pause_settings.cpp"

enum e_pause_settings_menu_item
{
	_pause_settings_menu_item_controller = 0,
	_pause_settings_menu_item_keyboard,
	_pause_settings_menu_item_video,
	_pause_settings_menu_item_audio,
	k_number_of_pause_settings_menu_items
};

/* ---------- public code */

c_pause_settings_list::c_pause_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_pause_settings_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("pause settings list", k_number_of_pause_settings_menu_items, sizeof(s_list_item_datum), THIS_FILE, 23);
	match_assert(THIS_FILE, 24, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _pause_settings_menu_item_controller;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _pause_settings_menu_item_keyboard;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _pause_settings_menu_item_video;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _pause_settings_menu_item_audio;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_pause_settings_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_list_item_datum *datum = DATUM_GET(m_list_data, datum_index, s_list_item_datum);
		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(
			FLAG(event->controller),
			get_channel(),
			get_render_window(),
			NULL);

		switch (datum->value)
		{
		case _pause_settings_menu_item_controller:
			setup_parameters.m_load_function = c_screen_multiplayer_controller_settings::load;
			break;
		case _pause_settings_menu_item_keyboard:
			setup_parameters.m_load_function = c_screen_multiplayer_keyboard_settings::load;
			break;
		case _pause_settings_menu_item_video:
			setup_parameters.m_load_function = c_screen_multiplayer_video_settings::load;
			break;
		case _pause_settings_menu_item_audio:
			setup_parameters.m_load_function = c_screen_multiplayer_audio_settings::load;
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

bool c_screen_pause_settings::handle_event(s_event_record *event)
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

	return c_screen_widget::handle_event(event);
}

void c_pause_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_number_of_pause_settings_menu_items] =
	{
		{ _pause_settings_menu_item_controller, _string_id_controller_settings },
		{ _pause_settings_menu_item_keyboard, _string_id_keyboard_settings_menu },
		{ _pause_settings_menu_item_video, _string_id_settings_video },
		{ _pause_settings_menu_item_audio, _string_id_settings_audio }
	};

	format_text_item(item, skin, 0, table, NUMBEROF(table));
}
