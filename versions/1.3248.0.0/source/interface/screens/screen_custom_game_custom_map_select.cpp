#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_custom_game_custom_map_select.cpp"

/* ---------- public code */

c_custom_game_custom_map_list::c_custom_game_custom_map_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing_playlist(false),
	m_item_selected_slot(this, &c_custom_game_custom_map_list::custom_map_selected),
	m_for_player_search(false)
{
	s_map_id map_ids[k_maximum_custom_maps_in_list];
	unsigned long map_count = g_map_manager.get_map_ids(NULL, 0);

	if (map_count > 0)
	{
		m_list_data = user_interface_data_new_tracked("custom game custom maps", map_count, sizeof(s_map_id), THIS_FILE, 42);
		match_assert(THIS_FILE, 43, m_list_data!=NULL);
		data_make_valid(m_list_data);

#pragma push_macro("memset")
#undef memset
		memset(map_ids, 0, sizeof(map_ids));
#pragma pop_macro("memset")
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

void c_custom_game_custom_map_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 116, item!=NULL);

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
