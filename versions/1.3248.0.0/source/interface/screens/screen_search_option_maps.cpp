#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_search_option_maps.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_search_option_maps.cpp"

/* ---------- public code */

c_search_option_maps_edit_list::c_search_option_maps_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_search_option_maps_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("search option maps edit list", k_number_of_search_option_maps_list_items, sizeof(s_list_item_datum), THIS_FILE, 22);
	match_assert(THIS_FILE, 23, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_search_option_maps_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 41, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		string_id string;
		switch (absolute_index)
		{
		case _search_option_maps_all:
			string = _string_id_search_all_maps;
			break;
		case _search_option_maps_default:
			string = _string_id_search_default_maps;
			break;
		case _search_option_maps_custom:
			string = _string_id_search_custom_maps;
			break;
		case _search_option_maps_specific:
			string = _string_id_search_specific_map;
			break;
		default:
			string = _string_id_empty_string;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_search_option_maps_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 76, 0<=absolute_index && absolute_index<k_number_of_search_option_maps_list_items);

	switch (absolute_index)
	{
	case _search_option_maps_all:
		profile->search.maps = _player_profile_search_maps_all;
		break;
	case _search_option_maps_default:
		profile->search.maps = _player_profile_search_maps_default;
		break;
	case _search_option_maps_custom:
		profile->search.maps = _player_profile_search_maps_custom;
		break;
	case _search_option_maps_specific:
		{
			c_screen_widget_setup_parameters parameters;
			parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_custom_game_map_select::load_for_play);
			parameters.m_unknownC++;
			parameters.load();
		}
		break;
	}

	if (absolute_index != _search_option_maps_specific)
	{
		profile->search.map_id = _map_id_none;
		csmemset(&profile->search.custom_map_id, 0, sizeof(profile->search.custom_map_id));
		csmemset(profile->search.custom_map_name, 0, sizeof(profile->search.custom_map_name));
	}

	user_interface_save_edit_player_profile_nonblocking();

	user_interface_go_back(get_channel(), get_render_window());
}
