#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_safe_area_setting.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_safe_area_setting.cpp"

/* ---------- public code */

c_safe_area_edit_list::c_safe_area_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_safe_area_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("hud size settings edit list", k_number_of_safe_area_settings, sizeof(s_list_item_datum), THIS_FILE, 24);
	match_assert(THIS_FILE, 25, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_safe_area_edit_list::initialize()
{
	reset_list_item_indices();

	long current_index = rasterizer_settings_get_safe_area();
	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	for (long i = 0; i < current_index; i++)
	{
		advance_list(1);
	}
}

string_id c_safe_area_edit_list::get_string_id_from_safe_area(long safe_area)
{
	switch (safe_area)
	{
	case _safe_area_setting_off:
		return _string_id_off;
	case _safe_area_setting_on:
		return _string_id_on;
	}

	return _string_id_empty_string;
}

void c_safe_area_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 70, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(get_string_id_from_safe_area(absolute_index));
	}
}

void c_safe_area_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long safe_area_setting = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	rasterizer_settings_set_safe_area(&safe_area_setting);

	user_interface_go_back(get_channel(), get_render_window());
}
