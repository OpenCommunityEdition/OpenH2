#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_confirm_resolution.h"
#include "interface/screens/screen_display_mode.h"
#include "interface/screens/screen_error_dialog.h"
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

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_display_mode.cpp"

/* ---------- public code */

c_display_mode_edit_list::c_display_mode_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_in_game(false),
	m_item_selected_slot(this, &c_display_mode_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"display mode settings edit list",
		NUMBEROF(m_list_items),
		sizeof(s_list_item_datum),
		THIS_FILE,
		36);
	match_assert(THIS_FILE, 37, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_display_mode_edit_list::initialize()
{
	reset_list_item_indices();

	long display_mode = rasterizer_settings_get_display_mode();
	if (display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		display_mode = _rasterizer_settings_display_mode_fullscreen;
	}

	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	for (long i = 0; i < display_mode; i++)
	{
		advance_list(1);
	}
}

string_id c_display_mode_edit_list::get_string_id_from_display_mode(long display_mode)
{
	string_id string;

	switch (display_mode)
	{
	case _rasterizer_settings_display_mode_funky_full_screen:
		match_assert(THIS_FILE, 81, 0);
	case _rasterizer_settings_display_mode_fullscreen:
		string = _string_id_display_mode_full;
		break;
	case _rasterizer_settings_display_mode_windowed:
		string = _string_id_display_mode_window;
		break;
	default:
		string = _string_id_empty_string;
		break;
	}

	return string;
}

void c_display_mode_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 98, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(get_string_id_from_display_mode(index));
	}
}

void c_display_mode_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	match_assert(THIS_FILE, 122, absolute_index<=_rasterizer_settings_display_mode_last_user_selectable);
	if (absolute_index > _rasterizer_settings_display_mode_last_user_selectable)
	{
		absolute_index = _rasterizer_settings_display_mode_fullscreen;
	}

	if (absolute_index == _rasterizer_settings_display_mode_fullscreen && !rasterizer_settings_resolution_modes_available())
	{
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_no_fullscreen_res, _console_window, NONE, NULL, NULL);
	}
	else
	{
		c_screen_confirm_resolution::save_current_settings();
		rasterizer_settings_set_display_mode(&absolute_index);
		long resolution = rasterizer_settings_get_resolution();
		rasterizer_settings_set_resolution(&resolution);
		rasterizer_settings_apply(false, false);

		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			FLAG(event->controller),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			c_screen_confirm_resolution::load);
		parameters.load();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
