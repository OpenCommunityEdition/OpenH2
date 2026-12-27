#include "mcc/vista.h"

/*
SCREEN_GAMMA_SETTING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_gamma_setting.h"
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
#include "rasterizer/rasterizer_settings.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_gamma_setting.cpp"

/* ---------- public code */

c_gamma_edit_list::c_gamma_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_gamma_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"gamma settings edit list",
		6,
		sizeof(s_list_item_datum),
		THIS_FILE,
		24);
	match_assert(THIS_FILE, 25, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_gamma_edit_list::initialize()
{
	reset_list_item_indices();

	long gamma = rasterizer_settings_get_gamma();

	transfer_focus_to_child(m_children);
	send_highlighted_signal_for_item(m_children);

	for (long index = 0; index < gamma; index++)
	{
		advance_list(1);
	}
}

void c_gamma_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 79, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(get_string_id_from_gamma(index));
	}
}

string_id c_gamma_edit_list::get_string_id_from_gamma(long gamma)
{
	switch (gamma)
	{
	case 0:
		return _string_id_gamma_setting_1;
	case 1:
		return _string_id_gamma_setting_2;
	case 2:
		return _string_id_gamma_setting_3;
	case 3:
		return _string_id_gamma_setting_4;
	case 4:
		return _string_id_gamma_setting_5;
	case 5:
		return _string_id_gamma_setting_6;
	case 6:
		return _string_id_gamma_setting_7;
	case 7:
		return _string_id_gamma_setting_8;
	case 8:
		return _string_id_gamma_setting_9;
	case 9:
		return _string_id_gamma_setting_10;
	case 10:
		return _string_id_gamma_setting_11;
	}

	return _string_id_empty_string;
}

void c_gamma_edit_list::setting_selected(s_event_record * const &event, long const &data_index)
{
	long gamma = DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);

	rasterizer_settings_set_gamma(&gamma);
	user_interface_go_back(get_channel(), get_render_window());
}
