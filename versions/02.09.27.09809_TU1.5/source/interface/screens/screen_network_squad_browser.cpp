/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/campaign.h"
#include "input/controllers.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/logic/network_logic.h"
#include "networking/network_game_definitions.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_network_squad_browser.cpp"

enum
{
	k_maximum_system_link_squads = 32,
	k_maximum_xbox_live_squads = 32,
	k_maximum_players_per_squad = 16,
	k_automation_search_timeout_milliseconds = 60000
};

/* ---------- types */

struct s_network_squad_list_item : s_datum_header
{
	long advertised_squad_index;
	bool is_create_new_game;
};

/* ---------- globals */

static long g_currently_selected_advertised_squad_index = NONE;

/* ---------- public code */

long get_currently_selected_advertised_squad_index(void)
{
	return g_currently_selected_advertised_squad_index;
}

c_network_squad_list::c_network_squad_list(short controller_mask, bool xbox_live) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_automation_search_start_time(0),
	m_item_selected_slot(this, &c_network_squad_list::try_to_join_network_squad),
	m_active(false),
	m_xbox_live(xbox_live)
{
	long maximum_count = m_xbox_live ? k_maximum_xbox_live_squads : k_maximum_system_link_squads;
	g_currently_selected_advertised_squad_index = NONE;
	m_list_data = user_interface_data_new_tracked(
		"network squad list",
		maximum_count + 1,
		sizeof(s_network_squad_list_item),
		THIS_FILE,
		0x42);
	match_assert(THIS_FILE, 67, m_list_data!=NULL);
	data_make_valid(m_list_data);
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
	match_assert(THIS_FILE, 143, event!=NULL);
	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}
	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}
	return handled;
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

void c_network_squad_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 432, item!=NULL);
	c_text_widget *name_widget = item->try_and_get_nth_text_widget(0);
	c_text_widget *status_widget = item->try_and_get_nth_text_widget(1);
	long data_index = item->get_data_index();
	if (data_index != NONE)
	{
		s_network_squad_list_item *list_item = DATUM_GET(m_list_data, data_index, s_network_squad_list_item);
		if (name_widget != NULL)
		{
			if (list_item->is_create_new_game)
			{
				name_widget->set_string_from_string_id(_string_id_create_new_game);
			}
			else
			{
				wchar_t const *name = L"";
				if (list_item->advertised_squad_index != NONE &&
					user_interface_available_squad_exists(list_item->advertised_squad_index))
				{
					s_network_squad_status_data const *status = user_interface_available_squad_get_status(list_item->advertised_squad_index);
					if (status != NULL)
					{
						name = status->session_name;
					}
				}
				name_widget->set_string(name);
			}
		}
		if (status_widget != NULL)
		{
			status_widget->set_string(L"");
			if (!list_item->is_create_new_game &&
				list_item->advertised_squad_index != NONE &&
				user_interface_available_squad_exists(list_item->advertised_squad_index))
			{
				s_network_squad_status_data const *status = user_interface_available_squad_get_status(list_item->advertised_squad_index);
				if (status != NULL)
				{
					string_id lobby_status_string = _string_id_empty_string;
					bool squad_open = (status->session_privacy_mode == _network_game_privacy_open);
					bool squad_invite_only = (status->session_privacy_mode == _network_game_privacy_invitation_only);
					bool squad_is_closed = (status->session_privacy_mode == _network_game_privacy_closed);
					switch (status->life_cycle_state)
					{
					case _life_cycle_state_none:
						if (squad_open)
						{
							lobby_status_string = _string_id_none_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_none_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_none_closed;
						}
						break;
					case _life_cycle_state_pre_game:
						if (squad_open)
						{
							lobby_status_string = _string_id_idle_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_idle_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_idle_closed;
						}
						break;
					case _life_cycle_state_matchmaking:
						if (squad_open)
						{
							lobby_status_string = _string_id_matchmaking_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_matchmaking_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_matchmaking_closed;
						}
						break;
					case _life_cycle_state_start_game:
					case _life_cycle_state_start_match:
						if (squad_open)
						{
							lobby_status_string = _string_id_pregame_ready_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_pregame_ready_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_pregame_ready_closed;
						}
						break;
					case _life_cycle_state_in_game:
					case _life_cycle_state_in_match:
						if (squad_open)
						{
							lobby_status_string = _string_id_ingame_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_ingame_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_ingame_closed;
						}
						break;
					case _life_cycle_state_post_game:
					case _life_cycle_state_post_match:
						if (squad_open)
						{
							lobby_status_string = _string_id_postgame_open;
						}
						else if (squad_invite_only)
						{
							lobby_status_string = _string_id_postgame_invite;
						}
						else if (squad_is_closed)
						{
							lobby_status_string = _string_id_postgame_closed;
						}
						break;
					}
					status_widget->set_string_from_string_id(lobby_status_string);
				}
			}
		}
	}
}

void c_network_squad_list::update(void)
{
	update_list_contents();
	long focused_index = get_focused_item_index();
	if (focused_index != NONE && m_list_data != NULL)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, focused_index, s_network_squad_list_item);
		g_currently_selected_advertised_squad_index = item->advertised_squad_index;
	}
	c_list_widget::update();
}

void c_network_squad_list::update_list_contents(void)
{
	if (m_list_data != NULL)
	{
		user_interface_available_squads_set_active(m_active);
		if (m_active)
		{
			s_transport_secure_address local_secure_address;
			bool have_local_address = transport_secure_address_get(&local_secure_address, NULL);
			long focused_index = get_focused_item_index();
			if (focused_index == NONE)
			{
				focused_index = data_next_index(m_list_data, NONE);
			}
			long previous_count = m_list_data->actual_count;
			data_delete_all(m_list_data);
			long datum_index = datum_new(m_list_data);
			s_network_squad_list_item *item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
			item_data->is_create_new_game = true;
			item_data->advertised_squad_index = NONE;

			long squad_idx;
			for (squad_idx = user_interface_available_squads_iterate(NONE);
				squad_idx != NONE;
				squad_idx = user_interface_available_squads_iterate(squad_idx))
			{
				bool is_self_hosted = false;
				s_network_squad_status_data const *session_status;
				s_available_session *available_squad_session;
				if (user_interface_available_squad_exists(squad_idx))
				{
					session_status = user_interface_available_squad_get_status(squad_idx);
					available_squad_session = user_interface_available_squad_get(squad_idx);
				}
				else
				{
					session_status = NULL;
					available_squad_session = NULL;
				}
				if (have_local_address && session_status != NULL)
				{
					is_self_hosted = transport_secure_address_compare(&session_status->host_address, &local_secure_address);
				}
				bool connection_established = (available_squad_session != NULL && available_squad_session->connect_established);
				if (connection_established && !is_self_hosted)
				{
					datum_index = datum_new(m_list_data);
					if (datum_index != NONE)
					{
						item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
						item_data->is_create_new_game = false;
						item_data->advertised_squad_index = squad_idx;
					}
					else
					{
						break;
					}
				}
			}

			bool rebuild_list = (m_list_items[0].get_data_index() == NONE || previous_count != m_list_data->actual_count);
			unsigned long item_index;
			for (item_index = 0; item_index < k_network_squad_list_item_count && !rebuild_list; item_index++)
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
				for (item_index = 0; item_index < k_network_squad_list_item_count; item_index++)
				{
					m_list_items[item_index].set_data_index(NONE);
				}
				datum_index = data_next_index(m_list_data, NONE);
				for (item_index = 0; item_index < k_network_squad_list_item_count && datum_index != NONE; item_index++)
				{
					m_list_items[item_index].set_data_index(datum_index);
					datum_index = data_next_index(m_list_data, datum_index);
				}
				restore_focused_list_item_by_datum_index(focused_index);
			}
		}
	}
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

void c_network_squad_list::try_to_join_network_squad(s_event_record * const &event_record, long const &datum_index)
{
#ifdef DEBUG
	c_screen_widget *screen = get_parent_screen();
	match_assert(THIS_FILE, 716, screen!=NULL);
	match_assert(THIS_FILE, 717, screen->get_id()==_screen_network_squad_browser);
#endif
	if (m_list_data != NULL && datum_index != NONE)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
		if (item->is_create_new_game)
		{
			bool offline = false;
			if (user_interface_create_new_squad(offline, m_xbox_live))
			{
				user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_custom);
			}
		}
		else
		{
			bool can_join = false;
			if (item->advertised_squad_index != NONE &&
				user_interface_available_squad_exists(item->advertised_squad_index))
			{
				s_network_squad_status_data const *status = user_interface_available_squad_get_status(item->advertised_squad_index);
				if (status != NULL)
				{
					if (status->player_count < k_maximum_players_per_squad)
					{
						can_join = true;
					}
					else
					{
						display_error_dialog_ok(
							_user_interface_channel_game_error,
							_ui_error_join_game_full,
							_console_window,
							user_interface_controller_get_signed_in_controllers_mask(),
							NULL,
							NULL);
					}
				}
			}
			if (can_join)
			{
				user_interface_join_available_squad(item->advertised_squad_index, event_record->controller);
			}
			else
			{
				user_interface_play_sound(_user_interface_sound_effect_error);
			}
		}
	}
}

void c_network_squad_list::set_active(bool active)
{
	m_active = active;
}

c_screen_widget *c_screen_network_squad_browser::load_for_system_link(c_screen_widget_setup_parameters *parameters)
{
	c_screen_network_squad_browser *screen = UI_NEW(THIS_FILE, 793)
		c_screen_network_squad_browser(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, false);
	match_assert(THIS_FILE, 794, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_network_squad_browser::load_for_xbox_live(c_screen_widget_setup_parameters *parameters)
{
	c_screen_network_squad_browser *screen = UI_NEW(THIS_FILE, 806)
		c_screen_network_squad_browser(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, true);
	match_assert(THIS_FILE, 807, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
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
	c_screen_with_menu(_screen_network_squad_browser, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask, xbox_live),
	m_xbox_live(xbox_live),
	m_available_squads_initialized(false),
	m_unknown93E(false)
{
}

void c_screen_network_squad_browser::post_initialize(void)
{
	if (!m_available_squads_initialized)
	{
		user_interface_available_squads_initialize(m_xbox_live);
		m_available_squads_initialized = true;
	}
	m_list.set_active(true);
	set_driving_controllers_recursive(user_interface_controller_get_signed_in_controllers_mask());
	s_data_array *multiplayer_maps = levels_get_multiplayer_map_handles();
	c_data_iterator<s_level_handle_datum const> iterator;
	iterator.begin(multiplayer_maps);
	while (iterator.next())
	{
		s_level_handle_datum const *datum = iterator.get_datum();
		s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(datum->map_id);
		if (level_definition != NULL && level_definition->bitmap.index != NONE)
		{
			user_interface_precache_bitmaps_from_tag(level_definition->bitmap.index);
		}
	}
	c_screen_widget::post_initialize();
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

void c_screen_network_squad_browser::update(void)
{
	s_network_squad_status_data const *game_data = m_list.get_target_network_game();
	bool is_multiplayer = (game_data != NULL && game_data->game_engine_type != _game_engine_type_none);
	if (game_data != NULL)
	{
		c_player_widget_representation representations[k_maximum_players_per_squad];
		match_assert(THIS_FILE, 902, game_data->player_count<=NUMBEROF(representations));
		for (long i = 0; i < game_data->player_count; i++)
		{
			representations[i].set_player_name(game_data->player_names[i]);
			if (is_multiplayer)
			{
				representations[i].set_player_appearance(&game_data->player_appearances[i]);
				if (game_data->game_has_teams)
				{
					representations[i].set_team_index(game_data->player_teams[i]);
				}
			}
		}
		update_player_widgets(representations, game_data->player_count);
	}
	else
	{
		update_player_widgets(NULL, 0);
	}

	c_text_widget *text_label = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 2, false);
	c_bitmap_widget *sprite_widget = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 4, false);
	if (text_label != NULL)
	{
		string_id game_type_string = _string_id_empty_string;
		if (game_data != NULL)
		{
			if (is_multiplayer)
			{
				switch (game_data->game_engine_type)
				{
				case _game_engine_type_ctf:
					game_type_string = _string_id_capture_the_flag;
					break;
				case _game_engine_type_assault:
					game_type_string = _string_id_assault;
					break;
				case _game_engine_type_slayer:
					game_type_string = _string_id_slayer;
					break;
				case _game_engine_type_oddball:
					game_type_string = _string_id_oddball;
					break;
				case _game_engine_type_king:
					game_type_string = _string_id_koth;
					break;
				case _game_engine_type_juggernaut:
					game_type_string = _string_id_juggernaut;
					break;
				case _game_engine_type_territories:
					game_type_string = _string_id_territories;
					break;
				default:
					game_type_string = _string_id_unknown;
					break;
				}
			}
			else
			{
				game_type_string = _string_id_coop;
			}
		}
		else
		{
			game_type_string = m_list.server_list_empty() ? _string_id_no_games : _string_id_unknown;
		}
		text_label->set_string_from_string_id(game_type_string);
	}

	if (sprite_widget != NULL)
	{
		short sprite_frame = _gametype_sprite_unknown;
		if (game_data != NULL)
		{
			if (is_multiplayer)
			{
				switch (game_data->game_engine_type)
				{
				case _game_engine_type_ctf:
					sprite_frame = _gametype_sprite_ctf;
					break;
				case _game_engine_type_assault:
					sprite_frame = _gametype_sprite_assault;
					break;
				case _game_engine_type_slayer:
					sprite_frame = _gametype_sprite_slayer;
					break;
				case _game_engine_type_oddball:
					sprite_frame = _gametype_sprite_oddball;
					break;
				case _game_engine_type_king:
					sprite_frame = _gametype_sprite_king;
					break;
				case _game_engine_type_juggernaut:
					sprite_frame = _gametype_sprite_juggernaut;
					break;
				case _game_engine_type_territories:
					sprite_frame = _gametype_sprite_territories;
					break;
				}
			}
			else
			{
				switch (game_data->campaign_difficulty_level)
				{
				case _campaign_difficulty_level_easy:
					sprite_frame = 0;
					break;
				case _campaign_difficulty_level_normal:
					sprite_frame = 1;
					break;
				case _campaign_difficulty_level_hard:
					sprite_frame = 2;
					break;
				case _campaign_difficulty_level_impossible:
					sprite_frame = 3;
					break;
				}
			}
		}
		else
		{
			sprite_frame = _gametype_sprite_unknown;
		}
		sprite_widget->set_current_sprite_frame(sprite_frame);
	}

	text_label = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 3, false);
	sprite_widget = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 1, false);
	if (text_label != NULL)
	{
		if (game_data != NULL)
		{
			if (is_multiplayer)
			{
				s_multiplayer_ui_level_definition const *definition = levels_get_multiplayer_ui_level(game_data->map_id);
				if (definition != NULL)
				{
					text_label->set_string(multiplayer_ui_level_definition_get_name(definition));
				}
				else
				{
					text_label->set_string_from_string_id(_string_id_unknown);
				}
			}
			else
			{
				s_campaign_ui_level_definition const *definition = levels_get_ui_campaign_map(game_data->campaign_id, game_data->map_id);
				if (definition != NULL)
				{
					text_label->set_string(campaign_ui_level_definition_get_name(definition));
				}
				else
				{
					text_label->set_string_from_string_id(_string_id_unknown);
				}
			}
		}
		else
		{
			text_label->set_string_from_string_id(_string_id_unknown);
		}
	}

	if (sprite_widget != NULL)
	{
		sprite_widget->set_bitmap(NULL);
		if (game_data != NULL)
		{
			if (game_data->game_engine_type != _game_engine_type_none)
			{
				s_multiplayer_ui_level_definition const *definition = levels_get_multiplayer_ui_level(game_data->map_id);
				if (definition != NULL)
				{
					bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(definition->bitmap.index, 0);
					sprite_widget->set_bitmap(bitmap);
				}
			}
			else
			{
				s_campaign_ui_level_definition const *definition = levels_get_ui_campaign_map(game_data->campaign_id, game_data->map_id);
				if (definition != NULL)
				{
					bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(definition->bitmap.index, 0);
					sprite_widget->set_bitmap(bitmap);
				}
			}
		}
	}

	for (unsigned long i = 0; i < k_maximum_players_per_squad; i++)
	{
		text_label = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, (short)(i + 4), false);
		sprite_widget = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, (short)(i + 5), false);
		if (text_label != NULL)
		{
			if (game_data != NULL)
			{
				if ((long)i < game_data->player_count)
				{
					text_label->set_visible(true);
					text_label->set_string(game_data->player_names[i]);
				}
				else
				{
					text_label->set_visible(false);
				}
			}
			else
			{
				text_label->set_visible(false);
			}
		}
		if (sprite_widget != NULL)
		{
			if (game_data != NULL)
			{
				if ((long)i < game_data->player_count)
				{
					sprite_widget->set_visible(true);
				}
				else
				{
					sprite_widget->set_visible(false);
				}
			}
			else
			{
				sprite_widget->set_visible(false);
			}
		}
	}

	{
		bool list_active = true;
		if (get_current_animation_transitioning_out())
		{
			list_active = false;
		}
		else if (user_interface_squad_exists() || user_interface_join_squad_active())
		{
			list_active = false;
		}
		m_list.set_active(list_active);
	}
	c_user_interface_widget::update();
}

bool c_screen_network_squad_browser::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			{
				e_user_interface_channel channel = get_channel();
				e_window_index window = get_render_window();
				if (!user_interface_go_back_to_screen(channel, window, _screen_4way_signin))
				{
					c_screen_widget_setup_parameters parameters;
					parameters.initialize_with_flags(
						FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
						FLAG(event->controller),
						channel,
						window,
						&c_screen_4way_signin::load_for_system_link);
					parameters.load();
				}
				handled = true;
			}
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}
