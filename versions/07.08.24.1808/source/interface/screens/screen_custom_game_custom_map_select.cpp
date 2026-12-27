/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_custom_game_custom_map_select.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/map_manager.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_custom_game_custom_map_select.cpp"

/* ---------- public code */

c_custom_game_custom_map_list::c_custom_game_custom_map_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing_playlist(false),
	m_item_selected_slot(this, &c_custom_game_custom_map_list::custom_map_selected),
	m_for_player_search(false)
{
	s_map_id map_ids[k_maximum_custom_maps_in_list];
	unsigned long map_count = 0;

	if (user_interface_guide_get()->has_user_created_content_privilege() &&
		(map_count = g_map_manager.get_map_ids(NULL, 0)) > 0)
	{
		m_list_data = user_interface_data_new_tracked("custom game custom maps", map_count, sizeof(s_map_id), THIS_FILE, 47);
		match_assert(THIS_FILE, 48, m_list_data!=NULL);
		data_make_valid(m_list_data);

		csmemset(map_ids, 0, sizeof(map_ids));
		g_map_manager.get_map_ids(map_ids, k_maximum_custom_maps_in_list);
	}
	else
	{
		m_list_data = NULL;
	}

	for (unsigned long i = 0; i < map_count; i++)
	{
		long datum_index = datum_new(m_list_data);
		s_map_id *datum = DATUM_GET(m_list_data, datum_index, s_map_id);
		*datum = map_ids[i];
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_custom_game_custom_map_list::initialize()
{
	c_list_widget::initialize();

	if (!m_editing_playlist)
	{
		try_setting_list_to_last_used_map();
	}
}

void c_custom_game_custom_map_list::try_setting_list_to_last_used_map()
{
	s_map_id const *last_map_id = global_preferences_get_last_used_custom_game_map_id();

	if (last_map_id != NULL && m_list_data != NULL)
	{
		if (m_list_data->actual_count != 0)
		{
			restore_focused_list_item_by_absolute_index(0);
		}

		c_data_iterator<s_map_id> iterator;
		iterator.begin(m_list_data);
		while (iterator.next())
		{
			/* the original compares nothing: the parenthesis is in the wrong place */
			if (csmemcmp(iterator.get_datum(), last_map_id, sizeof(s_map_id) == 0))
			{
				restore_focused_list_item_by_datum_index(iterator.get_index());
				break;
			}
		}
	}
}

void c_custom_game_custom_map_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 121, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		s_map_id *datum = DATUM_GET(m_list_data, datum_index, s_map_id);
		c_text_widget *text = item->try_and_get_nth_text_widget(0);
		if (text != NULL)
		{
			text->set_string(datum->map_name);
		}
	}
}

void c_custom_game_custom_map_list::custom_map_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_map_id *map_id = DATUM_GET(m_list_data, datum_index, s_map_id);
		if (m_editing_playlist)
		{
			console_printf("playlist support removed");
			user_interface_go_back_to_screen(get_channel(), get_render_window(), _screen_playlist_edit);
		}
		else
		{
			if (user_interface_squad_session_class_is_xbox_live())
			{
				c_screen_multiplayer_pregame_lobby::validate_custom_map(map_id);
				c_screen_multiplayer_pregame_lobby::set_replace_invalid_map_and_variant(false);
			}
			else if (!user_interface_game_settings_set_custom_map(map_id))
			{
				error(_error_silent, "### ERROR unable to change map in game settings");
			}

			if (m_for_player_search)
			{
				s_player_profile *profile = user_interface_get_edit_player_profile();
				profile->search.map_id = _map_id_none;
				profile->search.maps = _player_profile_search_maps_specific_custom;
				profile->search.custom_map_id = *map_id;
				wcscpy_s(profile->search.custom_map_name, NUMBEROF(profile->search.custom_map_name), map_id->map_name);
				user_interface_save_edit_player_profile_nonblocking();
			}

			c_screen_widget *screen = get_parent_screen();
			e_user_interface_channel channel = screen->get_channel();
			e_window_index window = screen->get_render_window();
			user_interface_go_back(channel, window);
		}
	}
	else
	{
		error(_error_silent, "!!! INVALID MAP !!!");
	}
}
