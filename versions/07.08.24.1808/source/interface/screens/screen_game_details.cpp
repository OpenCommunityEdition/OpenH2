/*
SCREEN_GAME_DETAILS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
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

#define THIS_FILE "..\\interface\\screens\\screen_game_details.cpp"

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

void c_screen_game_details::update_text()
{
	s_network_squad_status_data status_data;
	s_network_squad_status_data const *game_info;

	if (m_current_session)
	{
		if (!network_squad_session_build_status(&status_data))
		{
			match_vassert(THIS_FILE, 191, false, "squad_status_data is undefined");
			return;
		}

		game_info = &status_data;
	}
	else
	{
		game_info = get_status_data();
	}

	c_text_widget *playlist_text = try_and_get_nth_text_widget(_game_details_text_playlist);
	c_text_widget *ping_text = try_and_get_nth_text_widget(_game_details_text_ping);
	c_text_widget *median_ping_text = try_and_get_nth_text_widget(_game_details_text_median_ping);
	c_text_widget *host_name_text = try_and_get_nth_text_widget(_game_details_text_host_name);
	c_text_widget *description_text = try_and_get_nth_text_widget(_game_details_text_description);

	if (game_info != NULL)
	{
		string_id string = _string_id_playlist_current_game;

		switch (m_playlist_index)
		{
		case 1:
			string = _string_id_playlist_next_game;
			break;
		case 2:
			string = _string_id_playlist_next_game2;
			break;
		}

		playlist_text->set_string_from_string_id(string);
		update_game_variant_data_fields(&game_info->games[0].variant, _game_details_text_first_variant_field, NONE, NONE, 6, NONE, 0, 0);
		set_nth_text_widget_string(_game_details_text_variant_name, game_info->games[m_playlist_index].variant.name);
	}
	else
	{
		playlist_text->set_string_from_string_id(_string_id_empty_string);
		set_nth_text_widget_string(_game_details_text_variant_name, L"");
		set_nth_text_widget_string(_game_details_text_map_name, L"");
	}

	s_available_session const *session = get_game_info();

	if (!qos_successful() && user_interface_squad_session_class_is_xbox_live())
	{
		string_id string = _string_id_qos_not_available;

		host_name_text->set_string_from_string_id(_string_id_game_details_host_gamename);
		description_text->set_string_from_string_id(_string_id_game_details_description);
		ping_text->set_string_from_string_id(_string_id_qos_ping);
		median_ping_text->set_string_from_string_id(_string_id_qos_median_ping);
		host_name_text->append_string_from_string_id(string);
		description_text->append_string_from_string_id(string);
		ping_text->append_string_from_string_id(string);
		median_ping_text->append_string_from_string_id(string);
		set_nth_text_widget_string_from_string_id(_game_details_text_map_name, string);
		set_nth_text_widget_string_from_string_id(_game_details_text_player_count, _string_id_empty_string);

		for (long index = _game_details_text_first_variant_field; index <= _game_details_text_last_variant_field; index++)
		{
			c_text_widget *text = try_and_get_nth_text_widget(index);

			text->set_string_from_string_id(_string_id_empty_string);
		}
	}
	else if (game_info != NULL)
	{
		match_vassert(THIS_FILE, 314, VALID_INDEX(m_playlist_index, NUMBEROF(game_info->games)), "m_playlist_index is out of bounds");

		set_nth_text_widget_string_from_string_id(_game_details_text_player_count, string_id_number(game_info->current_public_players + game_info->current_private_players));

		{
			wchar_t map_name_buffer[32];
			bool map_name_buffer_used = false;
			wchar_t const *map_name = user_interface_squad_status_get_map_name(game_info, m_playlist_index, map_name_buffer, NUMBEROF(map_name_buffer), &map_name_buffer_used);

			set_nth_text_widget_string(_game_details_text_map_name, map_name_buffer_used ? map_name_buffer : map_name);
		}

		c_user_interface_text *text = host_name_text->get_text();
		host_name_text->set_string_from_string_id(_string_id_game_details_host_gamename);
		text->append_string(game_info->session_name);

		text = description_text->get_text();
		description_text->set_string_from_string_id(_string_id_game_details_description);
		text->append_string(game_info->session_description);

		c_user_interface_text *ping = ping_text->get_text();
		ping_text->set_string_from_string_id(_string_id_qos_ping);
		c_user_interface_text *median_ping = median_ping_text->get_text();
		median_ping_text->set_string_from_string_id(_string_id_qos_median_ping);

		if (session != NULL && session->qos_successful)
		{
			wchar_t number[50];

			_itow_s(session->qos_result.ping_msec_minimum, number, NUMBEROF(number), 10);
			ping->append_string(number);
			_itow_s(session->qos_result.ping_msec_median, number, NUMBEROF(number), 10);
			median_ping->append_string(number);
		}
		else
		{
			c_static_wchar_string<512> not_available;

			get_string_by_string_id(_string_id_qos_not_available, &not_available);
			ping->append_string(not_available);
			median_ping->append_string(not_available);
		}
	}
}

void c_screen_game_details::update_bitmaps()
{
	s_network_squad_status_data status_data;
	s_network_squad_status_data const *game_info;

	if (m_current_session)
	{
		network_squad_session_build_status(&status_data);
		game_info = &status_data;
	}
	else
	{
		game_info = get_status_data();
	}

	c_bitmap_widget *map_bitmap = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 1, false);

	map_bitmap->set_bitmap(NULL);

	if (game_info != NULL)
	{
		if (game_info->games[m_playlist_index].map_id != NONE)
		{
			s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(game_info->games[m_playlist_index].map_id);

			if (level != NULL)
			{
				map_bitmap->set_bitmap(bitmap_group_try_and_get_bitmap(level->bitmap.index, 0));
			}
		}
		else
		{
			s_multiplayer_map_level_definition level;

			if (levels_get_multiplayer_level_from_map_id(&game_info->games[m_playlist_index].custom_map_id, &level))
			{
				map_bitmap->set_bitmap(level.bitmap);
			}
		}

		if (m_xbox_live && game_info->server_hosted && user_interface_favorites_get()->is_favorite(&game_info->host_xuid))
		{
			update_dedicated_server_bitmap(true);
		}
		else
		{
			update_dedicated_server_bitmap(false);
		}
	}
	else
	{
		map_bitmap->set_bitmap(NULL);
		update_dedicated_server_bitmap(false);
	}

	s_network_squad_status_data const *status = get_status_data();

	if (status != NULL && status->games_included > 1 && status->server_hosted)
	{
		if (m_playlist_index == 0)
		{
			m_special_widgets[_special_widget_tab_left]->set_visible(false);
			m_special_widgets[_special_widget_tab_right]->set_visible(true);
		}
		else
		{
			m_special_widgets[_special_widget_tab_left]->set_visible(true);
			m_special_widgets[_special_widget_tab_right]->set_visible(false);
		}
	}
	else
	{
		m_special_widgets[_special_widget_tab_left]->set_visible(false);
		m_special_widgets[_special_widget_tab_right]->set_visible(false);
	}
}

void c_screen_game_details::update_button_keys()
{
	if (m_xbox_live)
	{
		s_network_squad_status_data status_data;
		s_network_squad_status_data const *game_info;

		setup_button_key_text(false);

		if (m_current_session)
		{
			network_squad_session_build_status(&status_data);
			game_info = &status_data;
		}
		else
		{
			game_info = get_status_data();
		}

		if (game_info != NULL && game_info->server_hosted)
		{
			c_static_wchar_string<512> text;

			string_id string = user_interface_favorites_get()->is_favorite(&game_info->host_xuid) ? _string_id_y_remove_favorite : _string_id_y_add_favorite;

			get_string_by_string_id(string, &text);
			text.append(m_button_key_text.get_text()->get_string());
			m_button_key_text.set_string(text);
		}
	}

	build_button_key_widgets();
}

void c_screen_game_details::update_players()
{
	s_network_squad_status_data status_data;
	s_network_squad_status_data const *game_info;

	if (m_current_session)
	{
		if (!network_squad_session_build_status(&status_data))
		{
			match_vassert(THIS_FILE, 511, false, "game_info is squad_status_data");
			return;
		}

		game_info = &status_data;
	}
	else
	{
		game_info = get_status_data();
	}

	c_static_array<c_player_widget_representation, k_network_maximum_players_per_session> players;

	if ((qos_successful() && game_info != NULL) || !user_interface_squad_session_class_is_xbox_live())
	{
		for (long index = 0; index < game_info->player_count; index++)
		{
			c_player_widget_representation *player = &players[index];

			player->clear();
			player->set_player_name(game_info->player_names[index]);
			player->set_player_appearance(&game_info->player_appearances[index]);
			player->set_bungienet_user(_bungienet_user_unknown);

			if (game_info->games[0].variant.game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				long team_index = game_info->player_teams[index];

				if (VALID_INDEX(team_index, k_multiplayer_team_count))
				{
					player->set_team_index((short)team_index);
					player->set_observer(false);
				}
				else if (team_index == NONE)
				{
					player->set_team_index((short)team_index);
					player->set_observer(true);
				}
			}
		}
	}
	else
	{
		for (long index = 0; index < game_info->player_count; index++)
		{
			players[index].clear();
		}
	}

	update_player_widgets(players.get_elements(), game_info->player_count);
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

void c_screen_game_details::update()
{
	s_network_squad_status_data status_data;
	s_network_squad_status_data const *game_info;

	if (m_current_session)
	{
		network_squad_session_build_status(&status_data);
		game_info = &status_data;
	}
	else
	{
		game_info = get_status_data();
	}

	if (game_info != NULL)
	{
		update_players();
		update_text();
		update_bitmaps();
		update_button_keys();
		build_button_key_widgets();
	}
	else if (!m_error_displayed)
	{
		m_error_displayed = true;
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_live_game_unavailable, _console_window, get_controller_mask(), NULL, NULL);
		user_interface_go_back(get_channel(), get_render_window());
	}

	c_user_interface_widget::update();

	if (shell_command_line_flag_is_set(_shell_command_line_flag_unknown20))
	{
		if (m_game_info_valid)
		{
			user_interface_try_to_join_squad(&m_game_info.status_data, _controller0);
		}
		else
		{
			user_interface_try_to_join_available_squad(m_available_squad_index, _controller0);
		}
	}
}

c_screen_widget *(*c_screen_game_details::get_load_function())(c_screen_widget_setup_parameters *)
{
	return m_xbox_live ? load_for_xbox_live : load;
}
