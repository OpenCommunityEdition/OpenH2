/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_options.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/locator/network_locator_service.h"
#include "networking/locator/network_locator_stats.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_bungie_news.cpp"

enum e_bungie_news_item
{
	_bungie_news_item_quickmatch = 0,
	_bungie_news_item_optimatch,
	_bungie_news_item_find_games,
	_bungie_news_item_custom_game,
	k_number_of_bungie_news_items
};

enum
{
	/* no option of the command line sets it; the name is ours */
	_shell_command_line_flag_live_disabled = 17
};

/* ---------- public code */

c_bungie_news_list::c_bungie_news_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_bungie_news_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("bungie news list", k_number_of_bungie_news_items, sizeof(s_list_item_datum), THIS_FILE, 35);
	match_assert(THIS_FILE, 36, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	achievement_manager::get()->start_level_chosen(false);
}

void c_bungie_news_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 58, item!=NULL);

	c_text_widget *text = item->try_and_get_nth_text_widget(0);
	if (text != NULL)
	{
		long datum_index = item->get_data_index();
		short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		switch (index)
		{
		case _bungie_news_item_quickmatch:
			text->set_string_from_string_id(_string_id_quickmatch);
			break;
		case _bungie_news_item_optimatch:
			text->set_string_from_string_id(_string_id_optimatch);
			break;
		case _bungie_news_item_find_games:
			text->set_string_from_string_id(_string_id_find_games);
			break;
		case _bungie_news_item_custom_game:
			text->set_string_from_string_id(_string_id_custom_game);
			break;
		}
	}
}

void c_bungie_news_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (!locater_service_successful())
	{
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_locater_service_failed, _console_window, NONE, NULL, NULL);
	}
	else if (datum_try_and_get(m_list_data, datum_index) != NULL)
	{
		short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters setup_parameters;

		switch (index)
		{
		case _bungie_news_item_quickmatch:
			if (!shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_live_disabled) &&
				user_interface_guide_get()->has_multiplayer_privilege())
			{
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					c_screen_matchmaking_progress::load);
				setup_parameters.load();
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					_ui_error_confirm_upsell_gold,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
			break;
		case _bungie_news_item_optimatch:
			if (!shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_live_disabled) &&
				user_interface_guide_get()->has_multiplayer_privilege())
			{
				setup_parameters.initialize_full(
					FLAG(_screen_widget_setup_clear_history_bit),
					FLAG(event->controller),
					_user_interface_channel_online_menu,
					_console_window,
					NULL,
					c_screen_search_options::load);
				setup_parameters.load();
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					_ui_error_confirm_upsell_gold,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
			break;
		case _bungie_news_item_find_games:
			setup_parameters.initialize_full(
				FLAG(_screen_widget_setup_clear_history_bit),
				FLAG(event->controller),
				_user_interface_channel_online_menu,
				_console_window,
				NULL,
				c_screen_network_squad_browser::load_for_xbox_live);
			setup_parameters.load();
			break;
		case _bungie_news_item_custom_game:
			if (!shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_live_disabled) &&
				user_interface_guide_get()->has_multiplayer_privilege())
			{
				if (user_interface_create_new_squad(true, true))
				{
					user_interface_set_desired_multiplayer_mode((e_desired_multiplayer_mode)2);
				}
				else
				{
					error(_error_silent, "Could not create new live squad");
				}
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					_ui_error_confirm_upsell_gold,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 210);
			break;
		}
	}
}

void c_screen_bungie_news::initialize(c_screen_widget_setup_parameters *parameters)
{
	m_statistics.initialize();
	c_screen_with_menu::initialize(parameters);
}

void c_screen_bungie_news::post_initialize()
{
	c_screen_widget::post_initialize();

	if (!user_interface_guide_get()->has_multiplayer_privilege())
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_no_multiplayer_achievements_for_silver,
			_console_window,
			NONE,
			NULL,
			NULL);
	}
}

void c_screen_bungie_news::dispose()
{
	m_statistics.dispose();
	c_screen_with_menu::dispose();
}

void c_screen_bungie_news::update_statistics()
{
	if (!m_statistics.query_pending())
	{
		unsigned long current_time = system_milliseconds();
		if (current_time >= m_last_statistics_time + k_bungie_news_statistics_period_milliseconds)
		{
			m_statistics.start();
			m_last_statistics_time = current_time;
		}
	}

	s_network_locator_stats statistics = { 0 };
	m_statistics.get_results(&statistics);

	if (statistics.total_games == NONE)
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(6);
		match_assert(THIS_FILE, 286, text_block);
		text_block->set_string_from_string_id(_string_id_live_total_games);
		text_block->append_string_from_string_id(_string_id_stats_not_available);
	}
	else
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(6);
		match_assert(THIS_FILE, 294, text_block);
		text_block->set_string_from_string_id(_string_id_live_total_games);
		text_block->append_string_from_long(statistics.total_games);
	}

	if (statistics.public_server_games == NONE)
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(7);
		match_assert(THIS_FILE, 304, text_block);
		text_block->set_string_from_string_id(_string_id_live_open_games);
		text_block->append_string_from_string_id(_string_id_stats_not_available);
	}
	else
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(7);
		match_assert(THIS_FILE, 312, text_block);
		text_block->set_string_from_string_id(_string_id_live_open_games);
		text_block->append_string_from_long(statistics.public_server_games);
	}

	if (statistics.gold_only_server_games == NONE)
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(8);
		match_assert(THIS_FILE, 322, text_block);
		text_block->set_string_from_string_id(_string_id_live_total_gold_games);
		text_block->append_string_from_string_id(_string_id_stats_not_available);
	}
	else
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(8);
		match_assert(THIS_FILE, 330, text_block);
		text_block->set_string_from_string_id(_string_id_live_total_gold_games);
		text_block->append_string_from_long(statistics.gold_only_server_games);
	}

	if (statistics.peer_hosted_games == NONE)
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(9);
		match_assert(THIS_FILE, 340, text_block);
		text_block->set_string_from_string_id(_string_id_live_peer_games);
		text_block->append_string_from_string_id(_string_id_stats_not_available);
	}
	else
	{
		c_text_widget *text_block = try_and_get_nth_text_widget(9);
		match_assert(THIS_FILE, 348, text_block);
		text_block->set_string_from_string_id(_string_id_live_peer_games);
		text_block->append_string_from_long(statistics.peer_hosted_games);
	}
}

bool c_screen_bungie_news::handle_event(s_event_record *event)
{
	match_assert(THIS_FILE, 359, event!=NULL);

	if (user_interface_controller_is_player_profile_valid(event->controller) && event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			user_interface_set_bungie_news_active(false);
			if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu))
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize_with_flags(
					FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
					user_interface_controller_get_signed_in_controllers_mask(),
					_user_interface_channel_gameshell_screen,
					_console_window,
					c_screen_main_menu::load);
				setup_parameters.load();
			}
			return true;
		}
	}

	return c_screen_widget::handle_event(event);
}

void c_screen_bungie_news::update()
{
	update_statistics();

	c_user_interface_guide *guide = user_interface_guide_get();
	s_xsession_info const *session = (s_xsession_info const *)guide->get_invite_session();
	bool from_game = guide->get_invited_from_game();
	if (session != NULL && !user_interface_squad_is_leader())
	{
		user_interface_join_online_friend_squad(session, _controller0, from_game);
		guide->clear_invite();
	}

	c_screen_with_menu::update();
}
