/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/generic_online_task_process.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget.h"
#include "networking/online/online_error.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\generic_online_task_process.cpp"

/* ---------- prototypes */

static void online_generic_task_update_function_internal(c_screen_xbox_live_task_progress_dialog *dialog, bool report_error_on_failure);

/* ---------- public code */

void online_generic_task_update_function(c_screen_xbox_live_task_progress_dialog *dialog)
{
	online_generic_task_update_function_internal(dialog, true);
}

void online_generic_task_update_function_no_error_report_on_failure(c_screen_xbox_live_task_progress_dialog *dialog)
{
	online_generic_task_update_function_internal(dialog, false);
}

void online_generic_task_update_fuction_reload_online_menu_data_on_success(c_screen_xbox_live_task_progress_dialog *dialog)
{
	match_assert(THIS_FILE, 42, dialog!=NULL);

	long online_task_index = dialog->get_task_index();
	bool done = false;
	bool failed = false;

	if (online_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(online_task_index);

		switch (status)
		{
		case _online_task_complete_success:
			done = true;
			break;
		case _online_task_complete_failure:
		case _online_task_inactive:
		case _online_task_invalid:
			done = failed = true;
			break;
		}
	}
	else
	{
		done = true;
	}

	if (done)
	{
		dialog->close_dialog();

		if (failed)
		{
			long hresult = dialog->get_completion_hresult();
			e_ui_error error = online_error_to_game_error_condition(hresult);

			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error,
				_console_window,
				dialog->get_controller_mask(),
				NULL,
				NULL);
		}

		user_interface_controller_force_update_clan_data(dialog->get_first_responding_controller());
		online_menu_clear_driver_clan_data();
		user_interface_controller_update_network_properties(dialog->get_first_responding_controller());
	}
}

void online_generic_task_update_fuction_update_online_menu_data_on_success(c_screen_xbox_live_task_progress_dialog *dialog)
{
	match_assert(THIS_FILE, 101, dialog!=NULL);

	long online_task_index = dialog->get_task_index();
	bool done = false;
	bool failed = false;

	if (online_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(online_task_index);

		switch (status)
		{
		case _online_task_complete_success:
			done = true;
			break;
		case _online_task_complete_failure:
		case _online_task_inactive:
		case _online_task_invalid:
			done = failed = true;
			break;
		}
	}
	else
	{
		done = true;
	}

	if (done)
	{
		dialog->close_dialog();

		if (failed)
		{
			long hresult = dialog->get_completion_hresult();
			e_ui_error error = online_error_to_game_error_condition(hresult);

			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error,
				_console_window,
				dialog->get_controller_mask(),
				NULL,
				NULL);
		}

		online_menu_clear_driver_clan_data();
	}
}

/* ---------- private code */

static void online_generic_task_update_function_internal(c_screen_xbox_live_task_progress_dialog *dialog, bool report_error_on_failure)
{
	match_assert(THIS_FILE, 161, dialog!=NULL);

	long online_task_index = dialog->get_task_index();
	bool done = false;
	bool failed = false;

	if (online_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(online_task_index);

		switch (status)
		{
		case _online_task_complete_success:
			done = true;
			break;
		case _online_task_complete_failure:
		case _online_task_inactive:
		case _online_task_invalid:
			done = failed = true;
			break;
		}
	}
	else
	{
		done = true;
	}

	if (done)
	{
		dialog->close_dialog();

		if (failed && report_error_on_failure)
		{
			long hresult = dialog->get_completion_hresult();
			e_ui_error error = online_error_to_game_error_condition(hresult);

			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error,
				_console_window,
				dialog->get_controller_mask(),
				NULL,
				NULL);
		}
	}
}
