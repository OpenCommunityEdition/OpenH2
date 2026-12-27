/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget_window.h"
#include "main/main.h"
#include "networking/online/online_task_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_dialog_callbacks.cpp"

enum
{
	k_dashboard_memory_parameter = 0x75
};

/* ---------- macros */

/* there is no dashboard on Windows */
#ifndef _XBOX
#define xbox_dashboard_launch(reason)
#define xbox_dashboard_launch_with_parameters(reason, context, parameter1, parameter2)
#endif

/* ---------- prototypes */

void uh_oh_xlaunch_new_image_returned(void);

/* ---------- public code */

bool confirmed_live_sign_out_to_play_splitscreen_from_main_menu(e_controller_index controller_index)
{
	sign_out_all_controllers_to_play_non_live_game();

	if (user_interface_controller_get_signed_in_controller_count() > 0)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(
			user_interface_controller_get_signed_in_controllers_mask(),
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_4way_signin::load_for_splitscreen);
		parameters.load();
	}
	else
	{
		user_interface_enter_game_shell(_main_menu_entry_point_default);
	}

	return true;
}

bool confirmed_live_sign_out_to_play_system_link_from_main_menu(e_controller_index controller_index)
{
	sign_out_all_controllers_to_play_non_live_game();

	if (user_interface_controller_get_signed_in_controller_count() > 0)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(
			user_interface_controller_get_signed_in_controllers_mask(),
			_user_interface_channel_gameshell_screen,
			_console_window,
			c_screen_4way_signin::load_for_system_link);
		parameters.load();
	}
	else
	{
		user_interface_enter_game_shell(_main_menu_entry_point_default);
	}

	return true;
}

bool network_connection_lost_return_to_main_menu(e_controller_index controller_index)
{
	main_menu_launch();

	return true;
}

bool xbox_live_logon_failure_proceed_to_trouble_shooter(e_controller_index controller_index)
{
	xbox_dashboard_launch(_dashboard_launch_network_configuration);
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
	xbox_dashboard_launch(_dashboard_launch_online_menu);
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_success_account_has_message(e_controller_index controller_index)
{
	xbox_dashboard_launch(_dashboard_launch_online_menu);
	uh_oh_xlaunch_new_image_returned();

	return true;
}

bool xbox_live_logon_failure_account_requires_maintainance(e_controller_index controller_index)
{
	xbox_dashboard_launch(_dashboard_launch_account_management);
	uh_oh_xlaunch_new_image_returned();

	return true;
}

void uh_oh_xlaunch_new_image_returned(void)
{
	match_vassert(THIS_FILE, 144, false, "XLaunchNewImage should never return.");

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

bool launch_dashboard_no_free_saved_game_slots(e_controller_index controller_index)
{
	xbox_dashboard_launch(_dashboard_launch_memory);

	return false;
}

bool launch_dashboard_need_profile_space(e_controller_index controller_index)
{
	xbox_dashboard_launch_with_parameters(
		_dashboard_launch_memory,
		0,
		k_dashboard_memory_parameter,
		user_interface_get_player_profile_storage_block_size());

	return false;
}

bool launch_dashboard_need_variant_space(e_controller_index controller_index)
{
	xbox_dashboard_launch_with_parameters(
		_dashboard_launch_memory,
		0,
		k_dashboard_memory_parameter,
		user_interface_get_variant_storage_block_size());

	return false;
}

bool launch_dashboard_need_playlist_space(e_controller_index controller_index)
{
	return false;
}

bool launch_dashboard_need_saved_game_space(e_controller_index controller_index)
{
	xbox_dashboard_launch_with_parameters(
		_dashboard_launch_memory,
		0,
		k_dashboard_memory_parameter,
		user_interface_get_player_profile_progress_block_size());

	return false;
}

bool launch_dashboard_need_saved_film_space(e_controller_index controller_index)
{
	return false;
}

bool launch_dashboard_need_more_space_for_all_saved_games(e_controller_index controller_index)
{
	xbox_dashboard_launch_with_parameters(
		_dashboard_launch_memory,
		0,
		k_dashboard_memory_parameter,
		user_interface_get_total_minimal_storage_block_size());

	return false;
}

bool allow_backout_cancel_callback(e_controller_index controller_index)
{
	return true;
}
