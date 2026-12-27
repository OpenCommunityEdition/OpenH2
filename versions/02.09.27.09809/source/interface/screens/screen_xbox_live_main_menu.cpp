/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "input/controllers.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_playlist_listing.h"
#include "interface/screens/screen_xbox_live_main_menu.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_message_of_the_day.h"
#include "saved_games/playlist.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_xbox_live_main_menu.cpp"

enum
{
	_xbox_live_main_menu_message_of_the_day_text = 5
};

/* ---------- prototypes */

static bool confirm_enter_downloader_callback(e_controller_index controller_index);

/* ---------- code */

c_xbox_live_main_menu_list::c_xbox_live_main_menu_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_xbox_live_main_menu_list::item_selected)
{
#ifdef TAG_BUILD
	m_list_data = user_interface_data_new_tracked("xbox live menu list", k_number_of_xbox_live_main_menu_items, sizeof(s_list_item_datum), THIS_FILE, 44);
	match_assert(THIS_FILE, 45, m_list_data!=NULL);
#else
	m_list_data = user_interface_data_new_tracked(
		"xbox live menu list",
		k_number_of_xbox_live_main_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		45);
	match_assert(THIS_FILE, 46, m_list_data!=NULL);
#endif
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_xbox_live_main_menu_list::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	switch (event->event_value)
	{
	case _automation_mode_system_link_auto:
	case _automation_mode_system_link_auto_host:
	case _automation_mode_system_link_auto_join:
	case _automation_mode_system_link_manual:
		console_printf("unhandled system-link automation type");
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

	return handled;
}

bool c_xbox_live_main_menu_list::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 103, event!=NULL);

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

bool c_xbox_live_main_menu_list::handle_automation_mode_xbox_live_auto(s_event_record *event)
{
	bool handled = true;
	long item_index = _xbox_live_main_menu_item_quickmatch;
	item_selected(event, item_index);
	return handled;
}

bool c_xbox_live_main_menu_list::handle_automation_mode_xbox_live_auto_host(s_event_record *event)
{
	bool handled = true;
	long item_index = _xbox_live_main_menu_item_quickmatch;
	item_selected(event, item_index);
	return handled;
}

bool c_xbox_live_main_menu_list::handle_automation_mode_xbox_live_auto_join(s_event_record *event)
{
	bool handled = true;
	long item_index = _xbox_live_main_menu_item_quickmatch;
	item_selected(event, item_index);
	return handled;
}

bool c_xbox_live_main_menu_list::handle_automation_mode_xbox_live_manual(s_event_record *event)
{
	bool handled = true;
	long item_index = _xbox_live_main_menu_item_arrange_game;
	item_selected(event, item_index);
	return handled;
}

bool c_xbox_live_main_menu_list::handle_automation_mode_matchmaking(s_event_record *event)
{
	bool handled = true;
	long item_index = _xbox_live_main_menu_item_optimatch;
	item_selected(event, item_index);
	return handled;
}

void c_xbox_live_main_menu_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 176, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		c_text_widget *text = item->try_and_get_nth_text_widget(0);
		if (text != NULL)
		{
			long item_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
			string_id text_id = _string_id_empty_string;

			switch (item_index)
			{
			case _xbox_live_main_menu_item_quickmatch:
				text_id = _string_id_quickmatch;
				break;
			case _xbox_live_main_menu_item_optimatch:
				text_id = _string_id_optimatch;
				break;
			case _xbox_live_main_menu_item_arrange_game:
				text_id = _string_id_custom_game;
				break;
			case _xbox_live_main_menu_item_download_content:
				text_id = _string_id_content_download;
				break;
			default:
				text_id = _string_id_empty_string;
				break;
			}

			text->set_string_from_string_id(text_id);
		}
	}
}

void c_xbox_live_main_menu_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		if (index != _xbox_live_main_menu_item_download_content)
		{
			global_preferences_set_last_xbox_live_main_menu_item((e_xbox_live_main_menu_item)index);
		}

		switch (index)
		{
		case _xbox_live_main_menu_item_quickmatch:
			if (multiplayer_game_hopper_file_ready())
			{
				e_network_game_hopper hopper = user_interface_get_player_last_used_hopper(event->controller);
				s_game_variant_playlist playlist;

				if (multiplayer_game_hopper_load_from_disk(hopper, &playlist))
				{
					if (user_interface_create_new_squad(true, true))
					{
						user_interface_reset_game_settings();
						user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_matchmaking);
						user_interface_squad_set_start_mode(_network_game_start_mode_matchmaking);
						user_interface_set_playlist_to_live_hopper(&playlist, hopper);
						user_interface_squad_set_hopper(hopper);
						c_screen_multiplayer_pregame_lobby::next_game_is_quickmatch();
					}
					else
					{
						error(_error_silent, "failed to create a squad, so we cannot enter matchmaking");
					}
				}
				else
				{
					error(_error_silent, "failed to load hopper from disk");
				}
			}
			else if (multiplayer_game_hopper_file_downloading(NULL))
			{
				error(_error_silent, "multiplayer_game_hopper_file still downloading...");
			}
			else
			{
				error(_error_silent, "multiplayer_game_hopper_file not found");
			}
			break;
		case _xbox_live_main_menu_item_optimatch:
			if (multiplayer_game_hopper_file_ready())
			{
				load_console_screen(FLAG(event->controller), c_screen_playlist_listing::load_for_online_play);
			}
			else if (multiplayer_game_hopper_file_downloading(NULL))
			{
				error(_error_silent, "multiplayer_game_hopper_file still downloading...");
			}
			else
			{
				error(_error_silent, "multiplayer_game_hopper_file not found");
			}
			break;
		case _xbox_live_main_menu_item_arrange_game:
			if (user_interface_create_new_squad(true, true))
			{
				user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_custom);
			}
			else
			{
				error(_error_silent, "failed to create a squad, so we cannot enter matchmaking");
			}
			break;
		case _xbox_live_main_menu_item_download_content:
			display_error_dialog_ok_cancel(
				_user_interface_channel_game_error,
				_ui_error_confirm_enter_downloader,
				_console_window,
				FLAG(event->controller),
				confirm_enter_downloader_callback,
				NULL,
				NULL);
			break;
		}
	}
}

static bool confirm_enter_downloader_callback(e_controller_index controller_index)
{
#ifndef TAG_BUILD
	xbox_content_download_launch();
#endif
	return true;
}

c_screen_widget *c_screen_xbox_live_main_menu::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_xbox_live_main_menu *screen = UI_NEW(THIS_FILE, 340)
		c_screen_xbox_live_main_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
	}
	return screen;
}

c_screen_xbox_live_main_menu::c_screen_xbox_live_main_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_xbox_live_main_menu, channel, window_index, controller_mask, &m_list),
	m_message_of_the_day_loaded(false),
	m_message_of_the_day(),
	m_list(controller_mask)
{
}

void c_screen_xbox_live_main_menu::post_initialize()
{
	user_interface_clear_playlist();
	set_driving_controllers_recursive(user_interface_controller_get_signed_in_controllers_mask());
	c_screen_widget::post_initialize();

	e_xbox_live_main_menu_item last_item = global_preferences_get_last_xbox_live_main_menu_item();
	if (last_item >= 0 && last_item < k_number_of_xbox_live_main_menu_items)
	{
		m_list.restore_focused_list_item_by_absolute_index((short)last_item);
	}
}

bool c_screen_xbox_live_main_menu::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 390, event!=NULL);

	if (user_interface_controller_is_player_profile_valid(event->controller))
	{
		switch (event->type)
		{
		case _event_type_button_press:
			switch (event->component)
			{
			case _controller_component_button_b:
			case _controller_component_button_back:
				if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_4way_signin))
				{
					c_screen_widget_setup_parameters setup_parameters;
					setup_parameters.initialize_with_flags(
						FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
						user_interface_controller_get_signed_in_controllers_mask(),
						_user_interface_channel_gameshell_screen,
						_console_window,
						c_screen_4way_signin::load_for_xbox_live);
					setup_parameters.load();
				}
				handled = true;
				break;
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

void c_screen_xbox_live_main_menu::update()
{
	c_text_widget *motd_text = try_and_get_nth_text_widget(_xbox_live_main_menu_message_of_the_day_text);

	if (!m_message_of_the_day_loaded)
	{
		s_single_message_of_the_day motd;
		m_message_of_the_day.clear();

		if (message_of_the_day_ready())
		{
			if (load_motd_from_disk(&motd))
			{
				m_message_of_the_day.set(motd);
			}
			m_message_of_the_day_loaded = true;
		}
	}

	if (motd_text != NULL)
	{
		motd_text->set_string(m_message_of_the_day.get_string());
	}

	c_user_interface_widget::update();
}
