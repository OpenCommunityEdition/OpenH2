#include "mcc/vista.h"

/*
SCREEN_MP_ALPHA_LEGAL_WARNING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/screens/screen_mp_alpha_legal_warning.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_mp_alpha_legal_warning.cpp"

/* ---------- public code */

c_legalese_acceptance_list::c_legalese_acceptance_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_legalese_acceptance_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"legalese acceptance list",
		k_legalese_acceptance_list_item_count,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	m_accepted = false;
}

void c_legalese_acceptance_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 49, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	if (text_widget != NULL)
	{
		string_id string;

		switch (index)
		{
		case 1:
			string = _string_id_i_agree;
			break;
		case 0:
			string = _string_id_i_do_not_agree;
			break;
		default:
			string = _string_id_empty_string;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_legalese_acceptance_list::item_selected(s_event_record * const &event, long const &data_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);

	switch (index)
	{
	case 1:
		user_interface_enter_game_shell(_main_menu_entry_point_default);
		break;
#ifdef _XBOX
	case 0:
		xbox_dashboard_launch(_dashboard_launch_main_menu);
		break;
#endif
	default:
		break;
	}
}

bool c_screen_mp_alpha_legal_warning::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 98, event!=NULL);

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}

	if (!handled)
	{
		handled = c_screen_with_menu::handle_event(event);
	}

	return handled;
}

bool c_screen_mp_alpha_legal_warning::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 118, event!=NULL);
	match_assert(THIS_FILE, 119, event->type==_event_type_automation);

	user_interface_enter_game_shell(_main_menu_entry_point_default);
	handled = true;

	return handled;
}
