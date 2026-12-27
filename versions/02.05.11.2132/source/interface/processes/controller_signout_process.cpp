/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/processes/controller_signout_process.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_process.h"
#include "main/console.h"
#include "networking/online/online_account_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\processes\\controller_signout_process.cpp"

/* what c_controller_sign_out_process::set_process_complete has to do */
enum
{
	_sign_out_xbox_live_account_bit = 0,
	_sign_out_reset_controller_bit,
	_sign_out_go_back_bit
};

/* ---------- prototypes */

static void main_menu_xbox_live_account_signout_confirmed(void);
static void main_menu_xbox_live_account_signout_cancelled(void);

/* ---------- globals */

static bool g_waiting_for_confirmation;

/* ---------- public code */

c_controller_sign_out_process *initiate_controller_signout_process(e_screen_id owner_screen_id, char controller_index)
{
	c_controller_sign_out_process *process = UI_NEW c_controller_sign_out_process(owner_screen_id, controller_index);

	match_assert(THIS_FILE, 36, process!=NULL);

	return process;
}

c_controller_sign_out_process::c_controller_sign_out_process(e_screen_id owner_screen_id, char controller_index) :
	c_user_interface_process(owner_screen_id, _process_controller_sign_out),
	m_controller_index(controller_index),
	m_active(true)
{
	g_waiting_for_confirmation = false;
}

void c_controller_sign_out_process::update()
{
	if (get_active() && !g_waiting_for_confirmation)
	{
		if (user_interface_controller_xbox_live_account_signed_in(m_controller_index))
		{
			switch (get_owner_screen_id())
			{
			case _screen_multiplayer_pregame_lobby:
				console_printf("controller sign-out needs work from mp squad lobby");
				break;
			case _screen_main_menu:
				display_error_dialog_ok_cancel(_error_message_confirm_controller_sign_out, _console_window, m_controller_index, main_menu_xbox_live_account_signout_confirmed, main_menu_xbox_live_account_signout_cancelled);
				g_waiting_for_confirmation = true;
				break;
			case _screen_postgame_statistics:
				console_printf("controller sign-out needs work from the postgame lobby screen");
				break;
			default:
				set_process_complete(FLAG(_sign_out_go_back_bit));
				break;
			}
		}
		else if (user_interface_controller_get_signed_in_controller_count() > 1)
		{
			set_process_complete(FLAG(_sign_out_reset_controller_bit));
		}
		else if (get_owner_screen_id() == _screen_main_menu)
		{
			set_process_complete(FLAG(_sign_out_reset_controller_bit) | FLAG(_sign_out_go_back_bit));
		}
		else
		{
			set_process_complete(FLAG(_sign_out_go_back_bit));
		}
	}
}

void c_controller_sign_out_process::set_process_complete(short actions)
{
	if (TEST_FLAG(actions, _sign_out_xbox_live_account_bit))
	{
		s_online_user account;

		csmemset(&account, 0, sizeof(account));
		console_printf("need to call XOnlineChangeLoggedOnUsers() here");
		user_interface_controller_set_xbox_live_account(m_controller_index, &account);
	}

	if (TEST_FLAG(actions, _sign_out_reset_controller_bit))
	{
		user_interface_controller_reset(m_controller_index);
	}

	if (TEST_FLAG(actions, _sign_out_go_back_bit))
	{
		user_interface_go_back(_gameshell_screen_channel, _console_window);
	}

	m_active = false;
}

static void main_menu_xbox_live_account_signout_confirmed(void)
{
	c_user_interface_process *process = user_interface_get_active_process(_console_window);

	match_assert(THIS_FILE, 181, process!=NULL);
	match_assert(THIS_FILE, 182, process->get_process_id()==_process_controller_sign_out);

	c_controller_sign_out_process *sign_out_process = (c_controller_sign_out_process *)process;

	sign_out_process->set_process_complete(FLAG(_sign_out_xbox_live_account_bit) | FLAG(_sign_out_reset_controller_bit) | FLAG(_sign_out_go_back_bit));
	g_waiting_for_confirmation = false;
}

static void main_menu_xbox_live_account_signout_cancelled(void)
{
	c_user_interface_process *process = user_interface_get_active_process(_console_window);

	match_assert(THIS_FILE, 201, process!=NULL);
	match_assert(THIS_FILE, 202, process->get_process_id()==_process_controller_sign_out);

	c_controller_sign_out_process *sign_out_process = (c_controller_sign_out_process *)process;

	sign_out_process->set_cancelled();
	g_waiting_for_confirmation = false;
}

void c_controller_sign_out_process::set_cancelled()
{
	m_active = false;
}
