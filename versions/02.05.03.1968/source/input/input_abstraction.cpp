/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\input\\input_abstraction.cpp"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

enum
{
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 2000
};

/* ---------- types */

struct _input_abstraction_globals
{
	gamepad_input_preferences player_controller_settings[k_number_of_controllers];
	game_input_state input_state[k_number_of_controllers];
	unsigned long device_enumeration_startup_timer;
	bool controller_available[k_number_of_controllers];
	bool initialized;
};

/* ---------- prototypes */

static void input_abstraction_initialize_player_controller_settings_to_default(gamepad_input_preferences *preferences);
static bool controller_currently_used_to_pilot_aircraft(char controller_index);

/* ---------- globals */

_input_abstraction_globals input_abstraction_globals;

/* ---------- public code */

void input_abstraction_initialize(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));

	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		input_abstraction_initialize_player_controller_settings_to_default(&input_abstraction_globals.player_controller_settings[controller_index]);
		input_abstraction_globals.controller_available[controller_index] = input_has_gamepad((short)controller_index);
	}

	input_abstraction_reset_controller_detection_timer();
	input_abstraction_globals.initialized = true;
}

void input_abstraction_dispose(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));
}

void input_abstraction_reset_controller_detection_timer(void)
{
	input_abstraction_globals.device_enumeration_startup_timer = system_milliseconds();
}

void input_abstraction_update(void)
{
	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		gamepad_state const *gamepad = input_get_gamepad_state((short)controller_index);

		if (gamepad)
		{
			static real const one_over_short_max = 1.0f / SHORT_MAX;
			static real const reference_values[4] = { _pi / 4.0f, 3.0f * _pi / 4.0f, -_pi / 4.0f, -3.0f * _pi / 4.0f };
			game_input_state *input = &input_abstraction_globals.input_state[controller_index];
			gamepad_input_preferences const *preferences = &input_abstraction_globals.player_controller_settings[controller_index];
			real left_angle;
			real right_angle;
			real_point2d left_stick;
			real_point2d right_stick;
			bool invert_pitch;

			{
				point2d const *stick_position = &gamepad->sticks[_gamepad_stick_left];
				real ooscale;

				left_angle = arctangent(stick_position->y, stick_position->x);
				ooscale = 1.0f / MAX(fabs(sine(left_angle)), fabs(cosine(left_angle)));
				left_stick.x = PIN(stick_position->x * one_over_short_max * ooscale, -1.0f, 1.0f);
				left_stick.y = PIN(stick_position->y * one_over_short_max * ooscale, -1.0f, 1.0f);
			}

			{
				point2d const *stick_position = &gamepad->sticks[_gamepad_stick_right];
				real ooscale;

				right_angle = arctangent(stick_position->y, stick_position->x);
				ooscale = 1.0f / MAX(fabs(sine(right_angle)), fabs(cosine(right_angle)));
				right_stick.x = PIN(stick_position->x * one_over_short_max * ooscale, -1.0f, 1.0f);
				right_stick.y = PIN(stick_position->y * one_over_short_max * ooscale, -1.0f, 1.0f);
			}

			for (long abstract_gamepad_button_index = 0; abstract_gamepad_button_index < NUMBER_OF_CONTROL_BUTTONS; abstract_gamepad_button_index++)
			{
				input->button_frames[abstract_gamepad_button_index] = gamepad->button_frames[preferences->control_to_gamepad_button_mapping[abstract_gamepad_button_index]];
			}

			input->button_frames[_button_lean_left] = gamepad->button_frames[_gamepad_binary_button_dpad_left];
			input->button_frames[_button_lean_right] = gamepad->button_frames[_gamepad_binary_button_dpad_right];

			if (preferences->joystick_controls == _joystick_preset_legacy || preferences->joystick_controls == _joystick_preset_legacy_south_paw)
			{
				real _dead_zone_angle = DEGREES_TO_RADIANS(10.0f);
				real _live_zone_angle = _pi / 4.0f - _dead_zone_angle;
				short left_quadrant = (left_stick.x < 0.0f ? 1 : 0) | (left_stick.y < 0.0f ? 2 : 0);
				short right_quadrant = (right_stick.x < 0.0f ? 1 : 0) | (right_stick.y < 0.0f ? 2 : 0);
				real left_error = left_angle - reference_values[left_quadrant];
				real right_error = right_angle - reference_values[right_quadrant];
				real left_scale = magnitude2d((real_vector2d const *)&left_stick);
				real right_scale = magnitude2d((real_vector2d const *)&right_stick);

				if (fabs(left_error) < _live_zone_angle)
				{
					real abs_angle = fabs(left_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale;
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale * (1.0f - fabs(left_error) / _live_zone_angle);
					}
					else
					{
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale;
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale * (1.0f - fabs(left_error) / _live_zone_angle);
					}
				}
				else if (fabs(left_stick.x) > fabs(left_stick.y))
				{
					left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale;
					left_stick.y = 0.0f;
				}
				else
				{
					left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale;
					left_stick.x = 0.0f;
				}

				if (fabs(right_error) < _dead_zone_angle)
				{
					real abs_angle = fabs(right_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale;
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale * (1.0f - fabs(right_error) / _live_zone_angle);
					}
					else
					{
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale;
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale * (1.0f - fabs(right_error) / _live_zone_angle);
					}
				}
				else if (fabs(right_stick.x) > fabs(right_stick.y))
				{
					right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale;
					right_stick.y = 0.0f;
				}
				else
				{
					right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale;
					right_stick.x = 0.0f;
				}
			}

			invert_pitch = preferences->invert_look;
			if (!invert_pitch && preferences->invert_aircraft_control)
			{
				invert_pitch = controller_currently_used_to_pilot_aircraft(controller_index);
			}

			switch (preferences->joystick_controls)
			{
			case _joystick_preset_standard:
				input->strafe = -left_stick.x;
				input->forward_movement = left_stick.y;
				input->yaw = -right_stick.x;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_south_paw:
				input->yaw = -left_stick.x;
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->pitch = invert_pitch ? -1.0f : 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->pitch = invert_pitch ? 1.0f : -1.0f;
				}
				else
				{
					input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				}
				input->strafe = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			case _joystick_preset_legacy:
				input->yaw = -left_stick.x;
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->forward_movement = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->forward_movement = -1.0f;
				}
				else
				{
					input->forward_movement = left_stick.y;
				}
				input->strafe = -right_stick.x;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_legacy_south_paw:
				input->strafe = -left_stick.x;
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->pitch = invert_pitch ? -1.0f : 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->pitch = invert_pitch ? 1.0f : -1.0f;
				}
				else
				{
					input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				}
				input->yaw = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			default:
				error(_error_silent, "unknown joystick preset");
				input->strafe = -left_stick.x;
				input->forward_movement = left_stick.y;
				input->yaw = -right_stick.x;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;
			}

			if (!input_abstraction_globals.controller_available[controller_index])
			{
				input_abstraction_globals.controller_available[controller_index] = true;
				console_printf("controller %d inserted", controller_index);
			}
		}
		else
		{
			if (input_abstraction_globals.controller_available[controller_index])
			{
				console_printf("controller %d removed", controller_index);
			}

			input_abstraction_globals.controller_available[controller_index] = false;
		}
	}
}

void input_abstraction_get_controller_preferences(char controller_index, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 457, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 458, preferences);

	csmemcpy(preferences, &input_abstraction_globals.player_controller_settings[controller_index], sizeof(gamepad_input_preferences));
}

void input_abstraction_set_controller_preferences(char controller_index, gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 469, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 470, preferences);
	match_vassert(THIS_FILE, 474,
		preferences->control_to_gamepad_button_mapping[_button_start] == _gamepad_binary_button_start &&
		preferences->control_to_gamepad_button_mapping[_button_back] == _gamepad_binary_button_back,
		"invalid controller preferences; can't remap start & back buttons");

	csmemcpy(&input_abstraction_globals.player_controller_settings[controller_index], preferences, sizeof(gamepad_input_preferences));
}

void input_abstraction_get_input_state(char controller_index, game_input_state *input_state)
{
	match_assert(THIS_FILE, 485, input_state);
	match_assert(THIS_FILE, 486, controller_index>=0 && controller_index<k_number_of_controllers);

	*input_state = input_abstraction_globals.input_state[controller_index];
}

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
		if (device_change_flags &&
			(system_milliseconds() - input_abstraction_globals.device_enumeration_startup_timer >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS ||
			(time_of_first_device_insertion && system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)))
		{
			bink_playback_stop();
		}

		if (device_change_flags & DEVICES_REMOVED)
		{
			/* nothing happens when a device is removed */
		}

		if ((device_change_flags & DEVICES_INSERTED) && !time_of_first_device_insertion)
		{
			time_of_first_device_insertion = system_milliseconds();
		}
	}
}

void input_abstraction_get_player_look_rate(char controller_index, real *yaw_rate, real *pitch_rate)
{
	match_assert(THIS_FILE, 532, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 533, yaw_rate && pitch_rate);

	*yaw_rate = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].yaw_rate) * SECONDS_PER_TICK;
	*pitch_rate = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].pitch_rate) * SECONDS_PER_TICK;
}

/* ---------- private code */

static bool controller_currently_used_to_pilot_aircraft(char controller_index)
{
	long controlled_unit_index = players_using_controller(controller_index) ?
		player_get(player_index_from_controller_index(controller_index))->unit_index : NONE;
	bool result = false;

	if (controlled_unit_index != NONE)
	{
		unit_datum const *unit = (unit_datum const *)object_get_and_verify_type(controlled_unit_index, _object_mask_unit);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum const *parent = (unit_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
			vehicle_definition const *parent_definition = (vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, parent->definition_index);

			if (parent_definition->vehicle.type == _vehicle_type_human_plane || parent_definition->vehicle.type == _vehicle_type_alien_fighter)
			{
				unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
				{
					result = true;
				}
			}
		}
	}

	return result;
}

static void input_abstraction_initialize_player_controller_settings_to_default(gamepad_input_preferences *preferences)
{
	preferences->pitch_rate = 60.0f;
	preferences->yaw_rate = 120.0f;
	preferences->control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
	preferences->control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
	preferences->control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
	preferences->control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
	preferences->control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_b;
	preferences->control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
	preferences->control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_left_trigger;
	preferences->control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
	preferences->control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
	preferences->control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
	preferences->control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
	preferences->control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
	preferences->control_to_gamepad_button_mapping[_button_accept] = _gamepad_analog_button_a;
	preferences->control_to_gamepad_button_mapping[_button_cancel] = _gamepad_analog_button_b;
	preferences->joystick_controls = _joystick_preset_standard;
	preferences->invert_look = false;
	preferences->invert_aircraft_control = false;
}
