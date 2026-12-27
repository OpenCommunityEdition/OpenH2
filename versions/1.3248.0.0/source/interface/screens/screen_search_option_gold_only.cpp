#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_search_option_gold_only.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_search_option_gold_only.cpp"

/* ---------- public code */

c_search_option_gold_only_edit_list::c_search_option_gold_only_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_search_option_gold_only_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("search option gold only edit list", k_number_of_search_option_gold_only_list_items, sizeof(s_list_item_datum), THIS_FILE, 21);
	match_assert(THIS_FILE, 22, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_search_option_gold_only_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 40, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		string_id string;
		switch (absolute_index)
		{
		case _search_option_gold_only_enabled:
			string = _string_id_enabled;
			break;
		case _search_option_gold_only_disabled:
			string = _string_id_disabled;
			break;
		case _search_option_gold_only_only:
			string = _string_id_only;
			break;
		default:
			string = _string_id_empty_string;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_search_option_gold_only_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 74, 0<=absolute_index && absolute_index<k_number_of_search_option_gold_only_list_items);

	switch (absolute_index)
	{
	case _search_option_gold_only_enabled:
		profile->search.gold_only = _player_profile_search_setting_on;
		break;
	case _search_option_gold_only_disabled:
		profile->search.gold_only = _player_profile_search_setting_off;
		break;
	case _search_option_gold_only_only:
		profile->search.gold_only = _player_profile_search_setting_only;
		break;
	}

	user_interface_save_edit_player_profile_nonblocking();

	user_interface_go_back(get_channel(), get_render_window());
}
