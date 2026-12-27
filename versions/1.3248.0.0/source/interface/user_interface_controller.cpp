#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "ime/ime_interface.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_storage.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_controller.cpp"

enum
{
	k_stick_tab_threshold = 0x7332,
	k_stick_tab_delay_ms = 250
};

/* ---------- types */

struct s_user_interface_controller
{
	unsigned long flags;
	long user_index;
	s_player_identifier user_identifier;
	long unknown10;
	s_player_profile player_profile;
	long profile_index;
	long desired_team_index;
	user_interface_controller_handicap handicap;
	e_bungienet_user bungienet_user;
	bool griefer;
	long replicated_achievements;
	_XONLINE_USER online_user;
	wchar_t display_name[k_maximum_player_profile_name_length];
};

/* ---------- prototypes */

s_user_interface_controller *user_interface_controller_get(e_controller_index controller_index);

/* ---------- globals */

static point2d last_tab[k_number_of_controllers];
static unsigned long last_tab_time[k_number_of_controllers];
/* ---------- code */

bool user_interface_controller_connected(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 426, controller_index>=0 && controller_index<k_number_of_controllers);

	return input_has_gamepad(controller_index);
}

void user_interface_controller_set_user_index(e_controller_index controller_index, long user_index)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

		controller_interface->user_index = user_index;
	}
}

e_controller_index user_interface_controller_get_next_controller(e_controller_index controller_index)
{
	switch (controller_index)
	{
	case k_no_controller:
		controller_index = _controller0;
		break;
	case _controller0:
		controller_index = _controller1;
		break;
	case _controller1:
		controller_index = _controller2;
		break;
	case _controller2:
		controller_index = _controller3;
		break;
	default:
		controller_index = k_no_controller;
		break;
	}

	return controller_index;
}

bool user_interface_controller_is_player_profile_valid(e_controller_index controller_index);

wchar_t const *user_interface_controller_get_player_profile_name(e_controller_index controller_index)
{
	wchar_t const *player_name = NULL;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		player_name = controller->display_name;
	}

	return player_name;
}

void user_interface_controller_sign_out_all(void)
{
	e_controller_index controller_index;

	for (controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		user_interface_controller_reset(controller_index);
	}

	bool leave_group = false;
	user_interface_leave_squad(leave_group);
}

void event_manager_tab(e_controller_index controller_index, point2d const *vector, unsigned long now, e_controller_component component, bool suppress)
{
	match_assert(THIS_FILE, 2098, controller_index >= 0 && controller_index<_countof(last_tab));

	if (vector->x == 0 && vector->y == 0)
	{
		last_tab_time[controller_index] = 0;
	}
	else if (
		(ABS(vector->x) >= k_stick_tab_threshold && ABS(last_tab[controller_index].x) < k_stick_tab_threshold) ||
		(ABS(vector->y) >= k_stick_tab_threshold && ABS(last_tab[controller_index].y) < k_stick_tab_threshold) ||
		(now - last_tab_time[controller_index] >= k_stick_tab_delay_ms))
	{
		s_event_record event;

		event.controller = controller_index;
		event.component = component;
		event.event_value = NONE;

		if (ABS(vector->x) >= k_stick_tab_threshold)
		{
			if (!suppress)
			{
				if (SGN(vector->x) > 0)
				{
					event.type = _event_type_tab_right;
				}
				else
				{
					event.type = _event_type_tab_left;
				}
				user_interface_process_one_event(&event);
			}
			last_tab_time[controller_index] = now;
		}
		else if (ABS(vector->y) >= k_stick_tab_threshold)
		{
			if (!suppress)
			{
				if (SGN(vector->y) > 0)
				{
					event.type = _event_type_tab_up;
				}
				else
				{
					event.type = _event_type_tab_down;
				}
				user_interface_process_one_event(&event);
			}
			last_tab_time[controller_index] = now;
		}
	}

	last_tab[controller_index] = *vector;
}

void user_interface_controller_reset(e_controller_index controller_index);

e_window_index user_interface_controller_get_player_specific_render_window(e_controller_index controller_index)
{
	e_window_index window;

	switch (controller_index)
	{
	case _controller0:
		window = _window0;
		break;
	case _controller1:
		window = _window1;
		break;
	case _controller2:
		window = _window2;
		break;
	case _controller3:
		window = _window3;
		break;
	default:
		window = _console_window;
		break;
	}

	return window;
}

bool user_interface_controller_get_rumble_enabled(e_controller_index controller_index)
{
	bool enabled = true;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

		enabled = !controller_interface->player_profile.controller_settings.flags.test(_controller_settings_flag_vibration_disabled);
	}

	return enabled;
}

static bool g_virtual_keyboard_active;

void user_interface_controller_set_virtual_keyboard_active(bool active)
{
	g_virtual_keyboard_active = active;
}

char const *user_interface_controller_get_player_gamertag(e_controller_index controller_index)
{
	char const *gamertag = "";

	if (user_interface_controller_is_player_profile_valid(controller_index) &&
		user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live)
	{
		gamertag = user_interface_guide_get()->get_gamertag();
	}

	return gamertag;
}

void event_manager_scroll(e_controller_index controller_index, bool up)
{
	s_event_record event;

	event.type = up ? _event_type_scroll_up : _event_type_scroll_down;
	event.controller = controller_index;
	event.component = (e_controller_component)0;
	event.event_value = 0;
	user_interface_process_one_event(&event);
}

bool user_interface_controller_disconnected_dialog_is_present(void)
{
	return user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller_removed);
}
