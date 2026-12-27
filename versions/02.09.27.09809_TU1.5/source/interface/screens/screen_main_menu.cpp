/*
SCREEN_MAIN_MENU.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online_account_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_main_menu.cpp"

/* ---------- prototypes */

static void sign_out_completed(e_controller_index controller, bool confirmed);

/* ---------- public code */

c_main_menu_list::c_main_menu_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"main menu list",
		k_number_of_main_menu_items,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		39);
	match_assert(THIS_FILE, 40, m_list_data!=NULL);

	data_make_valid(m_list_data);
	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_main_menu_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 58, item!=NULL);

	long datum_index = item->get_data_index();
	short index = static_cast<short>(DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));
	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	string_id text_id;
	if (text != NULL)
	{
		switch (index)
		{
		case _main_menu_item_campaign:
			text_id = _string_id_campaign;
			break;
		case _main_menu_item_xbox_live:
			text_id = _string_id_xbox_live;
			break;
		case _main_menu_item_splitscreen:
			text_id = _string_id_splitscreen;
			break;
		case _main_menu_item_system_link:
			text_id = _string_id_systemlink;
			break;
		case _main_menu_item_settings:
			text_id = _string_id_settings;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}
		text->set_string_from_string_id(text_id);
	}
}

void c_main_menu_list::item_selected(s_event_record * const &event, long const &datum_index)
{
	e_main_menu_item item = static_cast<e_main_menu_item>(DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));
	global_preferences_set_last_main_menu_item(item);

	switch (item)
	{
	case _main_menu_item_campaign:
		campaign(event);
		break;
	case _main_menu_item_xbox_live:
		xbox_live(event);
		break;
	case _main_menu_item_splitscreen:
		splitscreen(event);
		break;
	case _main_menu_item_system_link:
		system_link(event);
		break;
	case _main_menu_item_settings:
		settings(event);
		break;
	}
}

void c_main_menu_list::campaign(s_event_record * const &event)
{
	if (user_interface_beta_version())
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_beta_feature_disabled,
			_console_window,
			FLAG(event->controller),
			NULL,
			NULL);
	}
	else
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			FLAG(event->controller),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			c_screen_campaign_options::load);
		parameters.load();
		user_interface_launching_single_player_campaign(true);
	}
}

void c_main_menu_list::xbox_live(s_event_record * const &event)
{
	c_screen_widget_setup_parameters parameters;

	if (user_interface_controller_is_anyone_signed_into_xbox_live())
	{
		parameters.initialize(
			FLAG(event->controller),
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_4way_signin::load_for_xbox_live);
		parameters.load();
	}
	else if (transport_available())
	{
		c_screen_main_menu *parent_screen = static_cast<c_screen_main_menu *>(get_parent_screen());
		c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
		match_assert(THIS_FILE, 164, parent_screen!=NULL);

		s_player_profile profile;
		long profile_index;
		user_interface_controller_get_player_profile(event->controller, &profile, &profile_index);
		if (profile_index != NONE)
		{
			sign_in_setup->begin(event->controller);
			sign_in_setup->set_player_profile(profile_index);
			parameters.initialize(
				FLAG(event->controller),
				_user_interface_channel_gameshell_dialog,
				_console_window,
				c_screen_gamertag_select::load);
			parameters.load();
			parent_screen->set_controller_that_desires_to_play_live(event->controller);
		}
		else
		{
			error(_error_silent, "UI: Main menu: Xbox Live was selected with a controller that wasn't signed in");
			user_interface_controller_sign_out_all();
			main_menu_launch();
		}
	}
	else
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_xblive_cannot_access_service,
			_console_window,
			FLAG(event->controller),
			xbox_live_logon_failure_proceed_to_trouble_shooter,
			NULL,
			NULL);
	}
}

void c_main_menu_list::splitscreen(s_event_record * const &event)
{
	if (user_interface_beta_version())
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_beta_feature_disabled,
			_console_window,
			FLAG(event->controller),
			NULL,
			NULL);
	}
	else
	{
		c_screen_widget_setup_parameters parameters;
		if (user_interface_beta_version())
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_beta_feature_disabled,
				_console_window,
				FLAG(event->controller),
				NULL,
				NULL);
		}
		else if (online_connection_established())
		{
			display_confirmation_dialog(
				_user_interface_channel_gameshell_dialog,
				_console_window,
				FLAG(event->controller),
				confirmed_live_sign_out_to_play_splitscreen_from_main_menu,
				_ui_error_confirm_xbox_live_sign_out);
		}
		else
		{
			parameters.initialize(
				FLAG(event->controller),
				_user_interface_channel_gameshell_screen,
				_console_window,
				c_screen_4way_signin::load_for_splitscreen);
			parameters.load();
		}
	}
}

void c_main_menu_list::system_link(s_event_record * const &event)
{
	bool transport_is_available = transport_available();
	if (user_interface_beta_version())
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_beta_feature_disabled,
			_console_window,
			FLAG(event->controller),
			NULL,
			NULL);
	}
	else
	{
		c_screen_widget_setup_parameters parameters;
		if (user_interface_beta_version())
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_beta_feature_disabled,
				_console_window,
				FLAG(event->controller),
				NULL,
				NULL);
		}
		else if (online_connection_established())
		{
			display_confirmation_dialog(
				_user_interface_channel_gameshell_dialog,
				_console_window,
				FLAG(event->controller),
				confirmed_live_sign_out_to_play_system_link_from_main_menu,
				_ui_error_confirm_xbox_live_sign_out);
		}
		else if (transport_is_available)
		{
			parameters.initialize(
				FLAG(event->controller),
				_user_interface_channel_gameshell_screen,
				_console_window,
				c_screen_4way_signin::load_for_system_link);
			parameters.load();
		}
		else
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_network_link_required,
				_console_window,
				user_interface_controller_get_signed_in_controllers_mask(),
				NULL,
				NULL);
		}
	}
}

void c_main_menu_list::settings(s_event_record * const &event)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(
		FLAG(event->controller),
		_user_interface_channel_gameshell_screen,
		_console_window,
		c_screen_settings::load);
	parameters.load();
}

void c_screen_main_menu::post_initialize()
{
	bool automated = false;
	automated = user_interface_get_automation_mode() != _automation_mode_none;

	if (user_interface_get_edit_player_profile_index() != NONE)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_none);
	user_interface_set_selected_campaign_id(_campaign_id_none);
	user_interface_set_selected_campaign_map_id(_map_id_none);
	set_driving_controllers_recursive(user_interface_controller_get_signed_in_controllers_mask());
	c_screen_widget::post_initialize();

	if (!automated && user_interface_controller_get_signed_in_controller_count() != 1)
	{
		error(_error_silent, "exactly one controller is allowed in the main menu.");
		user_interface_disconnect();
		main_menu_launch();
	}

	e_main_menu_item last_item = global_preferences_get_last_main_menu_item();
	if (last_item >= _main_menu_item_campaign && last_item < k_number_of_main_menu_items)
	{
		m_main_menu_list.restore_focused_list_item_by_absolute_index(static_cast<short>(last_item));
	}

	user_interface_launching_single_player_campaign(false);
}

void c_screen_main_menu::update()
{
	c_user_interface_widget::update();

	if (m_controller_that_desires_to_play_live != k_no_controller)
	{
		bool transport_is_available = transport_available();
		if (transport_is_available)
		{
			if (user_interface_controller_is_anyone_signed_into_xbox_live())
			{
				s_event_record event;
				event.type = _event_type_button_press;
				event.controller = m_controller_that_desires_to_play_live;
				event.component = _controller_component_button_a;
				event.event_value = 0xFF;

				m_main_menu_list.xbox_live(&event);
				m_controller_that_desires_to_play_live = k_no_controller;
			}
		}
		else
		{
			m_controller_that_desires_to_play_live = k_no_controller;
		}
	}

	if (user_interface_get_bad_download_flag())
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_xblive_corrupt_download_content,
			_console_window,
			user_interface_controller_get_signed_in_controllers_mask(),
			NULL,
			NULL);
		user_interface_set_bad_download_flag(false);
	}
}

bool c_screen_main_menu::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	switch (event->event_value)
	{
	case _automation_mode_campaign_single_player:
		m_main_menu_list.campaign(event);
		handled = true;
		break;
	case _automation_mode_splitscreen_multiplayer:
		m_main_menu_list.splitscreen(event);
		handled = true;
		break;
	case _automation_mode_system_link_auto:
	case _automation_mode_system_link_auto_host:
	case _automation_mode_system_link_auto_join:
	case _automation_mode_system_link_manual:
		m_main_menu_list.system_link(event);
		handled = true;
		break;
	case _automation_mode_xbox_live_auto:
	case _automation_mode_xbox_live_auto_host:
	case _automation_mode_xbox_live_auto_join:
	case _automation_mode_xbox_live_manual:
	case _automation_mode_matchmaking:
		m_main_menu_list.xbox_live(event);
		handled = true;
		break;
	default:
		console_printf("unhandled automation type");
		break;
	}
	return handled;
}

bool c_screen_main_menu::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 477, event!=NULL);

	if (user_interface_controller_is_player_profile_valid(event->controller))
	{
		switch (event->type)
		{
		case _event_type_button_press:
			switch (event->component)
			{
			case _controller_component_button_b:
			case _controller_component_button_back:
				{
					c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
					sign_in_setup->sign_out_confirm(_ui_error_confirm_controller_sign_out, sign_out_completed);
					handled = true;
				}
				break;
			}
			break;
		case _event_type_automation:
			handled = handle_automation_event(event);
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

/* ---------- private code */

static void sign_out_completed(e_controller_index controller, bool confirmed)
{
	user_interface_enter_game_shell(_main_menu_entry_point_main_menu);
}
