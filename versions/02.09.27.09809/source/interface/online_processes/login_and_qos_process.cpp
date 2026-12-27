/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/online_processes/login_and_qos_process.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_networking.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/transport/transport_qos.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\online_processes\\login_and_qos_process.cpp"

/* ---------- prototypes */

#ifdef _XBOX
static void prepare_for_disposal(long task_index);
#endif

/* ---------- globals */

bool g_display_qos_results;
static long g_qos_index = NONE;

/* ---------- public code */

void login_and_qos_process_reset()
{
	g_qos_index = NONE;
}

bool login_and_qos_process_update_function(long task_index, bool *completed_successfully)
{
#ifdef _XBOX
	bool done = false;

	match_assert(THIS_FILE, 57, completed_successfully);
	*completed_successfully = false;

	if (g_qos_index != NONE)
	{
		done = true;
		if (transport_qos_is_complete(g_qos_index))
		{
			*completed_successfully = true;
		}
	}
	else if (task_index != NONE)
	{
		s_online_task *task = online_task_try_and_get(task_index);

		if (task != NULL)
		{
			e_online_logon_result logon_result = online_get_logon_task_result(task_index);
			e_online_task_type task_type = online_task_get_type(task_index);

			if (logon_result != _online_logon_pending)
			{
				if (logon_result == _online_logon_connection_established)
				{
					match_assert(THIS_FILE, 84, g_qos_index==NONE);
					g_qos_index = transport_qos_service_new();
					done = true;
				}
				else if (task_type == _online_task_change_logon_users)
				{
					user_interface_handle_online_logon_result(logon_result, true);
				}
			}
			else if (TEST_BIT(task->flags, _online_task_complete_bit))
			{
				match_vassert(THIS_FILE, 101, false, "Task should not be able to be both in progress and complete");
			}
			else if (task_type == _online_task_logon)
			{
				done = true;
				if (TEST_BIT(task->flags, _online_task_partial_results_bit) && logon_result == _online_logon_connection_established)
				{
					match_assert(THIS_FILE, 115, g_qos_index==NONE);
					g_qos_index = transport_qos_service_new();
				}
			}
			else if (task_type == _online_task_change_logon_users)
			{
				done = true;
			}
			else
			{
				match_vassert(THIS_FILE, 126, false, "this is not a logon task!");
			}
		}
	}

	if (!done || *completed_successfully)
	{
		prepare_for_disposal(task_index);
	}

	return done;
#else
	return false;
#endif
}

/* ---------- private code */

#ifdef _XBOX
static void prepare_for_disposal(long task_index)
{
	if (g_qos_index != NONE)
	{
		s_transport_qos_result qos_result;

		if (transport_qos_get_result(g_qos_index, 0, &qos_result))
		{
			e_online_nat_type nat_type = online_get_nat_type();

			user_interface_network_update_live_service_qos(&qos_result, nat_type);
			if (!user_interface_automation_is_active() && g_display_qos_results)
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					_ui_error_beta_xblive_service_qos_report,
					_console_window,
					NONE,
					NULL,
					NULL);
			}
		}
		else
		{
			error(_error_silent, "### service qos failed (status %d)", transport_qos_get_target_status(g_qos_index, 0));
		}

		transport_qos_delete(g_qos_index);
		g_qos_index = NONE;
	}
}
#endif
