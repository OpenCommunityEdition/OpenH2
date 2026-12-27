#include "mcc/vista.h"

/*
SCREEN_FIND_GAME_MENU.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_find_game_menu.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_options.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_find_game_menu.cpp"

/* ---------- public code */

c_find_game_menu_list::c_find_game_menu_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_find_game_menu_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"find games menu list",
		k_number_of_find_game_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		30);
	match_assert(THIS_FILE, 31, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_find_game_menu_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 49, item!=NULL);

	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);

	if (text_widget != NULL)
	{
		switch ((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(item->get_data_index()))
		{
		case _find_game_menu_quickmatch:
			text_widget->set_string_from_string_id(_string_id_quickmatch);
			break;
		case _find_game_menu_optimatch:
			text_widget->set_string_from_string_id(_string_id_optimatch);
			break;
		case _find_game_menu_find_games:
			text_widget->set_string_from_string_id(_string_id_find_games);
			break;
		}
	}
}

void c_find_game_menu_list::item_selected(s_event_record * const &event, long const &data_index)
{
	if (datum_try_and_get(m_list_data, data_index) != NULL)
	{
		short item_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
		c_screen_widget_setup_parameters parameters;

		switch (item_index)
		{
		case _find_game_menu_quickmatch:
			if (!shell_command_line_flag_is_set(_shell_command_line_flag_unknown17) && user_interface_guide_get()->has_multiplayer_privilege())
			{
				parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_matchmaking_progress::load);
				parameters.load();
			}
			else
			{
				display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_confirm_upsell_gold, _console_window, FLAG(event->controller), NULL, NULL);
			}
			break;
		case _find_game_menu_optimatch:
			if (!shell_command_line_flag_is_set(_shell_command_line_flag_unknown17) && user_interface_guide_get()->has_multiplayer_privilege())
			{
				parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, c_screen_search_options::load);
				parameters.load();
			}
			else
			{
				display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_confirm_upsell_gold, _console_window, FLAG(event->controller), NULL, NULL);
			}
			break;
		case _find_game_menu_find_games:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, c_screen_network_squad_browser::load_for_xbox_live);
			parameters.load();
			break;
		default:
			match_unreachable(THIS_FILE, 152);
			break;
		}
	}
}
