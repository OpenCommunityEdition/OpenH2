#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_events.h"
#include "achievements/achievement_live_interface.h"
#include "achievements/achievement_manager.h"
#include "game/game_time.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_advanced_keyboard_settings.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_keyboard_settings.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_widget_window.h"
#include "main/main.h"
#include "main/main_game.h"
#include "networking/online/online_task_xbox.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/transport/transport.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_dialog_callbacks.cpp"

/* ---------- prototypes */

/* the player that the favorites dialog asks about; the name is ours, the function stands in user_interface_controller.cpp */

bool start_solo_campaign(bool save_checkpoints);

/* ---------- public code */

/* Most names in this file are ours: the program shows only what the functions do. */

bool signed_in_to_play_system_link(e_controller_index controller_index)
{
	if (user_interface_controller_get_signed_in_controller_count() > 0 &&
		user_interface_guide_get()->signin_state != _xlive_signin_state_not_signed_in)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(
			0xFF,
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_network_squad_browser::load_for_system_link);
		parameters.load();
	}

	return true;
}

bool signed_in_to_play_xbox_live(e_controller_index controller_index)
{
	if (user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(
			0xFF,
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_bungie_news::load);
		parameters.load();
	}

	return true;
}

bool start_screen_signin_callback(e_controller_index controller_index)
{
	e_xlive_signin_state signin_state = user_interface_guide_get()->signin_state;

	if (signin_state == _xlive_signin_state_signed_in_to_live || signin_state == _xlive_signin_state_signed_in_locally)
	{
		bool sign_in_to_live = transport_available();

		user_interface_controller_sign_in(controller_index, sign_in_to_live);
	}

	return true;
}

bool start_solo_campaign(bool save_checkpoints)
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(
		NONE,
		_user_interface_channel_gameshell_screen,
		_console_window,
		c_screen_single_player_level_select::load_for_single_player);
	parameters.load();
	achievement_manager::get()->start_level_chosen(save_checkpoints);
	campaign_options_set_start_state(_campaign_start_state_started);

	return true;
}

bool confirmed_start_solo_campaign(e_controller_index controller_index)
{
	return start_solo_campaign(true);
}

bool confirmed_campaign_without_achievements(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(
		0xFF,
		_user_interface_channel_gameshell_dialog,
		_console_window,
		c_screen_campaign_options::load);
	parameters.load();

	return true;
}

bool main_menu_signin_to_join_callback(e_controller_index controller_index)
{
	user_interface_controller_sign_in(controller_index, false);

	return true;
}

bool load_hash_mismatch_continue_without_achievements(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->hash_mismatch_continue_without_achievements();
	game_state_finish_load_from_persistent_storage();

	return true;
}

bool revert_hash_mismatch_continue_without_achievements(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->hash_mismatch_continue_without_achievements();

	return true;
}

bool checkpoint_connection_dropped_continue_without_achievements(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->dropped_connection_continue_without_achievements();
	main_save_map();

	return true;
}

bool network_connection_lost_return_to_main_menu(e_controller_index controller_index)
{
	main_menu_launch();

	return true;
}

bool xbox_live_logon_failure_default_callback(e_controller_index controller_index)
{
	bool close_dialog = true;

	user_interface_controller_sign_out_all();
	main_menu_launch();

	return close_dialog;
}

/* nothing calls it */
bool favorites_upload_finished(void)
{
	return user_interface_favorites_get()->upload_pending() ? false : true;
}

/* There is no dashboard to free space in: the game ends. */

bool declined_favorite_change(e_controller_index controller_index)
{
	return true;
}

bool launch_dashboard_need_profile_space(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool allow_backout_cancel_callback(e_controller_index controller_index)
{
	return true;
}
