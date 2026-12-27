#include "mcc/vista.h"

/*
SCREEN_FILTER_SELECT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "interface/screens/screen_filter_select.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_option_dedicated_server.h"
#include "interface/screens/screen_search_option_favorites.h"
#include "interface/screens/screen_search_option_gametype.h"
#include "interface/screens/screen_search_option_gold_only.h"
#include "interface/screens/screen_search_option_maps.h"
#include "interface/screens/screen_search_option_max_players.h"
#include "interface/screens/screen_search_option_show_full_games.h"
#include "interface/screens/screen_search_option_variant.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_filter_select.cpp"

/* ---------- public code */

c_filter_select_list::c_filter_select_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_filter_select_list::item_selected),
	m_search_profile(NULL)
{
	m_list_data = user_interface_data_new_tracked("filter_select list", k_number_of_filter_select_items, sizeof(s_list_item_datum), THIS_FILE, 49);
	match_assert(THIS_FILE, 50, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	if (user_interface_get_edit_player_profile_index() != NONE)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
	user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
	m_search_profile = user_interface_get_edit_player_profile();

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_filter_select_list::~c_filter_select_list()
{
	user_interface_save_edit_player_profile_nonblocking();
}

bool c_filter_select_list::handle_event(s_event_record *event)
{
	return c_list_widget::handle_event(event);
}

/* Nobody calls this in the game; the name is ours. */

void c_filter_select_list::item_selected(s_event_record * const &event, long const &data_index)
{
	if (datum_try_and_get(m_list_data, data_index) != NULL)
	{
		short item_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
		c_screen_widget_setup_parameters parameters;

		switch (item_index)
		{
		case _filter_select_item_map:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_maps_menu::load);
			parameters.load();
			break;
		case _filter_select_item_gametype:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_gametype_menu::load);
			parameters.load();
			break;
		case _filter_select_item_variant:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_variant_menu::load);
			parameters.load();
			break;
		case _filter_select_item_gold_only:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_gold_only_menu::load);
			parameters.load();
			break;
		case _filter_select_item_dedicated_server:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_dedicated_server_menu::load);
			parameters.load();
			break;
		case _filter_select_item_max_players:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_max_players_menu::load);
			parameters.load();
			break;
		case _filter_select_item_favorites:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_favorites_menu::load);
			parameters.load();
			break;
		case _filter_select_item_description:
			virtual_keyboard_invoke(event->controller, _context_new_clan_name, m_search_profile->search.description, NUMBEROF(m_search_profile->search.description));
			break;
		case _filter_select_item_show_full_games:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_show_full_games_menu::load);
			parameters.load();
			break;
		case _filter_select_item_restore_search_options:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_network_squad_browser::load_for_xbox_live);
			build_default_search(&m_search_profile->search);
			break;
		default:
			match_unreachable(THIS_FILE, 429);
		}
	}
}

c_screen_filter_select::c_screen_filter_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_filter_select, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

bool c_screen_filter_select::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press && event->component == _controller_component_button_b)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	return c_screen_widget::handle_event(event);
}

c_screen_widget *c_screen_filter_select::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_filter_select *screen = UI_NEW(THIS_FILE, 451)
		c_screen_filter_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 452, screen != NULL);

	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

void c_screen_filter_select::update()
{
	c_user_interface_widget::update();
}
