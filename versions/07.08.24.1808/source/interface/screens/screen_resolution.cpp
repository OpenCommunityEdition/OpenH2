/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_refresh.h"
#include "interface/screens/screen_resolution.h"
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

#define THIS_FILE "..\\interface\\screens\\screen_resolution.cpp"

/* ---------- public code */

c_resolution_edit_list::c_resolution_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_resolution_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("resolution settings edit list", rasterizer_settings_get_resolution_count(), sizeof(s_list_item_datum), THIS_FILE, 27);
	match_assert(THIS_FILE, 28, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_resolution_edit_list::initialize()
{
	reset_list_item_indices();

	long current_index = rasterizer_settings_get_resolution();
	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	for (long i = 0; i < current_index; i++)
	{
		advance_list(1);
	}
}

void c_resolution_edit_list::get_resolution_string(long resolution_index, wchar_t *string, unsigned long string_count)
{
	swprintf_s(string, string_count, L"%dx%d", rasterizer_settings_get_resolution_width(resolution_index), rasterizer_settings_get_resolution_height(resolution_index));
}

void c_resolution_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 69, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		wchar_t string[32];
		get_resolution_string(absolute_index, string, NUMBEROF(string));
		text_widget->set_string(string);
	}
}

void c_resolution_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long resolution = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_screen_widget_setup_parameters parameters;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed)
	{
		rasterizer_settings_set_resolution(&resolution);
		rasterizer_settings_apply(false, false);
	}
	else
	{
		parameters.m_unknownC = resolution;
		parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_refresh_menu::load);
		parameters.load();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
