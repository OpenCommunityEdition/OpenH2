/*
SCREEN_MAIN_MENU.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "cache/cache_files_windows.h"
#include "cache/tnp_cache_engine.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "main/licensing.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/transport/transport.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_main_menu.cpp"

enum
{
	/* bits of the command line that no option sets, asked for here; the names are ours */
	_main_menu_flag_live_without_signin = 6,
	_main_menu_flag_press_a = 19,
	_main_menu_flag_join_first_game = 20,

	_main_menu_install_progress_text = 1,
	_main_menu_install_bitmap = 14
};

/* ---------- prototypes */

extern "C" unsigned long __stdcall XShowGuideUI(unsigned long user_index); /* xlive.dll, ordinal 5215 */

static bool sign_out_confirmed(e_controller_index controller);
static bool install_message_closed(e_controller_index controller);
static bool browse_system_link_games(e_controller_index controller);

/* ---------- globals */

bool g_main_menu_show_demo_over_message;
bool g_main_menu_join_pending;
bool g_main_menu_join_via_invite;
s_xsession_info g_main_menu_join_session_info;
e_controller_index g_main_menu_join_controller_index;

static bool install_message_shown;
static bool automatic_button_press_enabled = true;

/* ---------- public code */

/* sets the value when there is a new one; the name is ours */
bool main_menu_automatic_button_press_enabled(bool const *new_value)
{
	if (new_value == NULL)
	{
		return automatic_button_press_enabled;
	}

	automatic_button_press_enabled = *new_value;
	return automatic_button_press_enabled;
}

c_main_menu_list::c_main_menu_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_main_menu_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"main menu list",
		k_number_of_main_menu_items,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		70);
	match_assert(THIS_FILE, 71, m_list_data!=NULL);

	data_make_valid(m_list_data);
	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_main_menu_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 89, item!=NULL);

	long datum_index = item->get_data_index();
	short index = static_cast<short>(DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));
	c_text_widget *text;

	/* the first text is for items that can be selected, the second one for the others */
	for (long i = 0; i < 2; i++)
	{
		text = item->try_and_get_nth_text_widget(i);
		match_assert(THIS_FILE, 99, text);
		text->set_visible(false);
	}

	bool enabled = item_is_enabled(index);
	text = item->try_and_get_nth_text_widget(enabled ? 0 : 1);
	item->set_selectable(enabled);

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
		case _main_menu_item_system_link:
			text_id = _string_id_systemlink;
			break;
		case _main_menu_item_settings:
			text_id = _string_id_settings;
			break;
		case _main_menu_item_guide:
			text_id = _string_id_guide;
			break;
		case _main_menu_item_quit:
			text_id = _string_id_quit;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}
		text->set_string_from_string_id(text_id);
		text->set_visible(true);
	}
}

void c_main_menu_list::item_selected(s_event_record * const &event, long const &datum_index)
{
	e_main_menu_item item = static_cast<e_main_menu_item>(DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));

	if (item_is_enabled(item))
	{
		if (item != _main_menu_item_quit)
		{
			global_preferences_set_last_main_menu_item(item);
		}

		if (shell_command_line_flag_is_set(static_cast<e_shell_command_line_flag>(_main_menu_flag_join_first_game)) | shell_command_line_flag_is_set(static_cast<e_shell_command_line_flag>(_main_menu_flag_press_a)))
		{
			item = _main_menu_item_system_link;
			automatic_button_press_enabled = false;
		}

		switch (item)
		{
		case _main_menu_item_campaign:
			campaign(event);
			break;
		case _main_menu_item_xbox_live:
			xbox_live(event);
			break;
		case _main_menu_item_system_link:
			system_link(event);
			break;
		case _main_menu_item_settings:
			settings(event);
			break;
		case _main_menu_item_guide:
			XShowGuideUI(0);
			break;
		case _main_menu_item_quit:
			quit(event);
			break;
		}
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
	else if (user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live)
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			FLAG(event->controller),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			c_screen_campaign_options::load);
		parameters.load();
	}
	else
	{
		display_confirmation_dialog(
			_user_interface_channel_gameshell_dialog,
			_console_window,
			FLAG(event->controller),
			confirmed_campaign_without_achievements,
			_ui_error_confirm_campaign_without_achievements);
	}
}

void c_main_menu_list::xbox_live(s_event_record * const &event)
{
	if (!licensing_get(_licsec_unknown0))
	{
		c_screen_widget_setup_parameters parameters;

		if (!user_interface_friends_get()->enumeration_active())
		{
			user_interface_friends_get()->start_enumeration();
		}

		bool signin_not_needed = shell_command_line_flag_is_set(static_cast<e_shell_command_line_flag>(_main_menu_flag_live_without_signin));

		if (user_interface_guide_get()->signin_state != _xlive_signin_state_signed_in_to_live && !signin_not_needed)
		{
			user_interface_guide_get()->show_signin(true, signed_in_to_play_xbox_live);
		}
		else
		{
			parameters.initialize(
				FLAG(event->controller),
				_user_interface_channel_gameshell_screen,
				_console_window,
				c_screen_bungie_news::load);
			parameters.load();
		}
	}
}

void c_main_menu_list::system_link(s_event_record * const &event)
{
	if (!licensing_get(_licsec_unknown0))
	{
		achievement_manager::get()->play_offline();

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
			else if (transport_is_available)
			{
				browse_system_link_games(event->controller);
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

void c_main_menu_list::quit(s_event_record * const &event)
{
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(event->controller),
		confirmed_exit_game,
		_ui_error_confirm_boot_to_dash);
}

/* the original does not optimize this one */
#pragma optimize("", off)
bool c_main_menu_list::item_is_enabled(long item)
{
	bool enabled = !item_needs_license(item);
	enabled |= !licensing_get(_licsec_unknown0);
	return enabled;
}
#pragma optimize("", on)

c_screen_widget *c_screen_main_menu::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_main_menu *screen = UI_NEW(THIS_FILE, 364) c_screen_main_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 365, screen != NULL);

	screen->set_allocated(true);
	panorama_presence_set(0);
	user_interface_advance_to_screen(screen, parameters);

	if (g_main_menu_join_pending)
	{
		user_interface_join_online_friend_squad(&g_main_menu_join_session_info, g_main_menu_join_controller_index, g_main_menu_join_via_invite);
		g_main_menu_join_pending = false;
		g_main_menu_join_via_invite = false;
	}

	install_message_shown = false;
	cache_file_map_clear_all_failures();
	main_debug_flag_set(0, false);

	return screen;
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
	if (last_item >= _main_menu_item_campaign && last_item < k_number_of_main_menu_items && last_item != _main_menu_item_quit)
	{
		m_main_menu_list.restore_focused_list_item_by_absolute_index(static_cast<short>(last_item));
	}
}

void c_screen_main_menu::update()
{
	if (!user_interface_guide_get()->is_showing())
	{
		if (g_main_menu_show_demo_over_message)
		{
			display_error_dialog_ok(
				_user_interface_channel_gameshell_dialog,
				_ui_error_demo_version_no_more_for_you,
				_console_window,
				NONE,
				NULL,
				NULL);
			g_main_menu_show_demo_over_message = false;
		}

		c_user_interface_widget::update();

		long percent_done;
		short install_frame = 1;

		if (SUCCEEDED(g_tnp_cache_engine.get_percent_done(&percent_done)) && percent_done <= 100)
		{
			c_static_wchar_string<512> format;
			wchar_t string[200];

			user_interface_global_string_get(_string_id_copy_percent_done_format_string, &format);
			usnzprintf(string, NUMBEROF(string), format.get_string(), percent_done);
			c_text_widget *text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, _main_menu_install_progress_text, false));

			if (text != NULL)
			{
				install_frame = 0;
				text->set_string(string);
			}

			if (percent_done >= 100)
			{
				text->set_string(L"");
			}
		}

		c_bitmap_widget *bitmap = static_cast<c_bitmap_widget *>(try_and_get_nth_widget_of_type(_widget_type_bitmap, _main_menu_install_bitmap, false));

		if (bitmap != NULL)
		{
			bitmap->set_current_sprite_frame(install_frame);
		}

		if (main_debug_flag_get(0) && !install_message_shown)
		{
			install_message_shown = true;
			display_error_dialog_ok(
				_user_interface_channel_gameshell_dialog,
				_ui_error_install_not_complete,
				_console_window,
				NONE,
				install_message_closed,
				NULL);
			cache_file_map_clear_all_failures();
			main_debug_flag_set(0, false);
		}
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
	match_assert(THIS_FILE, 577, event!=NULL);

	if (user_interface_controller_is_player_profile_valid(event->controller))
	{
		switch (event->type)
		{
		case _event_type_button_press:
			switch (event->component)
			{
			case _controller_component_button_b:
			case _controller_component_button_back:
				display_confirmation_dialog(
					_user_interface_channel_gameshell_dialog,
					_console_window,
					FLAG(event->controller),
					sign_out_confirmed,
					_ui_error_confirm_controller_sign_out);
				handled = true;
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

static bool install_message_closed(e_controller_index controller)
{
	install_message_shown = true;
	return true;
}

static bool sign_out_confirmed(e_controller_index controller)
{
	user_interface_controller_reset(controller);
	user_interface_enter_game_shell(_main_menu_entry_point_unused_postgame2);
	return true;
}

static bool browse_system_link_games(e_controller_index controller)
{
	if (user_interface_guide_get()->signin_state == _xlive_signin_state_not_signed_in)
	{
		user_interface_guide_get()->show_signin(false, signed_in_to_play_system_link);
	}
	else
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			FLAG(controller),
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_network_squad_browser::load_for_system_link);
		parameters.load();
	}

	return true;
}
