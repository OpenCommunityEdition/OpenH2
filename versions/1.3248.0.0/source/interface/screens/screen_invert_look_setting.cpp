#include "mcc/vista.h"

/*
SCREEN_INVERT_LOOK_SETTING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_invert_look_setting.h"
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
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_invert_look_setting.cpp"

/* ---------- public code */

c_invert_look_setting_edit_list::c_invert_look_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_invert_look_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"invert look settings edit list",
		k_number_of_invert_look_settings,
		sizeof(s_list_item_datum),
		THIS_FILE,
		28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_invert_look_setting_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 47, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;

	if (text_widget != NULL)
	{
		switch (index)
		{
		case _invert_look_setting_on:
			string = _string_id_enable;
			break;
		case _invert_look_setting_off:
			string = _string_id_disable;
			break;
		default:
			string = _string_id_invalid;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_invert_look_setting_edit_list::setting_selected(s_event_record * const &event, long const &data_index)
{
	short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	bool invert_look;

	switch (absolute_index)
	{
	case _invert_look_setting_on:
		invert_look = true;
		break;
	case _invert_look_setting_off:
		invert_look = false;
		break;
	default:
		invert_look = false;
		break;
	}

	if (m_mouse)
	{
		profile->controller_settings.flags.set(_controller_settings_flag_mouse_invert_look, invert_look);
	}
	else
	{
		profile->controller_settings.flags.set(_controller_settings_flag_invert_look, invert_look);
	}

	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
