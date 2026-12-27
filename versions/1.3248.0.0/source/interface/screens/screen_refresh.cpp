#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_confirm_resolution.h"
#include "interface/screens/screen_refresh.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_settings.h"
#include "tag_files/string_ids.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_refresh.cpp"

/* ---------- public code */

c_refresh_edit_list::c_refresh_edit_list(short controller_mask, long resolution) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_refresh_edit_list::setting_selected),
	m_resolution(resolution)
{
	m_list_data = user_interface_data_new_tracked("refresh settings edit list", rasterizer_settings_get_resolution_refresh_rate_count(resolution), sizeof(s_list_item_datum), THIS_FILE, 28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_refresh_edit_list::initialize()
{
	reset_list_item_indices();
	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	long refresh_rate = rasterizer_settings_get_refresh_rate();
	for (long i = 0; i < rasterizer_settings_get_resolution_refresh_rate_count(m_resolution) && rasterizer_settings_get_resolution_refresh_rate(m_resolution, i) < refresh_rate; i++)
	{
		advance_list(1);
	}
}

void c_refresh_edit_list::get_refresh_rate_string(long refresh_rate_index, wchar_t *string, unsigned long string_count)
{
	swprintf_s(string, string_count, L"%dHz", rasterizer_settings_get_resolution_refresh_rate(m_resolution, refresh_rate_index));
}

void c_refresh_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 73, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		wchar_t string[8];
		get_refresh_rate_string(absolute_index, string, NUMBEROF(string));
		text_widget->set_string(string);
	}
}

void c_refresh_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	c_screen_confirm_resolution::save_current_settings();

	long refresh_rate = rasterizer_settings_get_resolution_refresh_rate(m_resolution, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));
	rasterizer_settings_set_refresh_rate(&refresh_rate);
	rasterizer_settings_set_resolution(&m_resolution);
	rasterizer_settings_apply(false, false);

	c_screen_widget_setup_parameters parameters;
	parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_confirm_resolution::load);
	parameters.load();

	user_interface_go_back(get_channel(), get_render_window());
}
