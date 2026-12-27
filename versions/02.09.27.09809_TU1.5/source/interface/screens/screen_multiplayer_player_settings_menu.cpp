/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_appear_offline.h"
#include "interface/screens/screen_multiplayer_controller_settings_menu.h"
#include "interface/screens/screen_multiplayer_player_settings_menu.h"
#include "interface/screens/screen_voice_mask.h"
#include "interface/screens/screen_voice_through_tv.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online_account_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_multiplayer_player_settings_menu.cpp"

/* ---------- types */

struct s_multiplayer_player_settings_datum : s_datum_header
{
	short setting;
};

/* ---------- public code */

c_multiplayer_player_settings_list::c_multiplayer_player_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_player_settings_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"mp player settings game list",
		k_number_of_multiplayer_player_settings,
		sizeof(s_multiplayer_player_settings_datum),
		THIS_FILE,
		32);
	match_assert(THIS_FILE, 33, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_player_settings_datum)->setting = _multiplayer_player_setting_controller_settings;
	if (!user_interface_controller_xbox_live_is_guest_account(get_first_responding_controller()))
	{
		if (user_interface_controller_voice_allowed(get_first_responding_controller()))
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_player_settings_datum)->setting = _multiplayer_player_setting_voice_through_tv;
			DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_player_settings_datum)->setting = _multiplayer_player_setting_voice_mask;
		}
		if (online_connection_established())
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_player_settings_datum)->setting = _multiplayer_player_setting_appear_offline;
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_multiplayer_player_settings_list::is_controller_settings_the_only_list_item(e_controller_index controller_index)
{
	bool result = true;
	if (!user_interface_controller_xbox_live_is_guest_account(controller_index))
	{
		if (user_interface_controller_voice_allowed(controller_index))
		{
			result = false;
		}
		if (online_connection_established())
		{
			result = false;
		}
	}
	return result;
}

void c_multiplayer_player_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_number_of_multiplayer_player_settings] =
	{
		{ _multiplayer_player_setting_controller_settings, _string_id_controller_settings },
		{ _multiplayer_player_setting_voice_through_tv, _string_id_voice_output },
		{ _multiplayer_player_setting_voice_mask, _string_id_voice_masking },
		{ _multiplayer_player_setting_appear_offline, _string_id_xbox_live_settings }
	};

	format_text_item(item, skin, 0, table, NUMBEROF(table));
}

void c_multiplayer_player_settings_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_multiplayer_player_settings_datum *datum = DATUM_GET(m_list_data, datum_index, s_multiplayer_player_settings_datum);
		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(
			FLAG(event->controller),
			get_channel(),
			get_render_window(),
			NULL);

		switch (datum->setting)
		{
		case _multiplayer_player_setting_controller_settings:
			setup_parameters.m_load_function = c_screen_multiplayer_controller_settings::load;
			break;
		case _multiplayer_player_setting_voice_through_tv:
			setup_parameters.m_load_function = c_screen_voice_through_tv::load_for_in_game;
			break;
		case _multiplayer_player_setting_voice_mask:
			setup_parameters.m_load_function = c_screen_voice_mask::load_for_in_game;
			break;
		case _multiplayer_player_setting_appear_offline:
			setup_parameters.m_load_function = c_screen_xbox_live_appear_offline::load;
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

bool c_screen_multiplayer_player_settings::handle_event(s_event_record *event)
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
