#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <wchar.h>
#include "achievements/achievement_manager.h"
#include "bitmaps/bitmap_group.h"
#include "game/campaign.h"
#include "game/game_engine_util.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_game_details.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_strings.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_network_squad_browser.cpp"

static real const k_disabled_refresh_alpha = 0.2f;

enum
{
	k_maximum_listed_squads = 200,
	k_maximum_players_per_squad = 16,
	k_game_list_skin_max_texts = 7,
	k_automation_search_timeout_milliseconds = 60000,

	k_sorted_squad_list_end = -99
};

enum
{
	_squad_item_text_session_name = 0,
	_squad_item_text_map_name,
	_squad_item_text_game_type,
	_squad_item_text_variant_name,
	_squad_item_text_player_count,
	_squad_item_text_status,

	_squad_item_bitmap_dedicated_server_or_favorite = 2,
	_squad_item_bitmap_privacy,
	_squad_item_bitmap_custom_map,
	_squad_item_bitmap_friends,
	_squad_item_bitmap_connection_quality,

	/* in a system link game: the text of the item that makes a new game */
	_squad_item_text_create_new_game = 6
};

enum
{
	_browser_first_text = 2,
	_browser_text_game_type = 2,
	_browser_text_help = 4,
	_browser_text_session,
	_browser_text_search = 11,
	_browser_last_text = 11,
	_browser_text_ping,
	_browser_text_median_ping,
	_browser_text_status,

	_browser_bitmap_map = 1,
	_browser_bitmap_game_type = 4,
	_browser_first_sort_arrow_bitmap = 24,
	_browser_bitmap_unknown32 = 32,
	_browser_first_normal_column_bitmap = 33,
	_browser_bitmap_unknown41 = 41,
	_browser_first_hovered_column_bitmap = 42
};

/* ---------- types */

struct s_network_squad_list_item : s_datum_header
{
	long advertised_squad_index;
	bool is_create_new_game;
};

struct s_sorted_squad
{
	long next;
	long squad_index;
};

struct s_header_widget
{
	e_widget_type type;
	long index;
	string_id help_string;
	long sort_field;
	long column;
};

/* ---------- globals */

static e_desired_multiplayer_mode g_squad_browser_desired_multiplayer_mode = _desired_multiplayer_mode_custom;
static long g_currently_selected_advertised_squad_index = NONE;

long k_header_widget_count = 9;

static s_header_widget g_header_widgets[] =
{
	{ _widget_type_bitmap, 9, _string_id_favorites_header_help, _squad_sort_field_favorite, 0 },
	{ _widget_type_bitmap, 6, _string_id_ds_header_help, _squad_sort_field_dedicated_server, 1 },
	{ _widget_type_text, 5, _string_id_game_name_header_help, _squad_sort_field_session_name, 2 },
	{ _widget_type_text, 6, _string_id_map_header_help, _squad_sort_field_map_name, 3 },
	{ _widget_type_bitmap, 8, _string_id_playlist_header_help, _squad_sort_field_custom_map, 4 },
	{ _widget_type_text, 7, _string_id_game_type_header_help, _squad_sort_field_game_type, 5 },
	{ _widget_type_text, 10, _string_id_variant_header_help, _squad_sort_field_variant_name, 6 },
	{ _widget_type_text, 8, _string_id_players_header_help, _squad_sort_field_player_count, 7 },
	{ _widget_type_text, 9, _string_id_status_header_help, _squad_sort_field_status, 8 }
};

/* ---------- private code */

s_network_search_criteria build_search_criteria(s_player_profile_search const *search);

bool system_link_port_in_use_callback(e_controller_index controller_index)
{
	if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu))
	{
		user_interface_enter_game_shell((e_main_menu_entry_point)2);
	}

	return true;
}

/* ---------- public code */

c_network_squad_list::c_network_squad_list(short controller_mask, bool xbox_live) :
	c_list_widget(controller_mask),
	m_list_items(NULL),
	m_live_list_items(),
	m_network_list_items(),
	m_sorted(false),
	m_automation_search_start_time(0),
	m_item_selected_slot(this, &c_network_squad_list::try_to_join_network_squad),
	m_squad_index_to_focus(NONE),
	m_active(false),
	m_xbox_live(xbox_live)
{
	if (m_xbox_live)
	{
		m_list_items = m_live_list_items;
		m_list_item_count = k_live_squad_list_item_count;
		m_list_data = user_interface_data_new_tracked("live squad list", k_maximum_listed_squads, sizeof(s_network_squad_list_item), THIS_FILE, 118);
		match_assert(THIS_FILE, 119, m_list_data!=NULL);
	}
	else
	{
		m_list_items = m_network_list_items;
		m_list_item_count = k_network_squad_list_item_count;
		m_list_data = user_interface_data_new_tracked("network squad list", k_maximum_listed_squads + 1, sizeof(s_network_squad_list_item), THIS_FILE, 131);
		match_assert(THIS_FILE, 132, m_list_data!=NULL);
	}

	data_make_valid(m_list_data);

	for (long i = 0; i < NUMBEROF(m_sort_fields); i++)
	{
		m_sort_fields[i].field = _squad_sort_field_none;
		m_sort_fields[i].direction = _squad_sort_direction_ascending;
	}
	m_sort_fields[0].field = _squad_sort_field_session_name;
	m_sort_fields[0].direction = _squad_sort_direction_ascending;

	update_list_contents();
	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_network_squad_list::dispose(void)
{
	g_currently_selected_advertised_squad_index = NONE;
	c_list_widget::dispose();
}

bool c_network_squad_list::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	if (!get_current_animation_transitioning_out())
	{
		switch (event->event_value)
		{
		case _automation_mode_system_link_auto:
			handled = handle_automation_mode_system_link_auto(event);
			break;
		case _automation_mode_system_link_auto_host:
			handled = handle_automation_mode_system_link_auto_host(event);
			break;
		case _automation_mode_system_link_auto_join:
			handled = handle_automation_mode_system_link_auto_join(event);
			break;
		case _automation_mode_system_link_manual:
			handled = handle_automation_mode_system_link_manual(event);
			break;
		case _automation_mode_xbox_live_auto:
			handled = handle_automation_mode_xbox_live_auto(event);
			break;
		case _automation_mode_xbox_live_auto_host:
			handled = handle_automation_mode_xbox_live_auto_host(event);
			break;
		case _automation_mode_xbox_live_auto_join:
			handled = handle_automation_mode_xbox_live_auto_join(event);
			break;
		case _automation_mode_xbox_live_manual:
			handled = handle_automation_mode_xbox_live_manual(event);
			break;
		case _automation_mode_matchmaking:
			handled = handle_automation_mode_matchmaking(event);
			break;
		default:
			console_printf("unhandled automation type");
			break;
		}
	}
	return handled;
}

bool c_network_squad_list::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 254, event!=NULL);

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}
	if (event->type == _event_type_mouse_click)
	{
		handled = get_parent_screen()->handle_event(event);
	}
	if (event->type == _event_type_scroll_up)
	{
		advance_page(-1);
		handled = true;
	}
	if (event->type == _event_type_scroll_down)
	{
		advance_page(1);
		handled = true;
	}
	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_network_squad_list::advance_page(char direction)
{
	if (direction > 0)
	{
		advance_list(1);
		long focused_index = get_focused_item_index();
		if (list_has_more_items_down())
		{
			advance_list(1);
		}
		restore_focused_list_item_by_datum_index(focused_index);
	}
	if (direction < 0)
	{
		advance_list(-1);
		long focused_index = get_focused_item_index();
		if (list_has_more_items_up())
		{
			advance_list(-1);
		}
		restore_focused_list_item_by_datum_index(focused_index);
	}
}

bool c_network_squad_list::handle_automation_mode_system_link_auto(s_event_record *event)
{
	bool handled = true;
	wchar_t const *desired_name = user_interface_get_automation_desired_network_session_name();
	if (desired_name != NULL && desired_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(desired_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else if (current_time - m_automation_search_start_time >= k_automation_search_timeout_milliseconds)
		{
			console_printf("###automation: tired of looking for the desired game, creating it...");
			long first_index = data_next_index(m_list_data, NONE);
			if (first_index != NONE)
			{
				try_to_join_network_squad(event, first_index);
			}
		}
		else
		{
			console_printf(
				"###automation: searching for game for %d more seconds",
				(k_automation_search_timeout_milliseconds - (current_time - m_automation_search_start_time)) / 1000);
		}
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_auto_host(s_event_record *event)
{
	bool handled = true;
	console_printf("###automation: creating system link game");
	long datum_index = data_next_index(m_list_data, NONE);
	if (datum_index != NONE)
	{
		try_to_join_network_squad(event, datum_index);
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_auto_join(s_event_record *event)
{
	bool handled = true;
	wchar_t const *session_name = user_interface_get_automation_desired_network_session_name();
	if (session_name != NULL && session_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(session_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else
		{
			console_printf("###automation: haven't found the game we are looking for yet...");
		}
	}
	else
	{
		console_printf("###automation error: no desired session name!");
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_manual(s_event_record *event)
{
	return handle_automation_mode_system_link_auto_host(event);
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto(s_event_record *event)
{
	bool handled = true;
	wchar_t const *desired_name = user_interface_get_automation_desired_network_session_name();
	if (desired_name != NULL && desired_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(desired_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else if (current_time - m_automation_search_start_time >= k_automation_search_timeout_milliseconds)
		{
			console_printf("###automation: tired of looking for the desired game, creating it...");
			long first_index = data_next_index(m_list_data, NONE);
			if (first_index != NONE)
			{
				try_to_join_network_squad(event, first_index);
			}
		}
		else
		{
			console_printf(
				"###automation: searching for game for %d more seconds",
				(k_automation_search_timeout_milliseconds - (current_time - m_automation_search_start_time)) / 1000);
		}
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto_host(s_event_record *event)
{
	bool handled = true;
	console_printf("###automation: creating xbox live game");
	long datum_index = data_next_index(m_list_data, NONE);
	if (datum_index != NONE)
	{
		try_to_join_network_squad(event, datum_index);
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto_join(s_event_record *event)
{
	bool handled = true;
	wchar_t const *session_name = user_interface_get_automation_desired_network_session_name();
	if (session_name != NULL && session_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(session_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else
		{
			console_printf("###automation: haven't found the game we are looking for yet...");
		}
	}
	else
	{
		console_printf("###automation error: no desired session name!");
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_manual(s_event_record *event)
{
	return handle_automation_mode_xbox_live_auto_host(event);
}

bool c_network_squad_list::handle_automation_mode_matchmaking(s_event_record *event)
{
	console_printf("###automation error: unexpected, matchmaking at squad browser");
	return false;
}

long compare_squads(long left_squad_index, long right_squad_index, s_squad_sort_field const *sort_field, bool xbox_live);

void sorted_squads_insert(s_sorted_squad *squads, long first, long last, long new_entry, long squad_index, s_squad_sort_field const *sort_fields, long sort_fields_count, long sort_field_index, bool xbox_live)
{
	match_assert(THIS_FILE, 1208, sort_field_index < sort_fields_count);

	long first_equal = NONE;
	long last_equal = NONE;
	long entry = first;

	while (squads[entry].next != k_sorted_squad_list_end && entry != last)
	{
		long result = compare_squads(squad_index, squads[squads[entry].next].squad_index, &sort_fields[sort_field_index], xbox_live);
		if (result >= 0 && first_equal == NONE)
		{
			first_equal = entry;
		}
		if (result > 0)
		{
			last_equal = entry;
			break;
		}
		entry = squads[entry].next;
	}

	if (first_equal == NONE)
	{
		last_equal = entry;
		first_equal = entry;
	}
	if (last_equal == NONE)
	{
		last_equal = entry;
	}

	if (first_equal != last_equal && sort_field_index + 1 < sort_fields_count && sort_fields[sort_field_index + 1].field != _squad_sort_field_none)
	{
		sorted_squads_insert(squads, first_equal, last_equal, new_entry, squad_index, sort_fields, sort_fields_count, sort_field_index + 1, xbox_live);
	}
	else
	{
		squads[new_entry].squad_index = squad_index;
		squads[new_entry].next = squads[first_equal].next;
		squads[first_equal].next = new_entry;
	}
}

void c_network_squad_list::show_game_details(long advertised_squad_index, e_controller_index controller_index, bool unknown)
{
	s_screen_game_details_setup_parameters setup_parameters;

	setup_parameters.initialize(
		FLAG(controller_index),
		_user_interface_channel_gameshell_dialog,
		_console_window,
		m_xbox_live ? c_screen_game_details::load_for_xbox_live : c_screen_game_details::load);
	if (unknown)
	{
		setup_parameters.m_unknownC++;
	}
	setup_parameters.available_squad_index = advertised_squad_index;
	setup_parameters.load();
}

c_screen_widget *(*c_screen_network_squad_browser::get_load_function(void))(c_screen_widget_setup_parameters *)
{
	return m_xbox_live ? &c_screen_network_squad_browser::load_for_xbox_live : &c_screen_network_squad_browser::load_for_system_link;
}

c_screen_network_squad_browser::c_screen_network_squad_browser(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask,
	bool xbox_live) :
	c_screen_with_menu(xbox_live ? _screen_live_game_browser : _screen_network_squad_browser, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask, xbox_live),
	m_xbox_live(xbox_live),
	m_available_squads_initialized(false),
	m_unknown1F02(false),
	m_selected_column(0),
	m_use_profile_search(false)
{
}

__declspec(noinline) void c_screen_network_squad_browser::start_search()
{
	if (m_available_squads_initialized)
	{
		user_interface_available_squads_dispose();
		m_available_squads_initialized = false;
	}

	if (m_use_profile_search)
	{
		s_player_profile profile;
		long profile_index = 0;
		user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
		s_network_search_criteria criteria = build_search_criteria(&profile.search);
		m_available_squads_initialized = user_interface_available_squads_initialize(m_xbox_live, &criteria);
	}
	else
	{
		m_available_squads_initialized = user_interface_available_squads_initialize(m_xbox_live, NULL);
		if (!m_available_squads_initialized && m_xbox_live)
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_locater_service_failed,
				_console_window,
				NONE,
				NULL,
				NULL);
		}
	}

	if (!m_xbox_live && !transport_system_link_available())
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_system_link_port_in_use,
			_console_window,
			user_interface_controller_get_signed_in_controllers_mask(),
			NULL,
			system_link_port_in_use_callback,
			NULL);
	}
}

void c_screen_network_squad_browser::dispose(void)
{
	if (m_available_squads_initialized)
	{
		user_interface_available_squads_dispose();
		m_available_squads_initialized = false;
	}
	c_user_interface_widget::dispose();
}

bool c_screen_network_squad_browser::handle_event(s_event_record *event)
{
	bool handled = false;

	switch (event->type)
	{
	case _event_type_tab_left:
		m_selected_column = PIN(m_selected_column - 1, 0, k_header_widget_count - 1);
		update_selected_column();
		handled = true;
		break;

	case _event_type_tab_right:
		m_selected_column = PIN(m_selected_column + 1, 0, k_header_widget_count - 1);
		update_selected_column();
		handled = true;
		break;

	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (!m_xbox_live)
			{
				e_user_interface_channel channel = get_channel();
				e_window_index window_index = get_render_window();
				if (!user_interface_go_back_to_screen(channel, window_index, _screen_main_menu))
				{
					user_interface_enter_game_shell((e_main_menu_entry_point)2);
				}
				handled = true;
			}
			else
			{
				user_interface_go_back(get_channel(), get_render_window());
			}
			break;

		case _controller_component_button_x:
			m_list.sort_by_column(event, m_selected_column);
			update_sort_arrows(m_selected_column);
			handled = true;
			break;

		case _controller_component_button_y:
			if (m_xbox_live && network_search_can_restart(true))
			{
				if (!user_interface_friends_get()->enumeration_active())
				{
					user_interface_friends_get()->start_enumeration();
				}
				start_search();
			}
			handled = true;
			break;
		}
		break;

	case _event_type_mouse_click:
		if (get_header_widget_at_cursor(true) != NULL)
		{
			m_list.sort_by_column(event, m_selected_column);
			update_sort_arrows(m_selected_column);
			handled = true;
		}
		else
		{
			get_column_at_cursor(true);
		}
		break;
	}

	if (!handled)
	{
		handled = c_screen_with_menu::handle_event(event);
	}

	return handled;
}

long c_screen_network_squad_browser::get_header_widget_index(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2100, column >=0 && column < k_header_widget_count);

	s_header_widget header_widget = g_header_widgets[column];
	return header_widget.index;
}

c_bitmap_widget *c_screen_network_squad_browser::get_normal_column_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2145, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_normal_column_bitmap);
}

c_bitmap_widget *c_screen_network_squad_browser::get_hovered_column_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2155, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_hovered_column_bitmap);
}

void c_screen_network_squad_browser::update_selected_column()
{
	if (m_xbox_live)
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_bitmap_widget *normal_column = get_normal_column_bitmap(i);
			match_assert(THIS_FILE, 2201, normal_column);
			normal_column->set_visible(false);
		}

		c_bitmap_widget *selected_column = get_normal_column_bitmap(NONE);
		if (selected_column != NULL)
		{
			selected_column->set_visible(true);
		}
	}
}

void c_screen_network_squad_browser::update_hovered_column()
{
	for (long i = 0; i < k_header_widget_count; i++)
	{
		c_bitmap_widget *hovered_bitmap = get_hovered_column_bitmap(i);
		match_assert(THIS_FILE, 2217, hovered_bitmap);
		hovered_bitmap->set_visible(false);
	}

	c_user_interface_widget *header_widget = get_header_widget_at_cursor(false);
	if (header_widget != NULL)
	{
		c_bitmap_widget *hovered_bitmap = get_hovered_column_bitmap(get_column_of_header_widget(header_widget));
		if (hovered_bitmap != NULL)
		{
			hovered_bitmap->set_visible(true);
		}
	}
}

c_user_interface_widget *c_screen_network_squad_browser::get_header_widget_at_cursor(bool select)
{
	point2d cursor;

	user_interface_get_cursor_position(&cursor);
	if (m_xbox_live && !user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog))
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_user_interface_widget *widget = get_header_widget(i);
			if (widget != NULL && widget->point_in_mouse_region(&cursor))
			{
				if (select && i != m_selected_column)
				{
					m_selected_column = i;
					update_selected_column();
				}
				return widget;
			}
		}
	}

	return NULL;
}

long c_screen_network_squad_browser::get_column_at_cursor(bool select)
{
	point2d cursor;

	user_interface_get_cursor_position(&cursor);

	long column = NONE;
	if (m_xbox_live && !user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog))
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_bitmap_widget *bitmap = get_normal_column_bitmap(i);
			if (bitmap != NULL && bitmap->point_in_unprojected_bounds(&cursor))
			{
				column = i;
				if (select && i != m_selected_column)
				{
					m_selected_column = i;
					update_selected_column();
				}
				break;
			}
		}
		return column;
	}

	return 0;
}

c_user_interface_widget *c_screen_network_squad_browser::get_header_widget(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2113, column >=0 && column < k_header_widget_count);

	s_header_widget header_widget = g_header_widgets[column];
	return try_and_get_nth_widget_of_type(header_widget.type, (short)header_widget.index, false);
}

__declspec(noinline) long c_screen_network_squad_browser::get_column_of_header_widget(c_user_interface_widget const *widget)
{
	match_assert(THIS_FILE, 2123, widget);

	long column = NONE;

	for (long i = 0; i < k_header_widget_count; i++)
	{
		if (get_header_widget(i) == widget)
		{
			column = i;
			break;
		}
	}

	return column;
}

void c_screen_network_squad_browser::update_sort_arrows(long column)
{
	s_squad_sort_field sort_field = m_list.get_sort_field_by_priority(0);

	for (long i = 0; i < k_header_widget_count; i++)
	{
		c_bitmap_widget *arrow = get_sort_arrow_bitmap(i);
		if (arrow != NULL)
		{
			arrow->set_current_sprite_frame((short)(i == column ? sort_field.direction + 1 : 0));
		}
	}
}

c_bitmap_widget *c_screen_network_squad_browser::get_sort_arrow_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2165, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_sort_arrow_bitmap);
}

s_squad_sort_field c_network_squad_list::get_sort_field_by_priority(long priority)
{
	if (priority < 0)
	{
		priority = 0;
	}
	else if (priority > k_maximum_squad_sort_fields)
	{
		priority = k_maximum_squad_sort_fields;
	}
	return m_sort_fields[priority];
}

long c_network_squad_list::automation_locate_advertised_squad_by_name(wchar_t const *name)
{
	long result = NONE;
	c_data_iterator<s_network_squad_list_item> iterator;
	iterator.begin(m_list_data);
	while (iterator.next())
	{
		s_network_squad_list_item *item = iterator.get_datum();
		if (!item->is_create_new_game &&
			item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(item->advertised_squad_index))
		{
			s_network_squad_status_data const *status = user_interface_available_squad_get_status(item->advertised_squad_index);
			if (status != NULL && ustrncmp(name, status->session_name, 32) == 0)
			{
				result = item->advertised_squad_index;
				break;
			}
		}
	}
	return result;
}

s_network_squad_status_data const *c_network_squad_list::get_target_network_game(void)
{
	s_network_squad_status_data const *game_data = NULL;
	long focused_index = get_focused_item_index();
	if (focused_index != NONE)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, focused_index, s_network_squad_list_item);
		if (!item->is_create_new_game &&
			item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(item->advertised_squad_index))
		{
			game_data = user_interface_available_squad_get_status(item->advertised_squad_index);
		}
	}
	return game_data;
}

void c_network_squad_list::set_primary_sort_field(s_squad_sort_field const *sort_field)
{
	long position = k_maximum_squad_sort_fields - 1;

	for (long i = 0; i < NUMBEROF(m_sort_fields); i++)
	{
		if (m_sort_fields[i].field == sort_field->field || !m_sort_fields[i].active)
		{
			position = i;
			break;
		}
	}
	for (long i = position; i > 0; i--)
	{
		m_sort_fields[i] = m_sort_fields[i - 1];
	}
	m_sort_fields[0] = *sort_field;
}

void c_network_squad_list::clear_sort_field(long priority)
{
	m_sort_fields[PIN(priority, 0, k_maximum_squad_sort_fields)].active = false;
}

c_user_interface_widget *c_screen_network_squad_browser::get_nth_child(long n)
{
	c_user_interface_widget *result = NULL;

	if (n >= 0)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			if (n-- == 0)
			{
				result = child;
				break;
			}
		}
	}

	return result;
}

void c_network_squad_list::update_list_contents(void)
{
	if (m_list_data != NULL && m_active)
	{
		s_sorted_squad sorted_squads[k_maximum_listed_squads + 1];
		long datum_index = 0;
		long squad_index;
		long entry;

		sorted_squads[0].next = k_sorted_squad_list_end;
		for (entry = 1, squad_index = user_interface_available_squads_iterate(NONE);
			entry <= k_maximum_listed_squads && squad_index != NONE;
			entry++, squad_index = user_interface_available_squads_iterate(squad_index))
		{
			sorted_squads_insert(sorted_squads, 0, NONE, entry, squad_index, m_sort_fields, k_maximum_squad_sort_fields, 0, m_xbox_live);
		}

		long previous_count = m_list_data->actual_count;
		long focused_index = get_focused_item_index();
		if (focused_index == NONE)
		{
			focused_index = data_next_index(m_list_data, NONE);
		}
		data_delete_all(m_list_data);

		if (!m_xbox_live)
		{
			datum_index = datum_new(m_list_data);
			s_network_squad_list_item *item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
			item_data->is_create_new_game = true;
			item_data->advertised_squad_index = NONE;
		}

		s_transport_secure_address local_secure_address;
		bool have_local_address = transport_secure_address_get(&local_secure_address, NULL);

		for (entry = sorted_squads[0].next; entry != k_sorted_squad_list_end && datum_index != NONE; entry = sorted_squads[entry].next)
		{
			s_network_squad_status_data const *session_status;
			s_available_session *available_squad_session;

			squad_index = sorted_squads[entry].squad_index;
			if (user_interface_available_squad_exists(squad_index))
			{
				session_status = user_interface_available_squad_get_status(squad_index);
				available_squad_session = user_interface_available_squad_get(squad_index);
			}
			else
			{
				session_status = NULL;
				available_squad_session = NULL;
			}

			bool is_self_hosted = false;
			if (have_local_address && session_status != NULL)
			{
				is_self_hosted = transport_secure_address_compare(&session_status->host_address, &local_secure_address);
			}
			if (available_squad_session != NULL && available_squad_session->connect_established && !is_self_hosted)
			{
				datum_index = datum_new(m_list_data);
				if (datum_index == NONE)
				{
					break;
				}
				s_network_squad_list_item *item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
				item_data->is_create_new_game = false;
				item_data->advertised_squad_index = squad_index;
			}
		}

		bool rebuild_list = m_list_items[0].get_data_index() == NONE || previous_count != m_list_data->actual_count;
		long item_index;
		for (item_index = 0; item_index < m_list_item_count && !rebuild_list; item_index++)
		{
			datum_index = m_list_items[item_index].get_data_index();
			if (datum_index == NONE)
			{
				break;
			}
			if (datum_try_and_get(m_list_data, datum_index) == NULL)
			{
				rebuild_list = true;
			}
		}

		if (rebuild_list)
		{
			for (item_index = 0; item_index < m_list_item_count; item_index++)
			{
				m_list_items[item_index].set_data_index(NONE);
			}
			datum_index = data_next_index(m_list_data, NONE);
			for (item_index = 0; item_index < m_list_item_count && datum_index != NONE; item_index++)
			{
				m_list_items[item_index].set_data_index(datum_index);
				datum_index = data_next_index(m_list_data, datum_index);
			}
			restore_focused_list_item_by_datum_index(focused_index);
		}
	}
}

void c_network_squad_list::create_new_squad()
{
	if (user_interface_create_new_squad(false, g_squad_browser_desired_multiplayer_mode == _desired_multiplayer_mode_custom))
	{
		user_interface_set_desired_multiplayer_mode(g_squad_browser_desired_multiplayer_mode);
	}
}

void c_network_squad_list::try_to_join_network_squad(s_event_record * const &event_record, long const &datum_index)
{
#ifdef DEBUG
	c_screen_widget *screen = get_parent_screen();
	match_assert(THIS_FILE, 1464, screen!=NULL);
	match_assert(THIS_FILE, 1465, screen->get_id()==_screen_network_squad_browser || screen->get_id()==_screen_live_game_browser);
#endif
	if (m_list_data != NULL && datum_index != NONE)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
		if (item->is_create_new_game)
		{
			create_new_squad();
		}
		else if (m_xbox_live)
		{
			show_game_details(item->advertised_squad_index, event_record->controller, false);
		}
		else
		{
			user_interface_try_to_join_available_squad(item->advertised_squad_index, event_record->controller);
		}
	}
}
