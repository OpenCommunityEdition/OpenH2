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

#define THIS_FILE "..\\interface\\user_interface_dialog_callbacks.cpp"

/* ---------- prototypes */

void uh_oh_xlaunch_new_image_returned(void);
/* the player that the favorites dialog asks about; the name is ours, the function stands in user_interface_controller.cpp */

static bool checkpoint_signin_callback(e_controller_index controller_index);
static e_saved_game_dialog_result favorites_upload_update_callback(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error);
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

static bool checkpoint_signin_callback(e_controller_index controller_index)
{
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

bool confirmed_overwrite_custom_keyboard_mappings(e_controller_index controller_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 132, profile);
	profile->controller_settings.keyboard_preset = k_custom_keyboard_preset;
	input_abstraction_preferences_to_controller_settings(keyboard_settings_get_preferences(), &profile->controller_settings);
	user_interface_save_edit_player_profile_nonblocking();
	user_interface_go_back_multiple(keyboard_settings_get_channel(), keyboard_settings_get_window_index(), 2);

	return true;
}

bool declined_overwrite_custom_keyboard_mappings(e_controller_index controller_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 150, profile);
	if (profile->controller_settings.keyboard_preset != k_custom_keyboard_preset)
	{
		gamepad_input_preferences preferences;

		input_abstraction_get_default_preferences(
			&preferences,
			profile->controller_settings.joystick_preset,
			profile->controller_settings.button_preset,
			profile->controller_settings.keyboard_preset,
			false);
		input_abstraction_set_controller_preferences(controller_index, &preferences);
	}
	user_interface_go_back(keyboard_settings_get_channel(), keyboard_settings_get_window_index());

	return true;
}

bool backed_out_of_overwrite_custom_keyboard_mappings(e_controller_index controller_index)
{
	return true;
}

bool load_advanced_keyboard_settings(e_controller_index controller_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	long keyboard_preset = c_screen_keyboard_settings_menu::get_keyboard_preset();

	if (keyboard_preset == 3)
	{
		keyboard_preset = k_custom_keyboard_preset;
	}
	profile->controller_settings.keyboard_preset = (byte)keyboard_preset;

	c_screen_widget_setup_parameters parameters;
	scenario *current_scenario = global_scenario_try_and_get();
	short scenario_type = current_scenario != NULL ? (e_scenario_type)current_scenario->type : (e_scenario_type)NONE;
	e_window_index window_index;
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *);

	if (scenario_type == _scenario_type_main_menu)
	{
		window_index = _console_window;
		load_function = c_screen_advanced_keyboard_settings_menu::load;
	}
	else
	{
		window_index = c_screen_keyboard_settings_menu::get_advanced_window_index();
		load_function = c_screen_advanced_keyboard_settings_menu::load_for_in_game;
	}
	parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_screen, window_index, load_function);
	parameters.load();

	return true;
}

bool main_menu_signin_to_join_callback(e_controller_index controller_index)
{
	user_interface_controller_sign_in(controller_index, false);

	return true;
}

bool confirmed_save_and_exit_game(e_controller_index controller_index)
{
	if (user_interface_get_loaded_scenario_type() == _scenario_type_solo)
	{
		user_interface_save_progress();
	}
	main_exit_game();

	return true;
}

bool confirmed_exit_game(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool load_hash_mismatch_restart_level(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->start_level_chosen(true);
	main_reset_map();

	return true;
}

bool load_hash_mismatch_continue_without_achievements(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->hash_mismatch_continue_without_achievements();
	game_state_finish_load_from_persistent_storage();

	return true;
}

bool revert_hash_mismatch_restart_level(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->start_level_chosen(true);
	main_reset_map();

	return true;
}

bool revert_hash_mismatch_continue_without_achievements(e_controller_index controller_index)
{
	game_time_set_paused(false);
	achievement_manager::get()->hash_mismatch_continue_without_achievements();

	return true;
}

bool checkpoint_connection_dropped_retry(e_controller_index controller_index)
{
	if (!achievement_live_interface::signed_in_to_live())
	{
		user_interface_guide_get()->show_signin(true, checkpoint_signin_callback);
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_live_checkpoint_connection_dropped,
			_console_window,
			0xFF,
			checkpoint_connection_dropped_retry,
			checkpoint_connection_dropped_continue_without_achievements,
			NULL);
	}
	else
	{
		game_time_set_paused(false);
		achievement_manager::get()->start_level_chosen(true);
		main_revert_map();

		s_achievement_event event(_achievement_event_level_reverted);
		achievement_manager::get()->handle_event(&event);
	}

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

bool xbox_live_logon_failure_proceed_to_trouble_shooter(e_controller_index controller_index)
{
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_failure_update_required(e_controller_index controller_index)
{
	online_begin_title_update();
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_failure_account_requires_recovery(e_controller_index controller_index)
{
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_success_account_has_message(e_controller_index controller_index)
{
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_failure_account_requires_maintainance(e_controller_index controller_index)
{
	uh_oh_xlaunch_new_image_returned();

	return true;
}

void uh_oh_xlaunch_new_image_returned(void)
{
	match_vassert(THIS_FILE, 427, false, "XLaunchNewImage should never return.");

	user_interface_disconnect();
	main_menu_launch();
}

bool xbox_live_logon_failure_default_callback(e_controller_index controller_index)
{
	bool close_dialog = true;

	user_interface_controller_sign_out_all();
	main_menu_launch();

	return close_dialog;
}

bool xbox_live_logon_failure_save_campaign_game_callback(e_controller_index controller_index)
{
	bool close_dialog = true;

	main_save_and_exit_campaign();

	return close_dialog;
}

static e_saved_game_dialog_result favorites_upload_update_callback(
	unsigned long context_data,
	string_id *out_title,
	real *out_progress,
	e_saved_game_file_error *out_error)
{
	e_saved_game_dialog_result result = _saved_game_dialog_done;

	if (user_interface_favorites_get()->upload_pending())
	{
		result = _saved_game_dialog_notdone;
	}
	*out_title = _string_id_updating_favorites;

	return result;
}

/* nothing calls it */
bool favorites_upload_finished(void)
{
	return user_interface_favorites_get()->upload_pending() ? false : true;
}

bool confirmed_add_favorite(e_controller_index controller_index)
{
	c_panorama_favorites *favorites = user_interface_favorites_get();

	if (favorites->add_favorite(user_interface_get_changed_favorite()))
	{
		favorites->start_upload();
	}
	display_save_game_dialog(
		_console_window,
		FLAG(controller_index),
		_string_id_updating_favorites,
		favorites_upload_update_callback,
		NULL,
		0);

	return false;
}

bool confirmed_remove_favorite(e_controller_index controller_index)
{
	c_panorama_favorites *favorites = user_interface_favorites_get();

	if (favorites->remove_favorite(user_interface_get_changed_favorite()))
	{
		favorites->start_upload();
	}
	display_save_game_dialog(
		_console_window,
		FLAG(controller_index),
		_string_id_updating_favorites,
		favorites_upload_update_callback,
		NULL,
		0);

	return false;
}

bool declined_favorite_change(e_controller_index controller_index)
{
	return true;
}

/* There is no dashboard to free space in: the game ends. */
bool launch_dashboard_no_free_saved_game_slots(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool launch_dashboard_need_profile_space(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool launch_dashboard_need_variant_space(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool launch_dashboard_need_playlist_space(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool launch_dashboard_need_saved_game_space(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool launch_dashboard_need_saved_film_space(e_controller_index controller_index)
{
	return false;
}

bool launch_dashboard_need_more_space_for_all_saved_games(e_controller_index controller_index)
{
	main_exit_game();

	return true;
}

bool allow_backout_cancel_callback(e_controller_index controller_index)
{
	return true;
}
