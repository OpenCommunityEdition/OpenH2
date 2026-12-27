/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "interface/screens/screen_lod_setting.h"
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
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_lod_setting.cpp"

/* ---------- public code */

c_lod_edit_list::c_lod_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_lod_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("LOD settings edit list", k_number_of_lod_settings, sizeof(s_list_item_datum), THIS_FILE, 25);
	match_assert(THIS_FILE, 26, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_lod_edit_list::initialize()
{
	reset_list_item_indices();

	long current_index = rasterizer_settings_get_level_of_detail();
	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	for (long i = 0; i < current_index; i++)
	{
		advance_list(1);
	}
}

string_id c_lod_edit_list::get_string_id_from_level_of_detail(long level_of_detail)
{
	switch (level_of_detail)
	{
	case _lod_setting_high:
		return _string_id_lod_setting_high;
	case _lod_setting_medium:
		return _string_id_lod_setting_medium;
	case _lod_setting_low:
		return _string_id_lod_setting_low;
	}

	return _string_id_empty_string;
}

void c_lod_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 73, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(get_string_id_from_level_of_detail(absolute_index));
	}
}

void c_lod_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long lod_setting = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	rasterizer_settings_set_level_of_detail(&lod_setting);
	if (global_rasterizer_data != NULL)
	{
		rasterizer_targets_dispose();
		rasterizer_targets_initialize();
		texture_cache_flush();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
