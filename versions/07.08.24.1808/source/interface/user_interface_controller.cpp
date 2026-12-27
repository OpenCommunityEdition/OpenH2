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

#define THIS_FILE "..\\interface\\user_interface_controller.cpp"

enum
{
	k_maximum_queued_events = 4,
	k_look_sensitivity_min = 1,
	k_look_sensitivity_max = 10,
	k_stick_tab_threshold = 0x7332,
	k_stick_tab_delay_ms = 250,
	k_dpad_tab_delay_ms = 250,
	k_mouse_capture_threshold = 10,               /* a movement of the mouse counts as a button only when it is longer than this */
	k_custom_preset = 4                           /* stands behind the presets of buttons, sticks and keys: the player's own choice */
};

/* e_shell_command_line_flag: no option of this build sets them, and what they were called is unknown */
enum
{
	_shell_command_line_flag_press_a = 19,
	_shell_command_line_flag_press_a_once
};

enum e_user_interface_controller_flags
{
	_user_interface_controller_connected_bit = 0,
	_user_interface_controller_memory_unit_a_bit,
	_user_interface_controller_memory_unit_b_bit,
	_user_interface_controller_profile_valid_bit,
	_user_interface_controller_xbox_live_signed_in_bit,
	_user_interface_controller_profile_dirty_bit,
	k_number_of_user_interface_controller_flags
};

/* ---------- macros */

#ifdef _XBOX
#define ONLINE_USER_VALID(user) ((user).xuid.userid != 0 && (user).szGamertag[0] != '\0')
#else
#define ONLINE_USER_VALID(user) ((user).xuid.userid != 0)
#endif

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

struct s_user_interface_controller_globals
{
	s_user_interface_controller controllers[k_number_of_controllers];
	s_event_record queued_events[k_maximum_queued_events];
	bool controller_disconnected[k_number_of_controllers];
	bool suppress_events;
};

/* ---------- prototypes */

/* functions and variables of others that no header has yet, with names of ours */
bool confirmed_exit_game(e_controller_index controller_index); /* user_interface_dialog_callbacks.cpp */
bool confirmed_save_and_exit_game(e_controller_index controller_index);
bool new_hud_text_chat_handle_event(s_event_record *event); /* new_hud.cpp */
bool text_entry_scenario_is_multiplayer(void); /* user_interface_widget_text_entry.cpp */
bool user_interface_update_mouse_focus(void); /* user_interface.cpp */
extern bool g_waiting_for_key_to_bind; /* screen_advanced_keyboard_settings.cpp */

inline bool keyboard_settings_waiting_for_key(void)
{
	return g_waiting_for_key_to_bind;
}

extern long g_text_entry_widget_count; /* user_interface_widget_text_entry.cpp */

s_user_interface_controller *user_interface_controller_get(e_controller_index controller_index);
s_user_interface_controller *user_interface_controller_try_and_get(e_controller_index controller_index);
void user_interface_controller_disconnected_update(void);
static void user_interface_controller_fix_display_name(e_controller_index controller_index);
static void user_interface_controller_detached(e_controller_index controller_index);
static void user_interface_controller_attached(e_controller_index controller_index);
static void event_manager_update(unsigned long now);
bool dpad_button_tabbed(byte button_frames, unsigned short button_msec);
static void event_manager_tab(e_controller_index controller_index, point2d const *vector, unsigned long now, e_controller_component component, bool suppress);
static void event_manager_scroll(e_controller_index controller_index, bool up);
static void event_manager_button_pressed(e_controller_index controller_index, byte button);
void user_interface_controller_update_exit_request(void);
bool user_interface_controller_get_command_line_player_profile(long *player_profile_index);
static bool set_local_player_controls_from_player_profile(e_controller_index controller_index, bool caller_handles_failures);
void find_dual_wield_conflicts(gamepad_input_preferences const *preferences, e_controller_index controller_index); /* input_abstraction.cpp */
static bool controller_removed_ok_button_clicked_callback(e_controller_index controller_index);
static bool controller_removed_update_callback(c_screen_error_dialog *dialog, e_ui_error error);

/* ---------- globals */

static real const k_look_pitch_speeds[k_look_sensitivity_max] =
{
	40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f, 100.0f, 110.0f, 120.0f, 130.0f
};

static real const k_look_yaw_speeds[k_look_sensitivity_max] =
{
	80.0f, 100.0f, 120.0f, 140.0f, 160.0f, 180.0f, 200.0f, 220.0f, 240.0f, 260.0f
};

static s_user_interface_controller_globals g_user_interface_controller_globals;
static bool g_virtual_keyboard_active;
static bool g_exit_requested;
static point2d last_tab[k_number_of_controllers];
static unsigned long last_tab_time[k_number_of_controllers];
static bool g_keyboard_tabbing;
static bool g_controller_tabbing[k_number_of_controllers];
static long g_press_a_frame;
static bool g_press_a_active;
static bool g_first_sign_in = true;

/* ---------- code */

void user_interface_controller_initialize(void)
{
	e_controller_index controller_index;
	s_user_interface_controller *controller;

	csmemset(&g_user_interface_controller_globals, 0, sizeof(g_user_interface_controller_globals));

	for (controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		controller = user_interface_controller_get(controller_index);
		controller->user_index = NONE;
		user_interface_controller_reset(controller_index);
	}

	g_user_interface_controller_globals.suppress_events = false;
}

void user_interface_controller_set_virtual_keyboard_active(bool active)
{
	g_virtual_keyboard_active = active;
}

inline s_user_interface_controller *user_interface_controller_get(e_controller_index controller_index)
{
	match_vassert(THIS_FILE, 191, controller_index >= 0 && controller_index < k_number_of_controllers, "invalid controller index!");

	return &g_user_interface_controller_globals.controllers[controller_index];
}

void user_interface_controller_dispose(void)
{
}

void user_interface_controller_synchronize_profile_indices(void)
{
	e_controller_index controller_index;
	s_user_interface_controller *controller;

	saved_game_files_make_up_to_date();

	for (controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) && controller->profile_index != NONE)
		{
			long profile_index = saved_game_files_refresh_tracked_saved_game(controller->profile_index);

			if (profile_index != NONE)
			{
				controller->profile_index = profile_index;
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					_ui_error_saved_game_cannot_be_saved,
					_console_window,
					user_interface_controller_get_signed_in_controllers_mask(),
					NULL,
					NULL);
			}
		}
	}

	saved_game_files_dirty_tracked_files();
}

void user_interface_queue_event(s_event_record *event)
{
	unsigned long index;

	match_assert(THIS_FILE, 283, event!=NULL);
	match_vassert(THIS_FILE, 284, event->type == _event_type_automation, "only automation events can be queued");

	for (index = 0; index < k_maximum_queued_events; index++)
	{
		if (g_user_interface_controller_globals.queued_events[index].type == _event_type_none)
		{
			csmemcpy(&g_user_interface_controller_globals.queued_events[index], event, sizeof(s_event_record));
			break;
		}
	}

	if (index == k_maximum_queued_events)
	{
		if (console_is_active())
		{
		}
		else
		{
			console_printf("failed to queue event; event queue is full");
		}
	}
}

void user_interface_controller_update(void)
{
	unsigned long now = user_interface_milliseconds();

	if (g_user_interface_controller_globals.queued_events[0].type != _event_type_none)
	{
		user_interface_process_one_event(&g_user_interface_controller_globals.queued_events[0]);

		for (unsigned long index = 1; index < k_maximum_queued_events; index++)
		{
			csmemcpy(
				&g_user_interface_controller_globals.queued_events[index - 1],
				&g_user_interface_controller_globals.queued_events[index],
				sizeof(s_event_record));
		}

		csmemset(&g_user_interface_controller_globals.queued_events[k_maximum_queued_events - 1], 0, sizeof(s_event_record));
	}
	else if (!g_user_interface_controller_globals.suppress_events)
	{
		event_manager_update(now);
	}

	/* only the first controller is left */
	e_controller_index controller_index = _controller0;
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
	bool emulated = false;
	bool has_gamepad = input_has_gamepad(controller_index, &emulated);

	if (emulated && input_abstraction_get_active_input(controller_index) == _input_type_gamepad)
	{
		has_gamepad = false;
	}

	if (!has_gamepad)
	{
		user_interface_controller_detached(controller_index);
	}
	else
	{
		user_interface_controller_attached(controller_index);
	}

	SET_BIT(controller->flags, _user_interface_controller_connected_bit, has_gamepad);

	if (has_gamepad)
	{
		char drive_letter;

		SET_BIT(controller->flags, _user_interface_controller_memory_unit_a_bit, input_gamepad_has_memory_unit(_memory_unit_controller0_top, &drive_letter));
		SET_BIT(controller->flags, _user_interface_controller_memory_unit_b_bit, input_gamepad_has_memory_unit(_memory_unit_controller0_bottom, &drive_letter));
	}
	else
	{
		SET_BIT(controller->flags, _user_interface_controller_memory_unit_a_bit, false);
		SET_BIT(controller->flags, _user_interface_controller_memory_unit_b_bit, false);
	}

	user_interface_controller_disconnected_update();
	user_interface_controller_update_exit_request();
}

/* the window was asked to close */
void user_interface_controller_request_exit(void)
{
	g_exit_requested = true;
}

void user_interface_controller_update_exit_request(void)
{
	if ((input_key_frames_down(_key_f4) == 1 && input_key_frames_down(_key_alt) > 0) || g_exit_requested)
	{
		bool solo = user_interface_get_loaded_scenario_type() == _scenario_type_solo;

		display_confirmation_dialog(
			_user_interface_channel_gameshell_dialog,
			_console_window,
			k_any_controller,
			solo ? confirmed_save_and_exit_game : confirmed_exit_game,
			solo ? _ui_error_confirm_save_and_exit_campaign : _ui_error_confirm_boot_to_dash);
		g_exit_requested = false;
	}
}

void user_interface_controller_event_manager_suppress(bool suppress)
{
	g_user_interface_controller_globals.suppress_events = suppress;
}

bool user_interface_controller_connected(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 452, controller_index>=0 && controller_index<k_number_of_controllers);

	return input_has_gamepad(controller_index);
}

long user_interface_controller_get_user_index(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	return controller_interface->user_index;
}

void user_interface_controller_set_user_index(e_controller_index controller_index, long user_index)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

		controller_interface->user_index = user_index;
	}
}

e_controller_index user_interface_controller_get_controller_for_user(long user_index)
{
	e_controller_index result = k_no_controller;

	if (user_index != NONE)
	{
		for (e_controller_index test_controller_index = first_controller();
			test_controller_index != k_no_controller;
			test_controller_index = next_controller(test_controller_index))
		{
			if (user_interface_controller_is_player_profile_valid(test_controller_index))
			{
				s_user_interface_controller *controller_interface = user_interface_controller_get(test_controller_index);

				if (controller_interface->user_index == user_index)
				{
					result = test_controller_index;
					break;
				}
			}
		}
	}

	return result;
}

short user_interface_controller_get_signed_in_controller_count(void)
{
	short count = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			count++;
		}
	}

	return count;
}

short user_interface_controller_get_signed_in_non_guest_controller_count(void)
{
	short count = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			count++;
		}
	}

	return count;
}

bool user_interface_controller_disconnected_dialog_is_present(void)
{
	return user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller_removed);
}

void user_interface_controller_disconnected_update(void)
{
	for (unsigned long index = 0; index < k_number_of_controllers; index++)
	{
		if (g_user_interface_controller_globals.controller_disconnected[index])
		{
			if (!user_interface_controller_disconnected_dialog_is_present() && user_interface_error_display_allowed())
			{
				display_error_dialog_ok(
					_user_interface_channel_hardware_error,
					_ui_error_controller_removed,
					_console_window,
					(short)FLAG(index),
					controller_removed_ok_button_clicked_callback,
					controller_removed_update_callback);

				scenario *current_scenario = global_scenario_try_and_get();
				short scenario_type = (short)(current_scenario ? current_scenario->type : (e_scenario_type)NONE);

				if (scenario_type == _scenario_type_solo && !game_time_get_paused())
				{
					game_time_set_paused(true);
					sound_pause(_sound_pause_state_pausing);
				}
			}

			break;
		}
	}
}

e_controller_index user_interface_controller_get_first_signed_in_controller(void)
{
	e_controller_index result = k_no_controller;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			result = controller_index;
			break;
		}
	}

	return result;
}

e_controller_index user_interface_controller_get_primary_xbox_live_controller_signed_in(_XONLINE_USER *logged_on_users)
{
	match_assert(THIS_FILE, 613, logged_on_users);

	e_controller_index result = k_no_controller;

	return result;
}

e_controller_index user_interface_get_solo_campaign_player_controller_index(void)
{
	e_controller_index result = k_no_controller;
	long signed_in_count = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
		{
			signed_in_count++;
			result = controller_index;
		}
	}

	return signed_in_count == 1 ? result : k_no_controller;
}

long user_interface_get_solo_campaign_player_profile_index(void)
{
	long profile_index = NONE;
	e_controller_index solo_controller = user_interface_get_solo_campaign_player_controller_index();

	if (solo_controller != k_no_controller)
	{
		s_user_interface_controller *controller = user_interface_controller_get(solo_controller);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
		{
			profile_index = controller->profile_index;
		}
	}

	return profile_index;
}

bool user_interface_controller_set_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index, bool caller_handles_failures)
{
	bool success;
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
	bool profile_changed = !(TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) && controller->profile_index == profile_index);

	match_assert(THIS_FILE, 688, profile!=NULL);

	if (!TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		s_xuid xuid;

		NETWORK_EVENT(_network_event_level_message, ("lifecycle: UI-CONTROLLER-SIGNIN %d %ls", controller_index, profile->name));

		csmemset(&controller->user_identifier, 0, sizeof(s_player_identifier));

		if (online_get_controller_xuid(controller_index, &xuid))
		{
			csmemcpy(&controller->user_identifier, &xuid, sizeof(s_player_identifier));
		}
		else
		{
			match_assert(THIS_FILE, 710, false);
		}

		match_assert(THIS_FILE, 713, controller->user_index==NONE);
		controller->user_index = network_session_interface_add_local_user(&controller->user_identifier);
		controller->profile_index = NONE;
	}

	if (profile_changed && controller->profile_index != NONE)
	{
		saved_game_files_remove_tracked_saved_game(controller->profile_index);
	}

	csmemcpy(&controller->player_profile, profile, sizeof(s_player_profile));
	SET_BIT(controller->flags, _user_interface_controller_profile_valid_bit, true);
	controller->profile_index = profile_index;

	success = set_local_player_controls_from_player_profile(controller_index, caller_handles_failures);
	user_interface_controller_fix_display_name(controller_index);

	if (profile_changed && controller->profile_index != NONE)
	{
		saved_game_files_add_tracked_saved_game(controller->profile_index);
	}

	return success;
}

void user_interface_controller_set_player_profile_force_dirty(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	user_interface_controller_set_player_profile(controller_index, profile, profile_index, false);

	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (profile_index != NONE)
	{
		SET_BIT(controller->flags, _user_interface_controller_profile_dirty_bit, true);
	}
}

void user_interface_controller_clear_profile(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		if (controller->profile_index != NONE)
		{
			saved_game_files_remove_tracked_saved_game(controller->profile_index);
		}

		csmemset(&controller->player_profile, 0, sizeof(s_player_profile));
		SET_BIT(controller->flags, _user_interface_controller_profile_valid_bit, false);
		controller->profile_index = NONE;
	}
}

void user_interface_controller_get_player_profile(e_controller_index controller_index, s_player_profile *profile, long *profile_index)
{
	s_user_interface_controller *controller = user_interface_controller_try_and_get(controller_index);

	match_assert(THIS_FILE, 783, profile!=NULL);
	match_assert(THIS_FILE, 784, profile_index!=NULL);

	if (controller && TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		csmemcpy(profile, &controller->player_profile, sizeof(s_player_profile));
		*profile_index = controller->profile_index;
	}
	else
	{
		csmemset(profile, 0, sizeof(s_player_profile));
		*profile_index = NONE;
	}
}

inline s_user_interface_controller *user_interface_controller_try_and_get(e_controller_index controller_index)
{
	s_user_interface_controller *controller = NULL;

	if (controller_index != k_no_controller)
	{
		controller = user_interface_controller_get(controller_index);
	}

	return controller;
}

bool user_interface_controller_player_profile_in_use(long profile_index)
{
	bool in_use = false;

	for (e_controller_index controller_index = first_controller();
		!in_use && controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
		{
			in_use = !saved_game_is_default_from_saved_game_file_index(controller->profile_index) &&
				controller->profile_index == profile_index;
		}
	}

	return in_use;
}

void user_interface_controller_update_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	match_assert(THIS_FILE, 824, profile);

	if (!game_in_progress() || game_is_ui_shell())
	{
		user_interface_controller_update_and_save_player_profile(controller_index, profile, profile_index);
	}
	else
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) &&
			csmemcmp(&controller->player_profile, profile, sizeof(s_player_profile)) != 0)
		{
			user_interface_controller_set_player_profile(controller_index, profile, profile_index, false);
			SET_BIT(controller->flags, _user_interface_controller_profile_dirty_bit, true);
		}
	}
}

void user_interface_controller_update_and_save_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	match_assert(THIS_FILE, 852, profile);

	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		match_assert(THIS_FILE, 858, profile!=&controller->player_profile);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_dirty_bit) ||
			csmemcmp(&controller->player_profile, profile, sizeof(s_player_profile)) != 0)
		{
			user_interface_controller_set_player_profile(controller_index, profile, profile_index, false);

			if (profile_index != NONE)
			{
				user_interface_storage_save_player_profile(controller_index, profile_index, profile, NULL);
			}

			SET_BIT(controller->flags, _user_interface_controller_profile_dirty_bit, false);
		}
	}
}

void user_interface_controller_set_desired_team_index(e_controller_index controller_index, long desired_team_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 888, desired_team_index==NONE || (desired_team_index>=0 && desired_team_index<k_maximum_teams));

	controller_interface->desired_team_index = desired_team_index;
}

long user_interface_controller_get_desired_team_index(e_controller_index controller_index)
{
	long desired_team_index = NONE;
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (controller)
	{
		desired_team_index = controller->desired_team_index;
	}

	return desired_team_index;
}

void user_interface_controller_set_handicap(e_controller_index controller_index, user_interface_controller_handicap handicap)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 915, IN_RANGE(handicap, _user_interface_controller_handicap_none, _user_interface_controller_handicap_severe));

	controller->handicap = handicap;
}

user_interface_controller_handicap user_interface_controller_get_handicap(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->handicap;
}

void user_interface_controller_set_griefer(e_controller_index controller_index, bool griefer)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	controller->griefer = griefer;
}

bool user_interface_controller_get_griefer(e_controller_index controller_index, bool griefer)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->griefer;
}

void user_interface_controller_set_bungienet_user(e_controller_index controller_index, e_bungienet_user bungienet_user)
{
	bool update_required = false;
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 953, IN_RANGE(bungienet_user, _bungienet_user_unknown, _bungienet_user_super_user));

	if (bungienet_user != controller->bungienet_user)
	{
		update_required = true;
	}

	controller->bungienet_user = bungienet_user;

	if (update_required)
	{
		user_interface_controller_update_network_properties(controller_index);
	}
}

e_bungienet_user user_interface_controller_get_bungienet_user(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->bungienet_user;
}

void user_interface_controller_set_replicated_achievements(e_controller_index controller_index, long replicated_achievements)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 988, IN_RANGE(replicated_achievements, 0, (1<<k_replicated_achievement_count)-1));

	if (replicated_achievements != controller->replicated_achievements)
	{
		controller->replicated_achievements = replicated_achievements;
		user_interface_controller_update_network_properties(controller_index);
	}
}

long user_interface_controller_get_replicated_achievements(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->replicated_achievements;
}

void user_interface_controller_get_player_configuration(e_controller_index controller_index, s_player_identifier *player_identifier, s_player_configuration *player_data)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
	bool valid_user_index = controller->user_index >= 0 && controller->user_index < k_number_of_controllers;

	if (player_identifier)
	{
		*player_identifier = controller->user_identifier;
	}

	e_controller_index old_controller_index;

	if (player_data)
	{
		unsigned long player_voice_settings = 0;
		unsigned long player_text_chat = 0;

		player_configuration_initialize(player_data);

		if (!valid_user_index || !network_session_interface_get_local_user_properties(controller->user_index, &old_controller_index, player_data, &player_voice_settings, &player_text_chat))
		{
			player_configuration_initialize(player_data);
		}

		ustrnzcpy(player_data->name, controller->display_name, k_maximum_player_profile_name_length);
		player_data->appearance = controller->player_profile.appearance;
		player_data->handicap_level = (byte)controller->handicap;
		player_data->is_griefer = controller->griefer;
		player_data->bungienet_user_role = (byte)user_interface_controller_get_bungienet_user(controller_index);
		player_data->achievement_flags = (byte)controller->replicated_achievements;

		if (controller->desired_team_index == NONE)
		{
			player_data->team_index = 0xff;
		}
		else
		{
			player_data->team_index = (byte)PIN(controller->desired_team_index, 0, k_maximum_teams);
		}
	}
}

void user_interface_controller_update_network_properties(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	if (controller_interface->user_index != NONE)
	{
		s_player_identifier controller_user_identifier;
		s_player_identifier network_user_identifier;
		s_player_configuration player_data;

		user_interface_controller_get_player_configuration(controller_index, &controller_user_identifier, &player_data);
		network_session_interface_get_local_user_identifier(controller_interface->user_index, &network_user_identifier);

		match_assert(THIS_FILE, 1083, memcmp(&controller_user_identifier, &network_user_identifier, sizeof(s_player_identifier))==0);

		network_session_interface_set_local_user_properties(controller_interface->user_index, controller_index, &player_data, 0, 0);
	}
}

void user_interface_controller_set_xbox_live_account(e_controller_index controller_index, _XONLINE_USER *account)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 1098, account!=NULL);
	match_assert(THIS_FILE, 1099, ONLINE_USER_VALID(*account));
	match_vassert(THIS_FILE, 1101, TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit), "player profile must be chosen prior to selecting gamertag");

	bool is_guest = online_xuid_is_guest_account(online_user_get_xuid(account));

	csmemcpy(&controller->online_user, account, sizeof(_XONLINE_USER));
	user_interface_controller_fix_display_name(controller_index);

	if (controller->user_index == NONE)
	{
		controller->user_index = network_session_interface_add_local_user(&controller->user_identifier);
	}

	{
		s_xuid const *new_xuid = online_user_get_xuid(&controller->online_user);

		csmemcpy(&controller->user_identifier, new_xuid, sizeof(s_player_identifier));
		network_session_interface_set_local_user_identifier(controller->user_index, &controller->user_identifier);
	}

	NETWORK_EVENT(_network_event_level_message, (
		"lifecycle: UI-LIVE-SIGNIN %d %s%s",
		controller_index,
		online_user_get_gamertag(&controller->online_user),
		is_guest ? " (guest)" : ""));
}

void user_interface_controller_get_xbox_live_account(e_controller_index controller_index, _XONLINE_USER *account)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 1139, account!=NULL);
	csmemcpy(account, &controller->online_user, sizeof(_XONLINE_USER));
}

void user_interface_controller_set_last_used_gamertag(e_controller_index controller_index, char const gamertag[XONLINE_GAMERTAG_SIZE])
{
	match_assert(THIS_FILE, 1150, gamertag!=NULL);

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (!controller->player_profile.flags.test(_profile_flag_guest))
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

			if (profile_index != NONE)
			{
				csstrnzcpy(profile.last_used_gamertag, gamertag, XONLINE_GAMERTAG_SIZE);
				user_interface_controller_update_player_profile(controller_index, &profile, profile_index);
			}
			else
			{
				error(_error_silent, "failed to retrieve player profile from disk for controller #%d", controller_index);
			}
		}
		else
		{
			console_printf("### last-used gamertag not stored for Guest player profiles");
		}
	}
}

void user_interface_controller_get_last_used_gamertag(e_controller_index controller_index, char gamertag[XONLINE_GAMERTAG_SIZE])
{
	match_assert(THIS_FILE, 1185, gamertag!=NULL);

	gamertag[0] = '\0';

	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	csstrnzcpy(gamertag, controller->player_profile.last_used_gamertag, XONLINE_GAMERTAG_SIZE);
}

bool user_interface_controller_xbox_live_account_signed_in(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	return TEST_BIT(controller_interface->flags, _user_interface_controller_xbox_live_signed_in_bit);
}

void user_interface_controller_xbox_live_account_set_signed_in(e_controller_index controller_index, bool signed_in)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	SET_BIT(controller->flags, _user_interface_controller_xbox_live_signed_in_bit, signed_in);

	if (!signed_in)
	{
		user_interface_controller_fix_display_name(controller_index);
	}
}

short user_interface_controller_get_signed_in_live_account_count(void)
{
	short live_account_count = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			live_account_count = live_account_count + 1;
		}
	}

	return live_account_count;
}

short user_interface_controller_get_signed_in_master_live_account_count(void)
{
	short master_live_account_count = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			master_live_account_count = master_live_account_count + 1;
		}
	}

	return master_live_account_count;
}

short user_interface_controller_get_signed_in_controllers_mask(void)
{
	short controller_mask = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			SET_BIT(controller_mask, controller_index, true);
		}
	}

	return controller_mask;
}

short user_interface_controller_get_live_account_controllers_mask(void)
{
	short controller_mask = 0;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			SET_BIT(controller_mask, controller_index, true);
		}
	}

	return controller_mask;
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

bool user_interface_controller_is_player_profile_valid(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	return TEST_BIT(controller_interface->flags, _user_interface_controller_profile_valid_bit);
}

bool user_interface_controller_is_anyone_signed_into_xbox_live(void)
{
	bool result = false;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			result = true;
			break;
		}
	}

	return result;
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

bool user_interface_controller_get_autolevel_enabled(e_controller_index controller_index)
{
	bool enabled = false;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);
		gamepad_input_preferences preferences;

		input_abstraction_get_controller_preferences(controller_index, &preferences);
		enabled = controller->player_profile.controller_settings.flags.test(
			preferences.active_input == _input_type_mouse_and_keyboard ? _controller_settings_flag_mouse_autolevel : _controller_settings_flag_autolevel);
	}

	return enabled;
}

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

void user_interface_controller_set_last_campaign_level(e_controller_index controller_index, e_map_id map_id)
{
	if (map_id != _map_id_none)
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

		if (profile_index != NONE && profile.last_campaign_level != map_id)
		{
			profile.last_campaign_level = map_id;
			user_interface_controller_update_player_profile(controller_index, &profile, profile_index);
		}
	}
}

void user_interface_set_last_campaign_level(e_map_id map_id)
{
	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		user_interface_controller_set_last_campaign_level(controller_index, map_id);
	}

	global_preferences_set_last_campaign_level(map_id);
}

void user_interface_controller_set_level_completed(e_controller_index controller_index, e_map_id map_id, e_campaign_difficulty_level difficulty)
{
	if (map_id != _map_id_none)
	{
		match_assert(THIS_FILE, 1497, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count-1));

		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

		if (profile_index != NONE && profile.completed_solo_levels[difficulty] < map_id)
		{
			profile.completed_solo_levels[difficulty] = map_id;
			user_interface_controller_update_player_profile(controller_index, &profile, profile_index);
		}
	}
}

void user_interface_controller_set_saved_a_solo_level(e_controller_index controller_index)
{
	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

	if (profile_index != NONE)
	{
		profile.flags.set(_profile_flag_saved_a_solo_level, true);
		user_interface_controller_update_player_profile(controller_index, &profile, profile_index);
	}
}

bool user_interface_controller_get_saved_a_solo_level(e_controller_index controller_index)
{
	bool has_saved_solo_level = false;
	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

	if (profile_index != NONE)
	{
		has_saved_solo_level = profile.flags.test(_profile_flag_saved_a_solo_level);
	}

	return has_saved_solo_level;
}

e_map_id user_interface_controller_get_last_campaign_level(e_controller_index controller_index)
{
	e_map_id result = _map_id_first;
	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

	if (profile_index != NONE)
	{
		result = profile.last_campaign_level;
	}

	return result;
}

void user_interface_controller_get_highest_completed_solo_level(e_controller_index controller_index, e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty)
{
	match_assert(THIS_FILE, 1570, out_map_id);
	match_assert(THIS_FILE, 1571, out_difficulty);

	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);

	if (profile_index != NONE)
	{
		player_profile_get_highest_completed_solo_level(&profile, out_map_id, out_difficulty);
	}
	else
	{
		*out_map_id = _map_id_none;
		*out_difficulty = _campaign_difficulty_level_normal;
	}
}

e_map_id user_interface_get_highest_completed_solo_level(void)
{
	e_map_id highest_map_id = _map_id_none;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			e_map_id map_id;
			e_campaign_difficulty_level difficulty;

			user_interface_controller_get_highest_completed_solo_level(controller_index, &map_id, &difficulty);
			highest_map_id = MAX(map_id, highest_map_id);
		}
	}

	return highest_map_id;
}

void user_interface_controller_unlock_all_single_player_levels(short controller)
{
	e_controller_index target_controller = (e_controller_index)controller;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if ((target_controller == controller_index || target_controller == k_no_controller) &&
			user_interface_controller_is_player_profile_valid(controller_index))
		{
			e_map_id highest_map_id = levels_get_campaign_highest_map_id(_campaign_id_default);
			e_controller_index previous_edit_controller = user_interface_get_edit_player_controller_index();
			s_user_interface_controller *controller = user_interface_controller_get(controller_index);

			controller->player_profile.completed_solo_levels.set_all(highest_map_id);

			long previous_edit_profile_index = user_interface_get_edit_player_profile_index();
			s_player_profile previous_edit_profile = *user_interface_get_edit_player_profile();

			if (previous_edit_profile_index != controller->profile_index)
			{
				user_interface_begin_player_profile_editing(controller_index, controller->profile_index, &controller->player_profile);
			}

			controller->player_profile.completed_solo_levels.set_all(highest_map_id);

			if (previous_edit_profile_index != controller->profile_index)
			{
				user_interface_save_edit_player_profile_nonblocking();
				user_interface_begin_player_profile_editing(previous_edit_controller, previous_edit_profile_index, &previous_edit_profile);
			}
		}
	}
}

void user_interface_controller_hack_invert_look_all_controllers(void)
{
	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		gamepad_input_preferences preferences;

		input_abstraction_get_controller_preferences(controller_index, &preferences);
		preferences.invert_look = true;
		preferences.mouse_invert_look = true;
		input_abstraction_set_controller_preferences(controller_index, &preferences);
	}
}

void user_interface_controller_hack_look_speed_all_controllers(short look_speed)
{
	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		gamepad_input_preferences preferences;

		input_abstraction_get_controller_preferences(controller_index, &preferences);
		/* an original bug: this changes the parameter, so every further controller gets a look speed that is one lower */
		look_speed = (short)(PIN(look_speed, k_look_sensitivity_min, k_look_sensitivity_max) - 1);
		preferences.pitch_rate = k_look_pitch_speeds[look_speed];
		preferences.mouse_pitch_rate = preferences.pitch_rate - 15.0;
		preferences.yaw_rate = k_look_yaw_speeds[look_speed];
		preferences.mouse_yaw_rate = preferences.yaw_rate - 30.0;
		input_abstraction_set_controller_preferences(controller_index, &preferences);
	}
}

/* -save "path\name.ext": the file that the game was started with names the profile */
bool user_interface_controller_get_command_line_player_profile(long *player_profile_index)
{
	char const *argument = strstr(shell_get_command_line(), "-save");

	if (argument)
	{
		wchar_t argument_wide[256];

		MultiByteToWideChar(CP_ACP, 0, argument, NONE, argument_wide, NUMBEROF(argument_wide));

		wchar_t *path = wcschr(argument_wide, L'"');

		if (path)
		{
			path++;

			wchar_t *path_end = wcschr(path, L'"');

			if (path_end)
			{
				wchar_t full_path[MAX_PATH];
				wchar_t *name;

				*path_end = L'\0';
				GetFullPathNameW(path, NUMBEROF(full_path), full_path, &name);

				wchar_t *extension = wcsrchr(name, L'.');

				if (extension)
				{
					*extension = L'\0';
				}

				if (player_profile_get_by_name(name, NULL, player_profile_index))
				{
					return true;
				}
			}
		}
	}

	return false;
}

void user_interface_controller_sign_in(e_controller_index controller_index, bool offer_gamertag_signin)
{
	bool beta_version = user_interface_beta_version();
	bool network_available = transport_available();

	if (beta_version && !network_available)
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_beta_network_connection_required,
			_console_window,
			user_interface_controller_get_signed_in_controllers_mask(),
			NULL,
			NULL);
	}
	else
	{
		match_assert(THIS_FILE, 1758, !user_interface_controller_is_player_profile_valid(controller_index));

		if (g_first_sign_in)
		{
			long player_profile_index;

			g_first_sign_in = false;

			if (user_interface_controller_get_command_line_player_profile(&player_profile_index))
			{
				user_interface_controller_sign_in_profile(controller_index, player_profile_index, false);
				return;
			}
		}

		c_screen_widget *screen = load_console_dialog((short)FLAG(controller_index), c_screen_single_player_profile_select::load);

		match_assert(THIS_FILE, 1780, screen!=NULL);
	}
}

bool user_interface_controller_sign_in_profile(e_controller_index controller_index, long profile_index, bool caller_handles_failures)
{
	bool success = false;
	s_player_profile profile;

	if (player_profile_get(profile_index, &profile))
	{
		success = user_interface_controller_set_player_profile(controller_index, &profile, profile_index, caller_handles_failures);
		global_preferences_set_last_used_player_profile(controller_index, profile.name);
		user_interface_controller_set_last_used_gamertag(controller_index, "");
	}

	return success;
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

void user_interface_controller_reset_any_offline_controllers(void)
{
	for (e_controller_index controller = first_controller();
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		if (!user_interface_controller_xbox_live_account_signed_in(controller))
		{
			user_interface_controller_reset(controller);
		}
	}
}

static void event_manager_update(unsigned long now)
{
	bool event_was_processed = false;

	if (keyboard_settings_waiting_for_key())
	{
		s_event_record event;
		key_stroke key;

		event.controller = (e_controller_index)g_simulated_controller_index;

		if (input_get_key(&key))
		{
			event.type = _event_type_key_captured;
			event.component = (e_controller_component)key.key_code;
			event.event_value = key.ascii_code;
			event_was_processed = user_interface_process_one_event(&event);
		}

		if (!event_was_processed)
		{
			for (long button_index = 0; button_index < NUMBER_OF_MOUSE_BUTTONS; button_index++)
			{
				if (input_mouse_button_ticks_down((short)button_index) == 1)
				{
					event.type = _event_type_mouse_captured;
					event.component = _controller_component_mouse;
					event.event_value = (short)button_index;
					event_was_processed = user_interface_process_one_event(&event);

					if (event_was_processed)
					{
						break;
					}
				}
			}

			if (!event_was_processed)
			{
				mouse_state const *state = input_get_mouse_state();

				match_assert(THIS_FILE, 1914, state);

				if (state->dw != 0)
				{
					event.type = _event_type_mouse_captured;
					event.component = _controller_component_mouse;
					event.event_value = state->dw > 0 ? _mouse_event_wheel_up : _mouse_event_wheel_down;
					event_was_processed = user_interface_process_one_event(&event);
				}
				else if (abs(state->dx) > k_mouse_capture_threshold)
				{
					event.type = _event_type_mouse_captured;
					event.component = _controller_component_mouse;
					event.event_value = state->dx > 0 ? _mouse_event_move_right : _mouse_event_move_left;
					event_was_processed = user_interface_process_one_event(&event);
				}
				else if (abs(state->dy) > k_mouse_capture_threshold)
				{
					event.type = _event_type_mouse_captured;
					event.component = _controller_component_mouse_vertical;
					event.event_value = state->dy > 0 ? _mouse_event_move_down : _mouse_event_move_up;
					event_was_processed = user_interface_process_one_event(&event);
				}
			}
		}
	}

	if (g_text_entry_widget_count > 1 || text_entry_scenario_is_multiplayer())
	{
		/* the keys go to the text that is being entered */
		bool character_was_processed = event_was_processed;
		s_event_record event;
		key_stroke key;

		while (input_get_key(&key))
		{
			event.type = _event_type_character;
			event.controller = (e_controller_index)g_simulated_controller_index;
			event.component = (e_controller_component)key.key_code;
			event.event_value = key.character;

			bool handled = user_interface_process_one_event(&event);
			bool processed = character_was_processed || handled;

			character_was_processed = processed;

			if (!handled)
			{
				player_datum *player = player_data_is_valid() ? player_try_and_get(player_index_from_controller_index(event.controller)) : NULL;

				if (player && player->text_chat_destination == 2)
				{
					new_hud_text_chat_handle_event(&event);

					if (event.component == _key_return || event.component == _key_escape)
					{
						player->text_chat_destination = 3;
					}

					character_was_processed = true;
				}
			}
		}

		event_was_processed = character_was_processed;
	}

	if (!event_was_processed)
	{
		for (e_controller_index controller_index = first_controller();
			controller_index != k_no_controller;
			controller_index = next_controller(controller_index))
		{
			if (input_has_gamepad(controller_index))
			{
				gamepad_state const *state = input_get_gamepad_state(controller_index);

				if (state)
				{
					e_controller_component component = _controller_component_stick_left_thumb;
					point2d vector = { 0 };

					event_was_processed = true;

					player_datum *player = player_data_is_valid() ? player_try_and_get(player_index_from_controller_index(controller_index)) : NULL;

					if (player && player->text_chat_destination == 3)
					{
						player->text_chat_destination = 0;
						break;
					}

					bool start_pressed;
					bool back_pressed;

					if (user_interface_is_active())
					{
						start_pressed = state->button_frames[_gamepad_binary_button_start] == 1;
						back_pressed = state->button_frames[_gamepad_binary_button_back] == 1;
					}
					else
					{
						start_pressed = input_abstraction_get_button_frames(controller_index, _button_start) == 1;
						back_pressed = input_abstraction_get_button_frames(controller_index, _button_back) == 1;
					}

					bool press_a = shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_press_a_once) |
						shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_press_a);

					if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_press_a_once) && !main_menu_automatic_button_press_enabled(NULL))
					{
						if (!g_press_a_active && g_press_a_frame == 5)
						{
							g_press_a_frame = 6;
							g_press_a_active = true;
						}
						else if (g_press_a_frame >= 6 && g_press_a_frame <= 14)
						{
							g_press_a_frame++;
							event_manager_button_pressed(controller_index, _gamepad_analog_button_a);
						}
						else
						{
							g_press_a_frame++;
							g_press_a_active = false;
						}
					}

					if (press_a && main_menu_automatic_button_press_enabled(NULL))
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_a);
					}

					if (state->button_frames[_gamepad_analog_button_a] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_a);
					}
					else if (state->button_frames[_gamepad_analog_button_b] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_b);
					}
					else if (state->button_frames[_gamepad_analog_button_x] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_x);
					}
					else if (state->button_frames[_gamepad_analog_button_y] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_y);
					}
					else if (state->button_frames[_gamepad_analog_button_white] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_white);
					}
					else if (state->button_frames[_gamepad_analog_button_black] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_black);
					}
					else if (start_pressed)
					{
						event_manager_button_pressed(controller_index, _gamepad_binary_button_start);
					}
					else if (back_pressed)
					{
						event_manager_button_pressed(controller_index, _gamepad_binary_button_back);
					}
					else if (state->button_frames[_gamepad_analog_button_left_trigger] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_left_trigger);
					}
					else if (state->button_frames[_gamepad_analog_button_right_trigger] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_analog_button_right_trigger);
					}
					else if (state->button_frames[_gamepad_binary_button_left_thumb] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_binary_button_left_thumb);
					}
					else if (state->button_frames[_gamepad_binary_button_right_thumb] == 1)
					{
						event_manager_button_pressed(controller_index, _gamepad_binary_button_right_thumb);
					}
					else if (input_abstraction_get_button_frames(controller_index, _button_ui_scroll_up) >= 1)
					{
						event_manager_scroll(controller_index, true);
					}
					else if (input_abstraction_get_button_frames(controller_index, _button_ui_scroll_down) >= 1)
					{
						event_manager_scroll(controller_index, false);
					}
					else
					{
						event_was_processed = false;

						if (state->sticks[_gamepad_stick_left].x != 0 || state->sticks[_gamepad_stick_left].y != 0)
						{
							vector.x = ABS(state->sticks[_gamepad_stick_left].x) >= k_stick_tab_threshold ? state->sticks[_gamepad_stick_left].x : 0;
							vector.y = ABS(state->sticks[_gamepad_stick_left].y) >= k_stick_tab_threshold ? state->sticks[_gamepad_stick_left].y : 0;
						}

						if (vector.x == 0 && vector.y == 0)
						{
							if (dpad_button_tabbed(state->button_frames[_gamepad_binary_button_dpad_right], state->button_msec[_gamepad_binary_button_dpad_right]))
							{
								vector.x = 1;
								vector.y = 0;
								component = _controller_component_button_dpad_right;
							}
							else if (dpad_button_tabbed(state->button_frames[_gamepad_binary_button_dpad_left], state->button_msec[_gamepad_binary_button_dpad_left]))
							{
								vector.x = -1;
								vector.y = 0;
								component = _controller_component_button_dpad_left;
							}
							else if (dpad_button_tabbed(state->button_frames[_gamepad_binary_button_dpad_up], state->button_msec[_gamepad_binary_button_dpad_up]))
							{
								vector.x = 0;
								vector.y = 1;
								component = _controller_component_button_dpad_up;
							}
							else if (g_press_a_active || dpad_button_tabbed(state->button_frames[_gamepad_binary_button_dpad_down], state->button_msec[_gamepad_binary_button_dpad_down]))
							{
								vector.x = 0;
								vector.y = -1;
								component = _controller_component_button_dpad_down;
							}

							if (vector.x != 0 || vector.y != 0)
							{
								vector.x *= SHORT_MAX;
								vector.y *= SHORT_MAX;
							}
						}

						if (vector.x != 0 || vector.y != 0)
						{
							event_manager_tab(controller_index, &vector, now, component, false);
							g_controller_tabbing[controller_index] = true;
						}
						else if (g_controller_tabbing[controller_index])
						{
							event_manager_tab(controller_index, &vector, now, component, false);
							g_controller_tabbing[controller_index] = false;
						}
					}
				}
			}

			if (event_was_processed)
			{
				break;
			}
		}
	}

	{
		bool suppress = event_was_processed;

		bool composing = c_ime_interface::exists() ? c_ime_interface::get()->is_composing() : false;

		if (composing)
		{
			suppress = true;
		}

		e_controller_index controller_index = (e_controller_index)g_simulated_controller_index;
		point2d vector;

		vector.x = (input_key_frames_down(_key_right_arrow) > 0) - (input_key_frames_down(_key_left_arrow) > 0);
		vector.y = -(input_key_frames_down(_key_down_arrow) > 0) + (input_key_frames_down(_key_up_arrow) > 0);

		if (vector.x != 0 || vector.y != 0)
		{
			vector.x *= SHORT_MAX;
			vector.y *= SHORT_MAX;
			event_manager_tab(controller_index, &vector, now, _controller_component_stick_left_thumb, suppress || g_virtual_keyboard_active);
			g_keyboard_tabbing = true;
		}
		else if (g_keyboard_tabbing)
		{
			event_manager_tab(controller_index, &vector, now, _controller_component_stick_left_thumb, suppress || g_virtual_keyboard_active);
			g_keyboard_tabbing = false;
		}
	}

	if (!event_was_processed)
	{
		bool composing = c_ime_interface::exists() ? c_ime_interface::get()->is_composing() : false;

		if (!composing)
		{
			e_controller_index controller_index = (e_controller_index)g_simulated_controller_index;

			if (input_key_frames_down(_key_a) == 1)
			{
				event_manager_button_pressed(controller_index, _gamepad_analog_button_a);
			}

			if (input_key_frames_down(_key_b) == 1)
			{
				event_manager_button_pressed(controller_index, _gamepad_analog_button_b);
			}

			if (input_key_frames_down(_key_x) == 1)
			{
				event_manager_button_pressed(controller_index, _gamepad_analog_button_x);
			}

			if (input_key_frames_down(_key_y) == 1)
			{
				event_manager_button_pressed(controller_index, _gamepad_analog_button_y);
			}

			if (user_interface_is_active())
			{
				if (input_key_frames_down(_key_return) == 1)
				{
					event_manager_button_pressed(controller_index, _gamepad_analog_button_a);
				}

				if (input_key_frames_down(_key_backspace) == 1)
				{
					event_manager_button_pressed(controller_index, _gamepad_binary_button_back);
				}

				if (input_key_frames_down(_key_escape) == 1)
				{
					event_manager_button_pressed(controller_index, _gamepad_binary_button_back);
				}

				if (input_key_frames_down(_key_pause) == 1)
				{
					if (user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_screen, _window0, _screen_multiplayer_start_menu) ||
						user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_screen, _console_window, _screen_single_player_pause_game))
					{
						event_manager_button_pressed(controller_index, _gamepad_binary_button_start);
					}
				}
			}
			else
			{
				if (input_abstraction_get_button_frames(controller_index, _button_start) == 1)
				{
					event_manager_button_pressed(controller_index, _gamepad_binary_button_start);
				}

				if (input_abstraction_get_button_frames(controller_index, _button_back) == 1)
				{
					event_manager_button_pressed(controller_index, _gamepad_binary_button_back);
				}
			}
		}

		if (!user_interface_update_mouse_focus() && input_mouse_button_ticks_down(_mouse_button_left) == 1)
		{
			s_event_record event;

			event.type = _event_type_mouse_click;
			event.controller = (e_controller_index)g_simulated_controller_index;
			event.component = _controller_component_mouse;
			event.event_value = 0xff;
			user_interface_process_one_event(&event);
		}
	}
}

inline bool dpad_button_tabbed(byte button_frames, unsigned short button_msec)
{
	bool tabbed = false;

	if (button_frames == 1)
	{
		tabbed = true;
	}
	else if (button_msec >= k_dpad_tab_delay_ms)
	{
		tabbed = true;
	}

	return tabbed;
}

static void event_manager_tab(e_controller_index controller_index, point2d const *vector, unsigned long now, e_controller_component component, bool suppress)
{
	match_assert(THIS_FILE, 2263, controller_index >= 0 && controller_index<_countof(last_tab));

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

static void event_manager_scroll(e_controller_index controller_index, bool up)
{
	s_event_record event;

	event.type = up ? _event_type_scroll_up : _event_type_scroll_down;
	event.controller = controller_index;
	event.component = (e_controller_component)0;
	event.event_value = 0;
	user_interface_process_one_event(&event);
}

static void event_manager_button_pressed(e_controller_index controller_index, byte button)
{
	s_event_record event;

	event.type = _event_type_button_press;
	event.controller = controller_index;

	switch (button)
	{
	case _gamepad_analog_button_a:
		event.component = _controller_component_button_a;
		break;
	case _gamepad_analog_button_b:
		event.component = _controller_component_button_b;
		break;
	case _gamepad_analog_button_x:
		event.component = _controller_component_button_x;
		break;
	case _gamepad_analog_button_y:
		event.component = _controller_component_button_y;
		break;
	case _gamepad_analog_button_white:
		event.component = _controller_component_button_black;
		break;
	case _gamepad_analog_button_black:
		event.component = _controller_component_button_white;
		break;
	case _gamepad_analog_button_left_trigger:
		event.component = _controller_component_button_left_trigger;
		break;
	case _gamepad_analog_button_right_trigger:
		event.component = _controller_component_button_right_trigger;
		break;
	case _gamepad_binary_button_start:
		event.component = _controller_component_button_start;
		break;
	case _gamepad_binary_button_back:
		event.component = _controller_component_button_back;
		break;
	case _gamepad_binary_button_left_thumb:
		event.component = _controller_component_button_left_thumb;
		break;
	case _gamepad_binary_button_right_thumb:
		event.component = _controller_component_button_right_thumb;
		break;
	default:
		match_unreachable(THIS_FILE, 2351);
		break;
	}

	event.event_value = 0xff;
	user_interface_process_one_event(&event);
}

static bool set_local_player_controls_from_player_profile(e_controller_index controller_index, bool caller_handles_failures)
{
	s_controller_settings *controller_settings = &g_user_interface_controller_globals.controllers[controller_index].player_profile.controller_settings;
	gamepad_input_preferences gamepad_preferences;
	bool success;

	input_abstraction_get_controller_preferences(controller_index, &gamepad_preferences);

	FILE *file = NULL;

	fopen_s(&file, "input.ini", "r");

	if (file)
	{
		error(_error_silent, "loading input preferences from input.ini...");
		success = input_abstraction_get_default_preferences(&gamepad_preferences, k_custom_preset, k_custom_preset, k_custom_preset, false);
		input_abstraction_read_control_file(file, &gamepad_preferences);
		fclose(file);
	}
	else
	{
		input_abstraction_controller_settings_to_preferences(&gamepad_preferences, controller_settings);
		input_abstraction_preferences_to_controller_settings(&gamepad_preferences, controller_settings);
		success = input_abstraction_get_default_preferences(
			&gamepad_preferences,
			controller_settings->joystick_preset,
			controller_settings->button_preset,
			controller_settings->keyboard_preset,
			caller_handles_failures);
		match_assert(THIS_FILE, 2393, success || caller_handles_failures);

		if (controller_settings->joystick_preset == k_custom_preset ||
			controller_settings->button_preset == k_custom_preset ||
			controller_settings->keyboard_preset == k_custom_preset)
		{
			input_abstraction_controller_settings_to_preferences(&gamepad_preferences, controller_settings);
			input_abstraction_preferences_to_controller_settings(&gamepad_preferences, controller_settings);
		}

		short speed_index = (short)(PIN(controller_settings->look_sensitivity, k_look_sensitivity_min, k_look_sensitivity_max) - 1);
		short mouse_speed_index = (short)(PIN(controller_settings->mouse_look_sensitivity, k_look_sensitivity_min, k_look_sensitivity_max) - 1);

		gamepad_preferences.pitch_rate = k_look_pitch_speeds[speed_index];
		gamepad_preferences.mouse_pitch_rate = k_look_pitch_speeds[mouse_speed_index] - 15.0;
		gamepad_preferences.yaw_rate = k_look_yaw_speeds[speed_index];
		gamepad_preferences.mouse_yaw_rate = k_look_yaw_speeds[mouse_speed_index] - 30.0;
		gamepad_preferences.invert_look = controller_settings->flags.test(_controller_settings_flag_invert_look);
		gamepad_preferences.mouse_invert_look = controller_settings->flags.test(_controller_settings_flag_mouse_invert_look);
		gamepad_preferences.invert_aircraft_control = controller_settings->flags.test(_controller_settings_flag_flight_invert_look);
		gamepad_preferences.invert_dual_wield = controller_settings->flags.test(_controller_settings_flag_invert_dual_wield);
	}

	input_abstraction_set_controller_preferences(controller_index, &gamepad_preferences);
	find_dual_wield_conflicts(&gamepad_preferences, controller_index);

	return success;
}

void user_interface_controller_reset(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: UI-CONTROLLER-SIGNOUT %d %ls", controller_index, controller_interface->display_name));
	}

	user_interface_controller_switch_to_offline(controller_index);

	if (controller_interface->user_index != NONE)
	{
		network_session_interface_remove_local_user(controller_interface->user_index);
		controller_interface->user_index = NONE;
	}

	user_interface_controller_clear_profile(controller_index);

	controller_interface->flags = 0;
	controller_interface->user_index = NONE;
	csmemset(&controller_interface->user_identifier, 0, sizeof(s_player_identifier));
	controller_interface->unknown10 = NONE;
	controller_interface->desired_team_index = 0;
	controller_interface->handicap = _user_interface_controller_handicap_none;
	controller_interface->display_name[0] = L'\0';
}

void user_interface_controller_switch_to_offline(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	SET_BIT(controller->flags, _user_interface_controller_xbox_live_signed_in_bit, false);
	controller->bungienet_user = _bungienet_user_unknown;
	controller->griefer = false;
	csmemset(&controller->online_user, 0, sizeof(_XONLINE_USER));
	csmemcpy(controller->display_name, controller->player_profile.name, sizeof(controller->display_name));
}

void user_interface_controller_save_pending_player_profile_changes_blocking(void)
{
	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) &&
			TEST_BIT(controller->flags, _user_interface_controller_profile_dirty_bit))
		{
			player_profile_save_blocking(controller->profile_index, &controller->player_profile);
		}
	}
}

void user_interface_controller_save_pending_player_profile_changes_nonblocking(c_user_interface_storage_work_pool *work_pool)
{
	match_assert(THIS_FILE, 2506, work_pool);

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) &&
			TEST_BIT(controller->flags, _user_interface_controller_profile_dirty_bit))
		{
			user_interface_storage_save_player_profile(controller_index, controller->profile_index, &controller->player_profile, work_pool);
		}
	}
}

static void user_interface_controller_fix_display_name(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live)
	{
		bool is_guest = online_xuid_is_guest_account(online_user_get_xuid(&controller->online_user));

		if (is_guest)
		{
			short guest_number = online_xuid_get_guest_account_number(online_user_get_xuid(&controller->online_user));
			c_static_wchar_string<512> format;

			user_interface_global_string_get(_string_id_guest_of_ascii_gamertag_unicode_format_string, &format);
			usnzprintf(
				controller->display_name,
				k_maximum_player_profile_name_length,
				format,
				guest_number,
				user_interface_guide_get()->get_gamertag());
		}
		else
		{
			wchar_t const *format = L"%hs";

			usnzprintf(
				controller->display_name,
				k_maximum_player_profile_name_length,
				format,
				user_interface_guide_get()->get_gamertag());
		}
	}
	else if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		ustrnzcpy(controller->display_name, controller->player_profile.name, k_maximum_player_profile_name_length);
	}
	else
	{
		controller->display_name[0] = L'\0';
	}

	user_interface_controller_update_network_properties(controller_index);
}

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

e_map_id user_interface_get_last_campaign_level(void)
{
	e_map_id last_level = _map_id_none;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			last_level = user_interface_controller_get_last_campaign_level(controller_index);
			break;
		}
	}

	if (last_level == _map_id_none)
	{
		last_level = global_preferences_get_last_campaign_level();
	}

	if (last_level == _map_id_none)
	{
		last_level = _map_id_first;
	}

	return last_level;
}

char const *user_interface_get_last_campaign_level_path(void)
{
	char const *path = NULL;
	e_map_id map_id = user_interface_get_last_campaign_level();

	if (map_id != _map_id_none)
	{
		path = levels_get_path(_campaign_id_default, map_id);
	}

	if (!path)
	{
		path = "";
	}

	return path;
}

static bool controller_removed_ok_button_clicked_callback(e_controller_index controller_index)
{
	bool close_dialog = true;

	for (e_controller_index index = first_controller();
		index != k_no_controller;
		index = next_controller(index))
	{
		if ((user_interface_controller_is_player_profile_valid(index) ||
			user_interface_being_driven_by_specific_controller_not_any_controller(index)) &&
			!input_has_gamepad(index))
		{
			close_dialog = false;
			break;
		}
	}

	if (close_dialog && game_is_campaign())
	{
		game_time_set_paused(false);
	}

	return close_dialog;
}

static bool controller_removed_update_callback(c_screen_error_dialog *dialog, e_ui_error error)
{
	bool result = false;

	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		if ((user_interface_controller_is_player_profile_valid(controller_index) ||
			user_interface_being_driven_by_specific_controller_not_any_controller(controller_index)) &&
			!input_has_gamepad(controller_index))
		{
			e_ui_error controller_error = _ui_error_controller1_removed;

			switch (controller_index)
			{
			case _controller0:
				controller_error = _ui_error_controller1_removed;
				break;
			case _controller1:
				controller_error = _ui_error_controller2_removed;
				break;
			case _controller2:
				controller_error = _ui_error_controller3_removed;
				break;
			case _controller3:
				controller_error = _ui_error_controller4_removed;
				break;
			default:
				match_unreachable(THIS_FILE, 2702);
				break;
			}

			dialog->set_error(controller_error, _error_display_data_reason_ok);
			dialog->set_driving_controllers_recursive((short)FLAG(controller_index));
		}
	}

	if (game_is_campaign())
	{
		game_time_set_paused(true);
	}

	return result;
}

static void user_interface_controller_detached(e_controller_index controller_index)
{
	if ((user_interface_controller_is_player_profile_valid(controller_index) ||
		user_interface_being_driven_by_specific_controller_not_any_controller(controller_index)) &&
		!user_interface_automation_is_active())
	{
		g_user_interface_controller_globals.controller_disconnected[controller_index] = true;
	}
	else
	{
		g_user_interface_controller_globals.controller_disconnected[controller_index] = false;
	}
}

static void user_interface_controller_attached(e_controller_index controller_index)
{
	g_user_interface_controller_globals.controller_disconnected[controller_index] = false;
}
