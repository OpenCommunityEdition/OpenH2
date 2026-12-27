/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_controller.cpp"

enum e_user_interface_controller_flags
{
	_user_interface_controller_connected_bit = 0,
	_user_interface_controller_memory_unit_a_bit,
	_user_interface_controller_memory_unit_b_bit,
	_user_interface_controller_voice_connected_bit,
	_user_interface_controller_profile_chosen_bit,
	_user_interface_controller_live_account_chosen_bit,
	_user_interface_controller_live_account_passcode_verified_bit,
	_user_interface_controller_live_account_signed_in_bit
};

enum
{
	k_look_sensitivity_max = 10,
	k_stick_tab_threshold = 0x7332,
	k_stick_tab_delay_ms = 250,
	k_dpad_tab_delay_frames = 7
};

/* ---------- types */

struct s_user_interface_controller
{
	unsigned long flags;
	long unknown4;
	long campaign_player_index;
	player_profile player_profile;
	s_online_user online_user;
};

struct s_user_interface_controller_globals
{
	s_user_interface_controller controllers[k_number_of_controllers];
	bool suppress_events;
};

/* ---------- prototypes */

static void event_manager_update(unsigned long now);
static void event_manager_tab(char controller_index, point2d const *vector, unsigned long now, e_controller_component component);
static void event_manager_button_pressed(char controller_index, byte button);
static void set_local_player_controls_from_player_profile(char controller_index);

/* ---------- globals */

s_user_interface_controller_globals g_user_interface_controller_globals;

static bool g_controller_tabbing[k_number_of_controllers];
static point2d g_previous_tab_vector[k_number_of_controllers];
static unsigned long g_previous_tab_time[k_number_of_controllers];

/* ---------- code */

s_user_interface_controller *user_interface_controller_get(char controller_index)
{
	match_assert(THIS_FILE, 84, controller_index>=0 && controller_index<k_number_of_controllers);

	return &g_user_interface_controller_globals.controllers[controller_index];
}

void user_interface_controller_initialize(void)
{
	for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		user_interface_controller_reset(controller_index);
	}

	g_user_interface_controller_globals.suppress_events = false;
}

void user_interface_controller_dispose(void)
{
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
	char controller_index;

	if (!g_user_interface_controller_globals.suppress_events)
	{
		event_manager_update(now);
	}

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		SET_FLAG(controller->flags, _user_interface_controller_connected_bit, input_has_gamepad(controller_index));

		if (TEST_BIT(controller->flags, _user_interface_controller_connected_bit))
		{
			char drive_letter;

			SET_FLAG(controller->flags, _user_interface_controller_memory_unit_a_bit, input_gamepad_has_memory_unit(memory_unit_indices[controller_index * 2], &drive_letter));
			SET_FLAG(controller->flags, _user_interface_controller_memory_unit_b_bit, input_gamepad_has_memory_unit(memory_unit_indices[controller_index * 2 + 1], &drive_letter));
			SET_FLAG(controller->flags, _user_interface_controller_voice_connected_bit, voice_device_is_connected(controller_index));
		}
		else
		{
			SET_FLAG(controller->flags, _user_interface_controller_memory_unit_a_bit, false);
			SET_FLAG(controller->flags, _user_interface_controller_memory_unit_b_bit, false);
			SET_FLAG(controller->flags, _user_interface_controller_voice_connected_bit, false);
		}
	}
}

void user_interface_controller_event_manager_suppress(bool suppress)
{
	g_user_interface_controller_globals.suppress_events = suppress;
}

bool user_interface_controller_connected(char controller_index)
{
	match_assert(THIS_FILE, 185, controller_index>=0 && controller_index<k_number_of_controllers);

	return input_has_gamepad(controller_index);
}

short user_interface_controller_get_signed_in_controller_count(void)
{
	short count = 0;

	for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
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

void user_interface_controller_set_player_profile(char controller_index, player_profile *profile)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 215, profile!=NULL);

	csmemcpy(&controller->player_profile, profile, sizeof(controller->player_profile));
	SET_FLAG(controller->flags, _user_interface_controller_profile_chosen_bit, true);
	set_local_player_controls_from_player_profile(controller_index);
}

void user_interface_controller_get_player_profile(char controller_index, player_profile *profile)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 230, profile!=NULL);

	if (TEST_BIT(controller->flags, _user_interface_controller_profile_chosen_bit))
	{
		csmemcpy(profile, &controller->player_profile, sizeof(*profile));
	}
	else
	{
		csmemset(profile, 0, sizeof(*profile));
	}
}

void user_interface_controller_set_xbox_live_account(char controller_index, s_online_user *account)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 250, account!=NULL);

#ifdef _XBOX
	if (account->xuid.userid != 0 && account->szGamertag[0] != '\0')
	{
		match_vassert(THIS_FILE, 255, TEST_BIT(controller->flags, _user_interface_controller_profile_chosen_bit), "player profile must be chosen prior to selecting gamertag");

		SET_FLAG(controller->flags, _user_interface_controller_live_account_chosen_bit, true);
		csmemcpy(&controller->online_user, account, sizeof(controller->online_user));
		console_printf("controller #%d is using live account '%s'%s", controller_index, account->szGamertag, (account->xuid.user_flags & XONLINE_USER_GUEST_MASK) != 0 ? " (guest)" : "");
	}
	else
#endif
	{
		csmemset(&controller->online_user, 0, sizeof(controller->online_user));
		SET_FLAG(controller->flags, _user_interface_controller_live_account_chosen_bit, false);
		SET_FLAG(controller->flags, _user_interface_controller_live_account_passcode_verified_bit, false);
		SET_FLAG(controller->flags, _user_interface_controller_live_account_signed_in_bit, false);
		console_printf("controller #%d live account unregistered", controller_index);
	}
}

void user_interface_controller_get_xbox_live_account(char controller_index, s_online_user *account)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_assert(THIS_FILE, 283, account!=NULL);

	csmemcpy(account, &controller->online_user, sizeof(*account));
}

bool user_interface_controller_xbox_live_account_selected(char controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return TEST_BIT(controller->flags, _user_interface_controller_live_account_chosen_bit) ? true : false;
}

void user_interface_controller_verify_xbox_live_account_passcode(char controller_index, unsigned char *const passcode)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_vassert(THIS_FILE, 305, TEST_BIT(controller->flags, _user_interface_controller_live_account_chosen_bit), "xbox live account must be chosen prior to verifying passcode");

#ifdef _XBOX
	if (memcmp(controller->online_user.passcode, passcode, sizeof(controller->online_user.passcode)) == 0)
	{
		SET_FLAG(controller->flags, _user_interface_controller_live_account_passcode_verified_bit, true);
	}
	else
	{
		SET_FLAG(controller->flags, _user_interface_controller_live_account_passcode_verified_bit, false);
	}
#endif
}

bool user_interface_controller_xbox_live_account_passcode_verified(char controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return TEST_BIT(controller->flags, _user_interface_controller_live_account_passcode_verified_bit) ? true : false;
}

void user_interface_controller_set_xbox_live_account_signed_in(char controller_index, bool signed_in)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	match_vassert(THIS_FILE, 335, TEST_BIT(controller->flags, _user_interface_controller_live_account_chosen_bit), "xbox live account must be chosen prior to signing in");
	match_vassert(THIS_FILE, 337, TEST_BIT(controller->flags, _user_interface_controller_live_account_passcode_verified_bit), "xbox live account passcode must be checked prior to signing in");

	SET_FLAG(controller->flags, _user_interface_controller_live_account_signed_in_bit, signed_in);
}

bool user_interface_controller_xbox_live_account_signed_in(char controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return TEST_BIT(controller->flags, _user_interface_controller_live_account_signed_in_bit) ? true : false;
}

void user_interface_controller_reset(char controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	csmemset(controller, 0, sizeof(*controller));
	controller->campaign_player_index = NONE;
}

char user_interface_controller_get_next_controller(char controller_index)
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

void user_interface_controller_set_campaign_player_index(char controller_index, long campaign_player_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);
	char other_controller_index;

	match_assert(THIS_FILE, 390, campaign_player_index==NONE || (campaign_player_index>=0 && campaign_player_index<k_maximum_campaign_players));

	other_controller_index = user_interface_controller_get_controller_for_campaign_player(campaign_player_index);
	if (other_controller_index != k_no_controller)
	{
		user_interface_controller_set_campaign_player_index(other_controller_index, NONE);
	}

	controller->campaign_player_index = campaign_player_index;
}

char user_interface_controller_get_controller_for_campaign_player(long campaign_player_index)
{
	char result = k_no_controller;

	if (campaign_player_index >= 0 && campaign_player_index < k_maximum_campaign_players)
	{
		for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
		{
			s_user_interface_controller *controller = user_interface_controller_get(controller_index);

			if (controller->campaign_player_index == campaign_player_index)
			{
				result = controller_index;
				break;
			}
		}
	}

	return result;
}

bool user_interface_controller_is_player_profile_valid(char controller_index)
{
	s_user_interface_controller *controller = user_interface_controller_get(controller_index);

	return TEST_BIT(controller->flags, _user_interface_controller_profile_chosen_bit);
}

bool user_interface_controller_is_anyone_signed_into_xbox_live(void)
{
	bool result = false;

	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		if (TEST_BIT(controller->flags, _user_interface_controller_live_account_signed_in_bit))
		{
			result = true;
			break;
		}
	}

	return result;
}

unsigned short user_interface_controller_get_last_single_player_level_played(char controller_index)
{
	match_assert(THIS_FILE, 463, controller_index>=0 && controller_index<k_number_of_controllers);

	return 0;
}

bool user_interface_controller_get_player_profile_directory(char controller_index, char *const directory)
{
	match_assert(THIS_FILE, 472, controller_index>=0 && controller_index<k_number_of_controllers);

	return false;
}

bool user_interface_controller_get_rumble_enabled(char controller_index)
{
	bool result = false;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		result = !controller->player_profile.controller_settings.vibration_disabled;
	}

	return result;
}

bool user_interface_controller_get_autolevel_enabled(char controller_index)
{
	bool result = false;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		result = controller->player_profile.controller_settings.autocenter;
	}

	return result;
}

void user_interface_controller_begin_editing_player_profile(char controller_index, long profile_index)
{
	match_assert(THIS_FILE, 512, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 513, !"not implemented");
}

bool user_interface_controller_edit_profile_name_is_dirty(char controller_index)
{
	match_assert(THIS_FILE, 521, controller_index>=0 && controller_index<k_number_of_controllers);

	return false;
}

void user_interface_controller_finished_editing_player_profile(char controller_index, bool save_changes)
{
	match_assert(THIS_FILE, 531, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 532, !"not implemented");
}

void user_interface_controller_unlock_all_single_player_levels(char controller_index)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		for (long level_index = 0; level_index < k_player_profile_single_player_level_count; level_index++)
		{
			SET_FLAG(controller->player_profile.single_player_map_flags[level_index], 0, true);
			SET_FLAG(controller->player_profile.single_player_map_flags[level_index], 1, true);
			SET_FLAG(controller->player_profile.single_player_map_flags[level_index], 2, true);
		}
	}
}

void user_interface_controller_player_joined_multiplayer_game(char controller_index)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		match_assert(THIS_FILE, 565, TEST_FLAG(controller->flags, _user_interface_controller_profile_chosen_bit));
	}
}

bool user_interface_controller_player_wants_to_play_multiplayer(char controller_index)
{
	bool result = false;

	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		result = TEST_BIT(controller->flags, _user_interface_controller_profile_chosen_bit);
	}

	return result;
}

void user_interface_controller_clear_multiplayer_join(char controller_index)
{
	if (user_interface_controller_is_player_profile_valid(controller_index))
	{
		s_user_interface_controller *controller = user_interface_controller_get(controller_index);

		SET_FLAG(controller->flags, _user_interface_controller_profile_chosen_bit, false);
	}
}

void user_interface_controller_join_players_to_next_multiplayer_game(void)
{
}

void user_interface_controller_clear_all_multiplayer_joins(void)
{
	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		user_interface_controller_reset(controller_index);
	}
}

/* ---------- private code */

static void event_manager_update(unsigned long now)
{
#ifdef _XBOX
	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		if (input_has_gamepad(controller_index))
		{
			gamepad_state const *state = input_get_gamepad_state(controller_index);

			if (state)
			{
				e_controller_component component = _controller_component_stick_left_thumb;
				point2d vector = { 0 };

				if (state->sticks[_gamepad_stick_left].x != 0 || state->sticks[_gamepad_stick_left].y != 0)
				{
					vector.x = ABS(state->sticks[_gamepad_stick_left].x) >= k_stick_tab_threshold ? state->sticks[_gamepad_stick_left].x : 0;
					vector.y = ABS(state->sticks[_gamepad_stick_left].y) >= k_stick_tab_threshold ? state->sticks[_gamepad_stick_left].y : 0;
				}

				if (vector.x == 0 && vector.y == 0)
				{
					if (state->button_frames[_gamepad_binary_button_dpad_right] == 1 || state->button_frames[_gamepad_binary_button_dpad_right] >= k_dpad_tab_delay_frames)
					{
						vector.x = 1;
						vector.y = 0;
						component = _controller_component_button_dpad_right;
					}
					else if (state->button_frames[_gamepad_binary_button_dpad_left] == 1 || state->button_frames[_gamepad_binary_button_dpad_left] >= k_dpad_tab_delay_frames)
					{
						vector.x = -1;
						vector.y = 0;
						component = _controller_component_button_dpad_left;
					}
					else if (state->button_frames[_gamepad_binary_button_dpad_up] == 1 || state->button_frames[_gamepad_binary_button_dpad_up] >= k_dpad_tab_delay_frames)
					{
						vector.x = 0;
						vector.y = 1;
						component = _controller_component_button_dpad_up;
					}
					else if (state->button_frames[_gamepad_binary_button_dpad_down] == 1 || state->button_frames[_gamepad_binary_button_dpad_down] >= k_dpad_tab_delay_frames)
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
					event_manager_tab(controller_index, &vector, now, component);
					g_controller_tabbing[controller_index] = false;
				}
				else if (state->button_frames[_gamepad_analog_button_a] == 1)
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
			}
		}
	}
#else
	/* the keyboard stands in for a gamepad */
	if (g_simulated_controller_index >= 0 && g_simulated_controller_index < k_number_of_controllers)
	{
		char controller_index = (char)g_simulated_controller_index;
		point2d vector;

		vector.x = (input_key_ticks_down(_key_right_arrow) > 0) - (input_key_ticks_down(_key_left_arrow) > 0);
		vector.y = -(input_key_ticks_down(_key_down_arrow) > 0) + (input_key_ticks_down(_key_up_arrow) > 0);

		if (vector.x != 0 || vector.y != 0)
		{
			vector.x *= SHORT_MAX;
			vector.y *= SHORT_MAX;
			event_manager_tab(controller_index, &vector, now, _controller_component_stick_left_thumb);
		}

		if (input_key_ticks_down(_key_a) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_a);
		}

		if (input_key_ticks_down(_key_b) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_b);
		}

		if (input_key_ticks_down(_key_x) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_x);
		}

		if (input_key_ticks_down(_key_y) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_y);
		}

		if (input_key_ticks_down(_key_return) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_start);
		}

		if (input_key_ticks_down(_key_f6) == 1)
		{
			event_manager_button_pressed(controller_index, _controller_component_button_back);
		}
	}
#endif
}

static void event_manager_tab(char controller_index, point2d const *vector, unsigned long now, e_controller_component component)
{
	match_assert(THIS_FILE, 734, controller_index<k_number_of_controllers);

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

static void event_manager_button_pressed(char controller_index, byte button)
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
		match_unreachable(THIS_FILE, 802);
		break;
	}

	event.event_value = 0xff;
	user_interface_process_one_event(&event);
}

static void set_local_player_controls_from_player_profile(char controller_index)
{
	real const pitch_rate[k_look_sensitivity_max] = { 40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f, 100.0f, 110.0f, 120.0f, 130.0f };
	real const yaw_rate[k_look_sensitivity_max] = { 80.0f, 100.0f, 120.0f, 140.0f, 160.0f, 180.0f, 200.0f, 220.0f, 240.0f, 260.0f };
	gamepad_input_preferences gamepad_preferences;
	s_controller_settings *controller_settings;
	short pitch_speed_index;
	short yaw_speed_index;

	csmemset(&gamepad_preferences, 0, sizeof(gamepad_preferences));
	controller_settings = &g_user_interface_controller_globals.controllers[controller_index].player_profile.controller_settings;
	pitch_speed_index = (short)PIN(controller_settings->look_sensitivity - 1, 0, NUMBEROF(pitch_rate) - 1);
	yaw_speed_index = (short)PIN(controller_settings->look_sensitivity - 1, 0, NUMBEROF(yaw_rate) - 1);

	gamepad_preferences.pitch_rate = pitch_rate[pitch_speed_index];
	gamepad_preferences.yaw_rate = yaw_rate[yaw_speed_index];
	gamepad_preferences.joystick_controls = (short)PIN(controller_settings->joystick_preset, 0, k_number_of_joystick_presets - 1);

	switch (controller_settings->button_preset)
	{
	case _button_preset_standard:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_b;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
		break;
	case _button_preset_south_paw:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_b;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
		break;
	case _button_preset_jumpy:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_b;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_a;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
		break;
	case _button_preset_boxer:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_b;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
		break;
	case _button_preset_green_thumb:
		gamepad_preferences.control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_binary_button_right_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_left_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
		gamepad_preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_analog_button_b;
		break;
	}

	gamepad_preferences.invert_look = controller_settings->invert_look;
	gamepad_preferences.invert_aircraft_control = controller_settings->flight_stick_aircraft_controls;

	input_abstraction_set_controller_preferences(controller_index, &gamepad_preferences);
}
