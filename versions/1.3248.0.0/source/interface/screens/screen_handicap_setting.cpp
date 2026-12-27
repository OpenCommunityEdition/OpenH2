#include "mcc/vista.h"

/*
SCREEN_HANDICAP_SETTING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_handicap_setting.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_handicap_setting.cpp"

/* ---------- public code */

c_handicap_setting_edit_list::c_handicap_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_handicap_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("handicap settings edit list", k_user_interface_controller_handicap_count, sizeof(s_datum_header) + sizeof(short), THIS_FILE, 25);
	match_assert(THIS_FILE, 26, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_handicap_setting_edit_list::setting_selected(s_event_record * const &event, long const &datum_index)
{
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 77, profile);

	switch (index)
	{
	case _user_interface_controller_handicap_none:
		user_interface_controller_set_handicap(event->controller, _user_interface_controller_handicap_none);
		break;
	case _user_interface_controller_handicap_minor:
		user_interface_controller_set_handicap(event->controller, _user_interface_controller_handicap_minor);
		break;
	case _user_interface_controller_handicap_moderate:
		user_interface_controller_set_handicap(event->controller, _user_interface_controller_handicap_moderate);
		break;
	case _user_interface_controller_handicap_severe:
		user_interface_controller_set_handicap(event->controller, _user_interface_controller_handicap_severe);
		break;
	}

	user_interface_controller_update_network_properties(event->controller);
	user_interface_go_back(get_channel(), get_render_window());
}

void c_handicap_setting_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 44, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));

	string_id text_id;

	if (text != NULL)
	{
		switch (index)
		{
		case _user_interface_controller_handicap_none:
			text_id = _string_id_handicap_1;
			break;
		case _user_interface_controller_handicap_minor:
			text_id = _string_id_handicap_2;
			break;
		case _user_interface_controller_handicap_moderate:
			text_id = _string_id_handicap_3;
			break;
		case _user_interface_controller_handicap_severe:
			text_id = _string_id_handicap_4;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}
