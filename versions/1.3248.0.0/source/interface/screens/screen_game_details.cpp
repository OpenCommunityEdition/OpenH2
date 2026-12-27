#include "mcc/vista.h"

/*
SCREEN_GAME_DETAILS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include <wchar.h>
#include "bitmaps/bitmap_group.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_game_details.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/panorama/panorama_favorites.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_game_details.cpp"

enum
{
	_game_details_item_join = 0,

	/* the text widgets of the screen */
	_game_details_text_variant_name = 2,
	_game_details_text_map_name,
	_game_details_text_host_name,
	_game_details_text_description,
	_game_details_text_ping,
	_game_details_text_median_ping,
	_game_details_text_player_count,
	_game_details_text_first_variant_field,
	_game_details_text_last_variant_field = 13,
	_game_details_text_playlist
};

/* ---------- globals */

bool c_screen_game_details::m_error_displayed;

/* ---------- public code */

c_game_details_list::c_game_details_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_game_details_list::item_selected),
	m_unknown14C(false),
	m_game_info_valid(false),
	m_available_squad_index(NONE)
{
	m_list_data = user_interface_data_new_tracked("game_details list", k_number_of_game_details_items, sizeof(s_list_item_datum), THIS_FILE, 29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_game_details_list::handle_event(s_event_record *event)
{
	switch (event->type)
	{
	case _event_type_tab_up:
	case _event_type_tab_down:
	case _event_type_scroll_up:
	case _event_type_scroll_down:
		return true;
	}

	return c_list_widget::handle_event(event);
}

void c_game_details_list::item_selected(s_event_record * const &event, long const &data_index)
{
	if (datum_try_and_get(m_list_data, data_index) != NULL)
	{
		short item_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
		c_screen_widget_setup_parameters parameters;

		switch (item_index)
		{
		case _game_details_item_join:
			if (m_game_info_valid)
			{
				user_interface_try_to_join_squad(&m_game_info.status_data, event->controller);
			}
			else
			{
				user_interface_try_to_join_available_squad(m_available_squad_index, event->controller);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 110);
		}
	}
}

s_network_squad_status_data const *c_screen_game_details::get_status_data()
{
	if (m_game_info_valid)
	{
		return &m_game_info.status_data;
	}

	if (m_available_squad_index != NONE)
	{
		return user_interface_available_squad_get_status(m_available_squad_index);
	}

	return NULL;
}

bool c_screen_game_details::handle_event(s_event_record *event)
{
	bool handled = false;
	s_network_squad_status_data const *status;

	switch (event->type)
	{
	case _event_type_tab_left:
		status = get_status_data();
		if (status != NULL && status->games_included > 1 && status->server_hosted)
		{
			m_playlist_index = PIN(m_playlist_index - 1, 0, k_network_maximum_games_described - 1);
		}
		handled = true;
		break;
	case _event_type_tab_right:
		status = get_status_data();
		if (status != NULL && status->games_included > 1 && status->server_hosted)
		{
			m_playlist_index = PIN(m_playlist_index + 1, 0, k_network_maximum_games_described - 1);
		}
		handled = true;
		break;
	case _event_type_button_press:
		if (event->component == _controller_component_button_y && m_xbox_live)
		{
			status = get_status_data();

			if (status != NULL && status->server_hosted)
			{
				user_interface_change_favorite(&status->host_xuid);
				update_button_keys();
			}
		}
	case _event_type_mouse_click:
		handled = handle_mouse_event_for_tabs(event);
		break;
	}

	if (!handled)
	{
		handled = c_screen_with_menu::handle_event(event);

		if (event->type != _event_type_character)
		{
			handled = true;
		}
	}

	return handled;
}

void c_screen_game_details::post_initialize()
{
	update_button_keys();
	set_tab_widgets(try_and_get_nth_bitmap_widget(7), try_and_get_nth_bitmap_widget(8));
	m_special_widgets[_special_widget_dedicated_server] = try_and_get_nth_bitmap_widget(9);

	if (m_special_widgets[_special_widget_dedicated_server] != NULL)
	{
		m_special_widgets[_special_widget_dedicated_server]->set_visible(user_interface_squad_session_class_is_xbox_live());
	}

	c_screen_widget::post_initialize();
}

c_screen_widget *(*c_screen_game_details::get_load_function())(c_screen_widget_setup_parameters *)
{
	return m_xbox_live ? load_for_xbox_live : load;
}

void c_game_details_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 48, item!=NULL);

	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);

	if (text_widget != NULL)
	{
		switch ((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(item->get_data_index()))
		{
		case _game_details_item_join:
			text_widget->set_string_from_string_id(_string_id_settings_audio);
			break;
		}
	}
}

s_available_session const *c_screen_game_details::get_game_info()
{
	if (m_game_info_valid)
	{
		return &m_game_info;
	}

	if (m_available_squad_index != NONE)
	{
		return user_interface_available_squad_get(m_available_squad_index);
	}

	return NULL;
}

bool c_screen_game_details::qos_successful()
{
	if (get_game_info() != NULL && get_game_info()->qos_successful)
	{
		return true;
	}

	return false;
}
