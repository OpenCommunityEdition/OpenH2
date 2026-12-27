/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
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
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_controller.cpp"

enum
{
	k_maximum_queued_events = 4,
	k_maximum_clans_per_user = 8,
	k_maximum_clan_members = 100,
	k_look_sensitivity_min = 1,
	k_look_sensitivity_max = 10,
	k_stick_tab_threshold = 0x7332,
	k_stick_tab_delay_ms = 250,
	k_dpad_tab_delay_ms = 250
};

enum e_user_interface_controller_flags
{
	_user_interface_controller_connected_bit = 0,
	_user_interface_controller_memory_unit_a_bit,
	_user_interface_controller_memory_unit_b_bit,
	_user_interface_controller_voice_connected_bit,
	_user_interface_controller_profile_valid_bit,
	_user_interface_controller_xbox_live_signed_in_bit,
	_user_interface_controller_profile_dirty_bit,
	k_number_of_user_interface_controller_flags
};

/* ---------- macros */

#ifdef _XBOX
#define ONLINE_USER_VALID(user) ((user).xuid.userid != 0 && (user).szGamertag[0] != '\0')
#else
#define ONLINE_USER_VALID(user) false
#endif

/* ---------- types */

struct s_user_interface_controller
{
	unsigned long flags;
	long user_index;
	s_player_identifier user_identifier;
	long unknown14;
	s_player_profile player_profile;
	long profile_index;
	long desired_team_index;
	user_interface_controller_handicap handicap;
	e_bungienet_user bungienet_user;
	c_controller_sign_in_setup sign_in_setup;
	bool griefer;
	bool notification_pending;
	_XONLINE_USER online_user;
	s_online_clan clan;
	s_clan_member clan_member;
	long clan_enumeration_task_index;
	long clan_member_enumeration_task_index;
	wchar_t display_name[k_maximum_player_profile_name_length];
	s_halo_state_data_wire halo_state_wire;
	unsigned long online_presence_flags;
	bool online_session_id_valid;
	bool online_status_dirty;
	s_transport_secure_identifier online_session_id;
};

struct s_user_interface_controller_globals
{
	s_user_interface_controller controllers[k_number_of_controllers];
	s_event_record queued_events[k_maximum_queued_events];
	bool controller_disconnected[k_number_of_controllers];
	bool suppress_events;
};

/* ---------- prototypes */

s_user_interface_controller *user_interface_controller_get(e_controller_index controller_index);
s_user_interface_controller *user_interface_controller_try_and_get(e_controller_index controller_index);
void user_interface_controller_disconnected_update(void);
static void user_interface_controller_update_online_status(e_controller_index controller_index);
static void user_interface_controller_fix_display_name(e_controller_index controller_index);
static void user_interface_controller_detached(e_controller_index controller_index);
static void user_interface_controller_attached(e_controller_index controller_index);
static void event_manager_update(unsigned long now);
bool dpad_button_tabbed(byte button_frames, unsigned short button_msec);
static void event_manager_tab(e_controller_index controller_index, point2d const *vector, unsigned long now, e_controller_component component);
static void event_manager_button_pressed(e_controller_index controller_index, byte button);
static void set_local_player_controls_from_player_profile(e_controller_index controller_index);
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

static bool g_controller_tabbing[k_number_of_controllers];
static point2d g_previous_tab_vector[k_number_of_controllers];
static unsigned long g_previous_tab_time[k_number_of_controllers];
static s_user_interface_controller_globals g_user_interface_controller_globals;

/* ---------- code */

void user_interface_controller_initialize(void)
{
	e_controller_index controller_index;
	s_user_interface_controller *controller;

	csmemset(&g_user_interface_controller_globals, 0, sizeof(g_user_interface_controller_globals));

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		controller = user_interface_controller_get(controller_index);
		controller->user_index = NONE;
		controller->clan_enumeration_task_index = NONE;
		controller->clan_member_enumeration_task_index = NONE;
		online_mutelist_initialize(controller_index);
		user_interface_controller_reset(controller_index);
	}

	g_user_interface_controller_globals.suppress_events = false;
}

inline s_user_interface_controller *user_interface_controller_get(e_controller_index controller_index)
{
	match_vassert(THIS_FILE, 195, controller_index >= 0 && controller_index < k_number_of_controllers, "invalid controller index!");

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

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) && controller->profile_index != NONE)
		{
			controller->profile_index = saved_game_files_refresh_tracked_saved_game(controller->profile_index);
		}
	}

	saved_game_files_dirty_tracked_files();
}

void user_interface_queue_event(s_event_record *event)
{
	unsigned long index;

	match_assert(THIS_FILE, 276, event!=NULL);
	match_vassert(THIS_FILE, 277, event->type == _event_type_automation, "only automation events can be queued");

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
	e_memory_unit memory_unit_indices[k_number_of_controllers * 2] =
	{
		_memory_unit_controller0_top,
		_memory_unit_controller0_bottom,
		_memory_unit_controller1_top,
		_memory_unit_controller1_bottom,
		_memory_unit_controller2_top,
		_memory_unit_controller2_bottom,
		_memory_unit_controller3_top,
		_memory_unit_controller3_bottom
	};
	unsigned long now = user_interface_milliseconds();
	unsigned long index;
	e_controller_index controller_index;

	if (g_user_interface_controller_globals.queued_events[0].type != _event_type_none)
	{
		user_interface_process_one_event(&g_user_interface_controller_globals.queued_events[0]);

		for (index = 1; index < k_maximum_queued_events; index++)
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

	for (controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		bool update_network_properties = false;
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);
		bool has_gamepad = input_has_gamepad(controller_index);

		if (!has_gamepad)
		{
			user_interface_controller_detached(controller_index);
		}
		else if (has_gamepad)
		{
			user_interface_controller_attached(controller_index);
		}

		SET_BIT(controller->flags, _user_interface_controller_connected_bit, has_gamepad);

		if (has_gamepad)
		{
			char drive_letter;

			SET_BIT(controller->flags, _user_interface_controller_memory_unit_a_bit, input_gamepad_has_memory_unit(memory_unit_indices[controller_index * 2], &drive_letter));
			SET_BIT(controller->flags, _user_interface_controller_memory_unit_b_bit, input_gamepad_has_memory_unit(memory_unit_indices[controller_index * 2 + 1], &drive_letter));
			SET_BIT(controller->flags, _user_interface_controller_voice_connected_bit, voice_device_is_connected(controller_index));
		}
		else
		{
			SET_BIT(controller->flags, _user_interface_controller_memory_unit_a_bit, false);
			SET_BIT(controller->flags, _user_interface_controller_memory_unit_b_bit, false);
			SET_BIT(controller->flags, _user_interface_controller_voice_connected_bit, false);
		}

		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			user_interface_controller_update_online_status(controller_index);
		}

		if (controller->clan_enumeration_task_index != NONE)
		{
			e_online_task_status status = online_task_get_status(controller->clan_enumeration_task_index);
			bool const dispose_task = status != _online_task_in_progress;

			switch (status)
			{
			case _online_task_partial_results_available:
			case _online_task_complete_success:
				{
					e_online_task_type task_type = online_task_get_type(controller->clan_enumeration_task_index);
					long clan_count = k_maximum_clans_per_user;
					s_xuid clan_identifiers[k_maximum_clans_per_user];

					match_assert(THIS_FILE, 407, task_type==_online_task_clans_enumerate);
					online_clan_enumerate_for_user(controller->clan_enumeration_task_index, &clan_count, clan_identifiers);

					if (clan_count > 0)
					{
						online_clan_get_details(controller->clan_enumeration_task_index, clan_identifiers, &controller->clan);
						update_network_properties = true;
						console_printf("controller #%d has a clan", controller_index);
						match_assert(THIS_FILE, 417, controller->clan_member_enumeration_task_index==NONE);
						controller->clan_member_enumeration_task_index = online_clan_members_get(controller_index, clan_identifiers);
					}
					else
					{
						console_printf("controller #%d does not have a clan", controller_index);
					}
				}
				break;
			}

			if (dispose_task)
			{
				online_task_dispose(controller->clan_enumeration_task_index);
				controller->clan_enumeration_task_index = NONE;
			}
		}

		if (controller->clan_member_enumeration_task_index != NONE)
		{
			e_online_task_status status = online_task_get_status(controller->clan_member_enumeration_task_index);
			bool dispose_task = (status == _online_task_in_progress || status == _online_task_partial_results_available) ? false : true;

			switch (status)
			{
			case _online_task_complete_success:
				{
					e_online_task_type task_type = online_task_get_type(controller->clan_member_enumeration_task_index);
					long member_count = k_maximum_clan_members;
					s_xuid const *online_user_xuid = online_user_get_xuid(&controller->online_user);
					s_xuid member_identifiers[k_maximum_clan_members];

					match_assert(THIS_FILE, 454, task_type==_online_task_clan_members_enumerate);
					online_clan_members_enumerate(controller->clan_member_enumeration_task_index, &member_count, member_identifiers);

					for (long member_index = 0; member_index < member_count; member_index++)
					{
						if (online_users_are_identical(&member_identifiers[member_index], online_user_xuid, false))
						{
							online_clan_member_get_details(controller->clan_member_enumeration_task_index, online_user_xuid, &controller->clan_member);
							break;
						}
					}
				}
				break;
			}

			if (dispose_task)
			{
				online_task_dispose(controller->clan_member_enumeration_task_index);
				controller->clan_member_enumeration_task_index = NONE;
			}
		}

		if (update_network_properties)
		{
			user_interface_controller_update_network_properties(controller_index);
		}
	}

	user_interface_controller_disconnected_update();
}

void user_interface_controller_event_manager_suppress(bool suppress)
{
	g_user_interface_controller_globals.suppress_events = suppress;
}

bool user_interface_controller_connected(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 502, controller_index>=0 && controller_index<k_number_of_controllers);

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

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index) &&
			!user_interface_controller_xbox_live_is_guest_account(controller_index))
		{
			count++;
		}
	}

	return count;
}

bool user_interface_controller_disconnected_dialog_is_present(void)
{
	bool result = false;

	result = result || user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller1_removed);
	result = result || user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller2_removed);
	result = result || user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller3_removed);
	result = result || user_interface_dialog_error_active(_user_interface_channel_hardware_error, _console_window, _ui_error_controller4_removed);

	return result;
}

void user_interface_controller_disconnected_update(void)
{
	for (unsigned long index = 0; index < k_number_of_controllers; index++)
	{
		if (g_user_interface_controller_globals.controller_disconnected[index])
		{
			if (!user_interface_controller_disconnected_dialog_is_present() && user_interface_error_display_allowed())
			{
				e_ui_error error = _ui_error_unknown;

				switch (index)
				{
				case _controller0:
					error = _ui_error_controller1_removed;
					break;
				case _controller1:
					error = _ui_error_controller2_removed;
					break;
				case _controller2:
					error = _ui_error_controller3_removed;
					break;
				case _controller3:
					error = _ui_error_controller4_removed;
					break;
				default:
					match_unreachable(THIS_FILE, 630);
					break;
				}

				display_error_dialog_ok(
					_user_interface_channel_hardware_error,
					error,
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

e_controller_index user_interface_controller_get_first_signed_in_controller(e_signed_in_controller_option option)
{
	e_controller_index result = k_no_controller;

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		bool is_guest = false;

		if (option == _signed_in_controller_option_non_guest)
		{
			is_guest = user_interface_controller_xbox_live_is_guest_account(controller_index);
		}

		if (user_interface_controller_is_player_profile_valid(controller_index) && !is_guest)
		{
			result = controller_index;
			break;
		}
	}

	return result;
}

e_controller_index user_interface_controller_get_primary_xbox_live_controller_signed_in(_XONLINE_USER *logged_on_users)
{
	match_assert(THIS_FILE, 692, logged_on_users);

	e_controller_index result = k_no_controller;

#ifdef _XBOX
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (ONLINE_USER_VALID(logged_on_users[controller_index]) && logged_on_users[controller_index].hr >= 0)
		{
			bool is_guest = user_interface_controller_xbox_live_is_guest_account(controller_index);

			if (!is_guest)
			{
				result = controller_index;
				break;
			}
		}
	}
#endif

	return result;
}

e_controller_index user_interface_get_solo_campaign_player_controller_index(void)
{
	e_controller_index result = k_no_controller;
	long signed_in_count = 0;

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

void user_interface_controller_set_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
	bool profile_changed = !(TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit) && controller->profile_index == profile_index);

	match_assert(THIS_FILE, 770, profile!=NULL);

	if (!TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: UI-CONTROLLER-SIGNIN %d %ls", controller_index, profile->name));

		player_identifier_build_fake(&controller->user_identifier, controller_index);
		match_assert(THIS_FILE, 780, controller->user_index==NONE);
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

	set_local_player_controls_from_player_profile(controller_index);
	user_interface_controller_fix_display_name(controller_index);

	if (profile_changed && controller->profile_index != NONE)
	{
		saved_game_files_add_tracked_saved_game(controller->profile_index);
	}

	voice_set_voice_mask(controller_index, profile->voice_mask);
	voice_set_controller_output_preference(controller_index, profile->voice_output_setting);
}

void user_interface_controller_set_player_profile_force_dirty(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	user_interface_controller_set_player_profile(controller_index, profile, profile_index);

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

	match_assert(THIS_FILE, 853, profile!=NULL);
	match_assert(THIS_FILE, 854, profile_index!=NULL);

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
	match_assert(THIS_FILE, 894, profile);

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
			user_interface_controller_set_player_profile(controller_index, profile, profile_index);
			SET_BIT(controller->flags, _user_interface_controller_profile_dirty_bit, true);
		}
	}
}

void user_interface_controller_update_and_save_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index)
{
	match_assert(THIS_FILE, 922, profile);

	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit))
	{
		match_assert(THIS_FILE, 928, profile!=&controller->player_profile);

		if (TEST_BIT(controller->flags, _user_interface_controller_profile_dirty_bit) ||
			csmemcmp(&controller->player_profile, profile, sizeof(s_player_profile)) != 0)
		{
			user_interface_controller_set_player_profile(controller_index, profile, profile_index);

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

	match_assert(THIS_FILE, 958, desired_team_index==NONE || (desired_team_index>=0 && desired_team_index<k_maximum_teams));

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

	match_assert(THIS_FILE, 985, IN_RANGE(handicap, _user_interface_controller_handicap_none, _user_interface_controller_handicap_severe));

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

	match_assert(THIS_FILE, 1022, IN_RANGE(bungienet_user, _bungienet_user_unknown, _bungienet_user_super_user));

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

bool user_interface_controller_get_notification_pending(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->notification_pending;
}

void user_interface_controller_set_notification_pending(e_controller_index controller_index, bool notification_pending)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	controller->notification_pending = notification_pending;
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

		player_configuration_initialize(player_data);

		if (!valid_user_index || !network_session_interface_get_local_user_properties(controller->user_index, &old_controller_index, player_data, &player_voice_settings))
		{
			player_configuration_initialize(player_data);
		}

		ustrnzcpy(player_data->name, controller->display_name, k_maximum_player_profile_name_length);
		player_data->appearance = controller->player_profile.appearance;

#ifdef _XBOX
		if (controller->clan.xuid.userid != 0)
		{
			csmemcpy(&player_data->clan, &controller->clan.xuid, sizeof(s_clan_identifier));
			csmemcpy(player_data->clan_name, controller->clan.data.name, sizeof(player_data->clan_name));
			match_assert(THIS_FILE, 1144, clan_identifier_is_valid(&player_data->clan));
		}
		else
#endif
		{
			clan_identifier_invalidate(&player_data->clan);
			csmemset(player_data->clan_name, 0, sizeof(player_data->clan_name));
		}

		player_data->handicap_level = (byte)controller->handicap;
		player_data->is_griefer = controller->griefer;
		player_data->bungienet_user_role = (byte)controller->bungienet_user;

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
		unsigned long player_voice_settings = 0;
		s_player_identifier controller_user_identifier;
		s_player_identifier network_user_identifier;
		s_player_configuration player_data;

		user_interface_controller_get_player_configuration(controller_index, &controller_user_identifier, &player_data);
		network_session_interface_get_local_user_identifier(controller_interface->user_index, &network_user_identifier);
		player_voice_settings = voice_get_controller_settings(controller_index);

		match_assert(THIS_FILE, 1156, memcmp(&controller_user_identifier, &network_user_identifier, sizeof(s_player_identifier))==0);

		network_session_interface_set_local_user_properties(controller_interface->user_index, controller_index, &player_data, player_voice_settings);
	}
}

void user_interface_controller_set_xbox_live_account(e_controller_index controller_index, _XONLINE_USER *account)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 1171, account!=NULL);
	match_assert(THIS_FILE, 1172, ONLINE_USER_VALID(*account));
	match_vassert(THIS_FILE, 1174, TEST_BIT(controller->flags, _user_interface_controller_profile_valid_bit), "player profile must be chosen prior to selecting gamertag");

	bool is_guest = online_xuid_is_guest_account(online_user_get_xuid(account));

	csmemcpy(&controller->online_user, account, sizeof(_XONLINE_USER));
	user_interface_controller_fix_display_name(controller_index);

	if (controller->user_index == NONE)
	{
		controller->user_index = network_session_interface_add_local_user(&controller->user_identifier);
	}

	{
		s_xuid const *new_xuid = online_user_get_xuid(&controller->online_user);

		match_assert(THIS_FILE, 1230, sizeof(*new_xuid)==sizeof(controller->user_identifier));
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

	match_assert(THIS_FILE, 1212, account!=NULL);
	csmemcpy(account, &controller->online_user, sizeof(_XONLINE_USER));
}

bool user_interface_controller_clan_search_in_progress(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return controller->clan_enumeration_task_index != NONE || controller->clan_member_enumeration_task_index != NONE;
}

bool user_interface_controller_get_xbox_live_clan(e_controller_index controller_index, s_online_clan *clan)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
#ifdef _XBOX
	bool has_clan = controller->clan.xuid.userid != 0;
#else
	bool has_clan = false;
#endif

	match_assert(THIS_FILE, 1236, clan!=NULL);

	if (has_clan)
	{
		csmemcpy(clan, &controller->clan, sizeof(s_online_clan));
	}
	else
	{
		csmemset(clan, 0, sizeof(s_online_clan));
	}

	return has_clan;
}

bool user_interface_controller_get_xbox_live_clan_member_data(e_controller_index controller_index, s_clan_member *member_data)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
#ifdef _XBOX
	bool has_clan = controller->clan.xuid.userid != 0;
#else
	bool has_clan = false;
#endif

	match_assert(THIS_FILE, 1257, member_data!=NULL);

	if (has_clan)
	{
		csmemcpy(member_data, &controller->clan_member, sizeof(s_clan_member));
	}
	else
	{
		csmemset(member_data, 0, sizeof(s_clan_member));
	}

	return has_clan;
}

void user_interface_controller_force_update_clan_data(e_controller_index controller_index)
{
	user_interface_controller_initiate_search_for_clan(controller_index);
}

void user_interface_controller_set_last_used_gamertag(e_controller_index controller_index, char const gamertag[XONLINE_GAMERTAG_SIZE])
{
	match_assert(THIS_FILE, 1283, gamertag!=NULL);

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
	match_assert(THIS_FILE, 1318, gamertag!=NULL);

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

bool user_interface_controller_xbox_live_is_guest_account(e_controller_index controller_index)
{
	s_user_interface_controller *controller_interface = user_interface_controller_get(controller_index);

	return online_xuid_is_guest_account(online_user_get_xuid(&controller_interface->online_user));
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
		if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
			!user_interface_controller_xbox_live_is_guest_account(controller_index))
		{
			master_live_account_count = master_live_account_count + 1;
		}
	}

	return master_live_account_count;
}

short user_interface_controller_get_signed_in_guest_count(e_controller_index controller_index)
{
	short count = 0;
	bool is_guest = user_interface_controller_xbox_live_is_guest_account(controller_index);

	if (!is_guest)
	{
		for (e_controller_index other_controller = first_controller();
			other_controller != k_no_controller;
			other_controller = next_controller(other_controller))
		{
			if (other_controller != controller_index && user_interface_controller_xbox_live_account_signed_in(other_controller))
			{
				s_user_interface_controller *host_controller = user_interface_controller_get(controller_index);
				s_user_interface_controller *guest_controller = user_interface_controller_get(other_controller);
				s_xuid const *host_xuid = online_user_get_xuid(&host_controller->online_user);
				s_xuid const *guest_xuid = online_user_get_xuid(&guest_controller->online_user);

				if (host_xuid && guest_xuid && host_xuid->userid == guest_xuid->userid)
				{
					count = count + 1;
				}
			}
		}
	}

	return count;
}

void user_interface_controller_reset_all_guests_of_controller(e_controller_index controller_index)
{
	if (!user_interface_controller_xbox_live_is_guest_account(controller_index))
	{
		for (e_controller_index other_controller = user_interface_controller_get_next_controller(k_no_controller);
			other_controller != k_no_controller;
			other_controller = user_interface_controller_get_next_controller(other_controller))
		{
			if (other_controller != controller_index && user_interface_controller_xbox_live_account_signed_in(other_controller))
			{
				s_user_interface_controller *host_controller = user_interface_controller_get(controller_index);
				s_user_interface_controller *guest_controller = user_interface_controller_get(other_controller);
				s_xuid const *host_xuid = online_user_get_xuid(&host_controller->online_user);
				s_xuid const *guest_xuid = online_user_get_xuid(&guest_controller->online_user);

				if (host_xuid && guest_xuid && host_xuid->userid == guest_xuid->userid)
				{
					user_interface_controller_reset(other_controller);
				}
			}
		}
	}
}

short user_interface_controller_get_signed_in_controllers_mask(void)
{
	short controller_mask = 0;

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

		enabled = controller->player_profile.controller_settings.flags.test(_controller_settings_flag_autolevel);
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
		user_interface_controller_xbox_live_account_signed_in(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		gamertag = online_user_get_gamertag(&controller->online_user);
	}

	return gamertag;
}

e_network_game_hopper user_interface_get_player_last_used_hopper(e_controller_index controller_index)
{
	e_network_game_hopper hopper = _network_game_hopper_none;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		hopper = controller->player_profile.last_used_hopper;
	}

	return hopper;
}

void user_interface_set_player_last_used_hopper(e_controller_index controller_index, e_network_game_hopper hopper_identifier)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
		profile.last_used_hopper = hopper_identifier;
		user_interface_controller_update_player_profile(controller_index, &profile, profile_index);
	}
}

void user_interface_controller_update_current_player_state(e_controller_index controller_index, e_mgs_player_state player_state, e_game_state game_state, e_party_state party_state, short elapsed_time, short remaining_time)
{
	if (user_interface_controller_xbox_live_account_signed_in(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);
		s_halo_state_data halo_state_data;
		s_halo_state_data_wire halo_state_wire;

		csmemset(&halo_state_data, 0, sizeof(halo_state_data));
		halo_state_data.player_state = player_state;
		halo_state_data.elapsed_time = elapsed_time;
		halo_state_data.remaining_time = remaining_time;
		halo_state_data.game_state = game_state;
		halo_state_data.party_state = party_state;

		online_set_mgs_title_friend_state_data(&halo_state_wire, &halo_state_data);

		if (csmemcmp(&controller->halo_state_wire, &halo_state_wire, sizeof(halo_state_wire)) != 0)
		{
			csmemcpy(&controller->halo_state_wire, &halo_state_wire, sizeof(halo_state_wire));
			controller->online_status_dirty = true;
		}
	}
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
		match_assert(THIS_FILE, 1776, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count-1));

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
	match_assert(THIS_FILE, 1849, out_map_id);
	match_assert(THIS_FILE, 1850, out_difficulty);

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
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		gamepad_input_preferences preferences;

		input_abstraction_get_controller_preferences(controller_index, &preferences);
		preferences.invert_look = true;
		input_abstraction_set_controller_preferences(controller_index, &preferences);
	}
}

void user_interface_controller_hack_look_speed_all_controllers(short look_speed)
{
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		gamepad_input_preferences preferences;

		input_abstraction_get_controller_preferences(controller_index, &preferences);
		/* an original bug: this changes the parameter, so every further controller gets a look speed that is one lower */
		look_speed = (short)(PIN(look_speed, k_look_sensitivity_min, k_look_sensitivity_max) - 1);
		preferences.pitch_rate = k_look_pitch_speeds[look_speed];
		preferences.yaw_rate = k_look_yaw_speeds[look_speed];
		input_abstraction_set_controller_preferences(controller_index, &preferences);
	}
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
		match_assert(THIS_FILE, 1986, !user_interface_controller_is_player_profile_valid(controller_index));

		c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) =
			offer_gamertag_signin ?
				&c_screen_single_player_profile_select::load_with_gamertag_offer :
				&c_screen_single_player_profile_select::load_without_gamertag_offer;
		c_screen_widget *screen = load_console_dialog((short)FLAG(controller_index), load_function);

		match_assert(THIS_FILE, 1994, screen!=NULL);
	}
}

void user_interface_controller_sign_in_profile(e_controller_index controller_index, long profile_index)
{
	bool offer_gamertag = online_connection_established() ||
		(transport_available() && user_interface_controller_get_signed_in_controller_count() == 0);
	c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(controller_index);
	s_player_profile profile;

	player_profile_get(profile_index, &profile);
	sign_in_setup->begin(controller_index);
	sign_in_setup->set_player_profile(profile_index);
	global_preferences_set_last_used_player_profile(controller_index, profile.name);

	if (offer_gamertag)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize_with_flags(
			FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
			(short)FLAG(controller_index),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			&c_screen_gamertag_select::load);
		parameters.load();
	}
	else
	{
		sign_in_setup->sign_in(NULL);
	}
}

void user_interface_controller_sign_out_all(void)
{
	e_controller_index controller_index;

	online_logout();

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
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
	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		if (!user_interface_controller_xbox_live_account_signed_in(controller))
		{
			user_interface_controller_reset(controller);
		}
	}
}

c_controller_sign_in_setup *user_interface_controller_get_sign_in_setup(e_controller_index controller_index)
{
	return &user_interface_controller_get(controller_index)->sign_in_setup;
}

bool user_interface_controller_voice_allowed(e_controller_index controller_index)
{
	bool allowed = false;

	match_assert(THIS_FILE, 2089, IN_RANGE(controller_index, 0, k_number_of_controllers-1));

#ifdef _XBOX
	_XONLINE_USER *user = NULL;

	if (user_interface_is_active_mode_system_link())
	{
		allowed = true;
	}
	else
	{
		_XONLINE_USER users[k_number_of_controllers];

		online_get_logged_on_users(users);
		user = &users[controller_index];
		allowed = online_user_is_valid(user) &&
			!online_xuid_is_guest(online_user_get_xuid(user)) &&
			!((bool)TEST_MASK(user->xuid.user_flags, XONLINE_USER_VOICE_NOT_ALLOWED));
	}
#endif

	return allowed;
}

void user_interface_controller_initiate_search_for_clan(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (controller->clan_enumeration_task_index != NONE)
	{
		online_task_dispose(controller->clan_enumeration_task_index);
		controller->clan_enumeration_task_index = NONE;
	}

	if (controller->clan_member_enumeration_task_index != NONE)
	{
		online_task_dispose(controller->clan_member_enumeration_task_index);
		controller->clan_member_enumeration_task_index = NONE;
	}

	csmemset(&controller->clan, 0, sizeof(s_online_clan));
	csmemset(&controller->clan_member, 0, sizeof(s_clan_member));

	if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
		!user_interface_controller_xbox_live_is_guest_account(controller_index))
	{
		controller->clan_enumeration_task_index = online_user_get_clans(controller_index, online_user_get_xuid(&controller->online_user));
	}
}

static void event_manager_update(unsigned long now)
{
#ifdef _XBOX
	for (e_controller_index controller_index = first_controller();
		controller_index != k_no_controller;
		controller_index = next_controller(controller_index))
	{
		bool event_was_processed = false;

		if (input_has_gamepad(controller_index))
		{
			gamepad_state const *state = input_get_gamepad_state(controller_index);

			if (state)
			{
				e_controller_component component = _controller_component_stick_left_thumb;
				point2d vector = { 0 };

				event_was_processed = true;

				if (state->button_frames[_gamepad_analog_button_a] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_a);
				}
				else if (state->button_frames[_gamepad_analog_button_b] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_b);
				}
				else if (state->button_frames[_gamepad_analog_button_x] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_x);
				}
				else if (state->button_frames[_gamepad_analog_button_y] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_y);
				}
				else if (state->button_frames[_gamepad_analog_button_black] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_black);
				}
				else if (state->button_frames[_gamepad_analog_button_white] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_white);
				}
				else if (state->button_frames[_gamepad_binary_button_start] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_start);
				}
				else if (state->button_frames[_gamepad_binary_button_back] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_back);
				}
				else if (state->button_frames[_gamepad_analog_button_left_trigger] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_left_trigger);
				}
				else if (state->button_frames[_gamepad_analog_button_right_trigger] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_right_trigger);
				}
				else if (state->button_frames[_gamepad_binary_button_left_thumb] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_left_thumb);
				}
				else if (state->button_frames[_gamepad_binary_button_right_thumb] == 1)
				{
					event_manager_button_pressed(controller_index, _controller_component_button_right_thumb);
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
						else if (dpad_button_tabbed(state->button_frames[_gamepad_binary_button_dpad_down], state->button_msec[_gamepad_binary_button_dpad_down]))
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
						event_manager_tab(controller_index, &vector, now, component);
						g_controller_tabbing[controller_index] = true;
					}
					else if (g_controller_tabbing[controller_index])
					{
						match_assert(THIS_FILE, 2318, vector.x==0);
						match_assert(THIS_FILE, 2319, vector.y==0);
						event_manager_tab(controller_index, &vector, now, component);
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
#else
	/* the keyboard stands in for a gamepad */
	if (g_simulated_controller_index >= 0 && g_simulated_controller_index < k_number_of_controllers)
	{
		e_controller_index controller_index = (e_controller_index)g_simulated_controller_index;
		point2d vector;

		vector.x = (input_key_frames_down(_key_right_arrow) > 0) - (input_key_frames_down(_key_left_arrow) > 0);
		vector.y = -(input_key_frames_down(_key_down_arrow) > 0) + (input_key_frames_down(_key_up_arrow) > 0);

		if (vector.x != 0 || vector.y != 0)
		{
			vector.x *= SHORT_MAX;
			vector.y *= SHORT_MAX;
			event_manager_tab(controller_index, &vector, now, _controller_component_stick_left_thumb);
		}

		if (input_key_frames_down(_key_a) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_a);
		}

		if (input_key_frames_down(_key_b) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_b);
		}

		if (input_key_frames_down(_key_x) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_x);
		}

		if (input_key_frames_down(_key_y) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_y);
		}

		if (input_key_frames_down(_key_return) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_start);
		}

		if (input_key_frames_down(_key_f6) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_back);
		}
	}
#endif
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

static void event_manager_tab(e_controller_index controller_index, point2d const *vector, unsigned long now, e_controller_component component)
{
	match_assert(THIS_FILE, 2335, controller_index<k_number_of_controllers);

	if (vector->x == 0 && vector->y == 0)
	{
		g_previous_tab_time[controller_index] = 0;
	}
	else if (
		(ABS(vector->x) >= k_stick_tab_threshold && ABS(g_previous_tab_vector[controller_index].x) < k_stick_tab_threshold) ||
		(ABS(vector->y) >= k_stick_tab_threshold && ABS(g_previous_tab_vector[controller_index].y) < k_stick_tab_threshold) ||
		(now - g_previous_tab_time[controller_index] >= k_stick_tab_delay_ms))
	{
		s_event_record event;

		event.controller = controller_index;
		event.component = component;
		event.event_value = NONE;

		if (ABS(vector->x) >= k_stick_tab_threshold)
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
			g_previous_tab_time[controller_index] = now;
		}
		else if (ABS(vector->y) >= k_stick_tab_threshold)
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
			g_previous_tab_time[controller_index] = now;
		}
	}

	g_previous_tab_vector[controller_index] = *vector;
}

static void event_manager_button_pressed(e_controller_index controller_index, byte button)
{
	s_event_record event;

	event.type = _event_type_button_press;
	event.controller = controller_index;

	switch (button)
	{
	case _controller_component_button_a:
		event.component = _controller_component_button_a;
		break;
	case _controller_component_button_b:
		event.component = _controller_component_button_b;
		break;
	case _controller_component_button_x:
		event.component = _controller_component_button_x;
		break;
	case _controller_component_button_y:
		event.component = _controller_component_button_y;
		break;
	case _controller_component_button_black:
		event.component = _controller_component_button_black;
		break;
	case _controller_component_button_white:
		event.component = _controller_component_button_white;
		break;
	case _controller_component_button_left_trigger:
		event.component = _controller_component_button_left_trigger;
		break;
	case _controller_component_button_right_trigger:
		event.component = _controller_component_button_right_trigger;
		break;
	case _controller_component_button_start:
		event.component = _controller_component_button_start;
		break;
	case _controller_component_button_back:
		event.component = _controller_component_button_back;
		break;
	case _controller_component_button_left_thumb:
		event.component = _controller_component_button_left_thumb;
		break;
	case _controller_component_button_right_thumb:
		event.component = _controller_component_button_right_thumb;
		break;
	default:
		match_unreachable(THIS_FILE, 2403);
		break;
	}

	event.event_value = 0xff;
	user_interface_process_one_event(&event);
}

static void set_local_player_controls_from_player_profile(e_controller_index controller_index)
{
	s_controller_settings *controller_settings = &g_user_interface_controller_globals.controllers[controller_index].player_profile.controller_settings;
	gamepad_input_preferences gamepad_preferences;

	input_abstraction_get_default_preferences(&gamepad_preferences);

	short pitch_speed_index = (short)(PIN(controller_settings->look_sensitivity, k_look_sensitivity_min, k_look_sensitivity_max) - 1);
	short yaw_speed_index = (short)(PIN(controller_settings->look_sensitivity, k_look_sensitivity_min, k_look_sensitivity_max) - 1);

	gamepad_preferences.pitch_rate = k_look_pitch_speeds[pitch_speed_index];
	gamepad_preferences.yaw_rate = k_look_yaw_speeds[yaw_speed_index];
	gamepad_preferences.joystick_controls = (short)PIN(controller_settings->joystick_preset, 0, k_number_of_joystick_presets - 1);

	switch (controller_settings->button_preset)
	{
	case _button_preset_south_paw:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_left_trigger;
		break;
	case _button_preset_boxer:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_b;
		break;
	case _button_preset_green_thumb:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_binary_button_right_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_analog_button_b;
		break;
	}

	gamepad_preferences.invert_look = controller_settings->flags.test(_controller_settings_flag_invert_look);
	gamepad_preferences.invert_aircraft_control = controller_settings->flags.test(_controller_settings_flag_flight_invert_look);

	input_abstraction_set_controller_preferences(controller_index, &gamepad_preferences);
}

void user_interface_controller_task_reset(e_controller_index controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	if (controller)
	{
		if (controller->clan_enumeration_task_index != NONE)
		{
			online_task_dispose(controller->clan_enumeration_task_index);
			controller->clan_enumeration_task_index = NONE;
		}

		if (controller->clan_member_enumeration_task_index != NONE)
		{
			online_task_dispose(controller->clan_member_enumeration_task_index);
			controller->clan_member_enumeration_task_index = NONE;
		}
	}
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
	controller_interface->unknown14 = NONE;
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
	controller->notification_pending = false;
	csmemset(&controller->online_user, 0, sizeof(_XONLINE_USER));
	csmemset(&controller->clan, 0, sizeof(s_online_clan));
	csmemset(&controller->clan_member, 0, sizeof(s_clan_member));
	user_interface_controller_task_reset(controller_index);
	controller->online_status_dirty = false;
	csmemset(&controller->halo_state_wire, 0, sizeof(s_halo_state_data_wire));
	controller->online_session_id_valid = false;
	csmemset(&controller->online_session_id, 0, sizeof(s_transport_secure_identifier));
	csmemcpy(controller->display_name, controller->player_profile.name, sizeof(controller->display_name));
}

void user_interface_controller_save_pending_player_profile_changes_blocking(void)
{
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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
	match_assert(THIS_FILE, 2565, work_pool);

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

	if (user_interface_controller_xbox_live_account_signed_in(controller_index))
	{
		bool is_guest = online_xuid_is_guest_account(online_user_get_xuid(&controller->online_user));

		if (is_guest)
		{
			short guest_number = online_xuid_get_guest_account_number(online_user_get_xuid(&controller->online_user));
			c_static_wchar_string<256> format;

			user_interface_global_string_get(_string_id_guest_of_ascii_gamertag_unicode_format_string, &format);
			usnzprintf(
				controller->display_name,
				k_maximum_player_profile_name_length,
				format,
				guest_number,
				online_user_get_gamertag(&controller->online_user));
		}
		else
		{
			wchar_t const *format = L"%hs";

			usnzprintf(
				controller->display_name,
				k_maximum_player_profile_name_length,
				format,
				online_user_get_gamertag(&controller->online_user));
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

static void user_interface_controller_update_online_status(e_controller_index controller_index)
{
	bool is_guest = user_interface_controller_xbox_live_is_guest_account(controller_index);

	if (!is_guest && online_connection_established())
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);
#ifdef _XBOX
		s_transport_secure_identifier const *current_gateway = user_interface_game_settings_get_session_gateway();
		unsigned long status_flags = controller->player_profile.appear_offline ? 0 : XONLINE_FRIENDSTATE_FLAG_ONLINE;

		if (!current_gateway)
		{
			if (controller->online_session_id_valid)
			{
				csmemset(&controller->online_session_id, 0, sizeof(s_transport_secure_identifier));
				controller->online_session_id_valid = false;
				controller->online_status_dirty = true;
			}
		}
		else
		{
			if (!controller->online_session_id_valid ||
				csmemcmp(&controller->online_session_id, current_gateway, sizeof(s_transport_secure_identifier)) != 0)
			{
				controller->online_session_id_valid = true;
				csmemcpy(&controller->online_session_id, current_gateway, sizeof(s_transport_secure_identifier));
				controller->online_status_dirty = true;
			}

			if (controller->halo_state_wire.game_state != _game_state_not_in_game)
			{
				status_flags |= XONLINE_FRIENDSTATE_FLAG_PLAYING;
			}

			if (user_interface_squad_is_joinable())
			{
				status_flags |= XONLINE_FRIENDSTATE_FLAG_JOINABLE;
			}
		}

		if (voice_device_is_connected(controller_index))
		{
			status_flags |= XONLINE_FRIENDSTATE_FLAG_VOICE;
		}

		if (controller->online_presence_flags != status_flags)
		{
			controller->online_presence_flags = status_flags;
			controller->online_status_dirty = true;
		}
#endif

		if (controller->online_status_dirty)
		{
			online_update_player_status(
				controller_index,
				controller->online_session_id_valid ? &controller->online_session_id : NULL,
				&controller->halo_state_wire,
				controller->online_presence_flags);
			controller->online_status_dirty = false;
		}
	}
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

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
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
				match_unreachable(THIS_FILE, 2838);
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
