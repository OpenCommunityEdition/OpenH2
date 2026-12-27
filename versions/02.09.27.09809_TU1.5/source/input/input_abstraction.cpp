/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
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

#define THIS_FILE "\\halo2\\main\\source\\input\\input_abstraction.cpp"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))

enum
{
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 2000
};

static real const k_degrees_to_radians = _pi / 180.0f;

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

static bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index);

/* ---------- globals */

_input_abstraction_globals input_abstraction_globals;

/* ---------- public code */

void input_abstraction_initialize(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		input_abstraction_get_default_preferences(&input_abstraction_globals.player_controller_settings[controller_index]);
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
	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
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
				long gamepad_button_index = preferences->control_to_gamepad_button_mapping[abstract_gamepad_button_index];

				match_assert(THIS_FILE, 149, gamepad_button_index>=0 && gamepad_button_index<NUMBER_OF_GAMEPAD_BUTTONS);

				input->button_frames[abstract_gamepad_button_index] = gamepad->button_frames[gamepad_button_index];
				input->button_msec[abstract_gamepad_button_index] = gamepad->button_msec[gamepad_button_index];
			}

			input->left_trigger = gamepad->analog_buttons[_gamepad_analog_button_left_trigger] / 255.0f;
			input->right_trigger = gamepad->analog_buttons[_gamepad_analog_button_right_trigger] / 255.0f;
			input->triggers_swapped = false;

			{
				long button_index;
				long secondary_trigger = _gamepad_analog_button_left_trigger;

				if (preferences->control_to_gamepad_button_mapping[_button_fire] == _gamepad_analog_button_left_trigger)
				{
					secondary_trigger = _gamepad_analog_button_right_trigger;
					input->triggers_swapped = true;
				}

				input->secondary_fire_button = _button_throw_grenade;
				for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
				{
					if (preferences->control_to_gamepad_button_mapping[button_index] == secondary_trigger)
					{
						input->secondary_fire_button = (byte)button_index;
						break;
					}
				}

				input->tertiary_fire_button = _button_melee_attack;
				for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
				{
					if (preferences->control_to_gamepad_button_mapping[button_index] == _gamepad_analog_button_b)
					{
						input->tertiary_fire_button = (byte)button_index;
						break;
					}
				}
			}

			if (preferences->joystick_controls == _joystick_preset_legacy || preferences->joystick_controls == _joystick_preset_legacy_south_paw)
			{
				real _dead_zone_angle = 10.0f * k_degrees_to_radians;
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

				left_stick.x = PIN(left_stick.x, -1.0f, 1.0f);
				left_stick.y = PIN(left_stick.y, -1.0f, 1.0f);

				/* this blends over the range of the right stick */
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

				right_stick.x = PIN(right_stick.x, -1.0f, 1.0f);
				right_stick.y = PIN(right_stick.y, -1.0f, 1.0f);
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
				input->lookstick_pitch = right_stick.y;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_south_paw:
				input->yaw = -left_stick.x;
				input->lookstick_pitch = left_stick.y;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				input->strafe = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			case _joystick_preset_legacy:
				input->yaw = -left_stick.x;
				input->forward_movement = left_stick.y;
				input->strafe = -right_stick.x;
				input->lookstick_pitch = right_stick.y;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_legacy_south_paw:
				input->strafe = -left_stick.x;
				input->lookstick_pitch = left_stick.y;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				input->yaw = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			default:
				error(_error_silent, "unknown joystick preset");
				input->strafe = -left_stick.x;
				input->forward_movement = left_stick.y;
				input->yaw = -right_stick.x;
				input->lookstick_pitch = right_stick.y;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;
			}

			match_assert(THIS_FILE, 370, input->yaw>=-1.0f && input->yaw<=+1.0f);
			match_assert(THIS_FILE, 371, input->pitch>=-1.0f && input->pitch<=+1.0f);
			match_assert(THIS_FILE, 372, input->forward_movement>=-1.0f && input->forward_movement<=+1.0f);
			match_assert(THIS_FILE, 373, input->strafe>=-1.0f && input->strafe<=+1.0f);

			if (!input_abstraction_globals.controller_available[controller_index])
			{
				input_abstraction_globals.controller_available[controller_index] = true;
			}
		}
		else
		{
			if (input_abstraction_globals.controller_available[controller_index])
			{
				/* the controller was unplugged: nothing is displayed */
			}

			input_abstraction_globals.controller_available[controller_index] = false;
		}
	}
}

void input_abstraction_get_default_preferences(gamepad_input_preferences *preferences)
{
	preferences->yaw_rate = k_player_default_look_yaw_rate;
	preferences->pitch_rate = k_player_default_look_pitch_rate;

	csmemset(preferences->control_to_gamepad_button_mapping, NONE, sizeof(preferences->control_to_gamepad_button_mapping));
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
	preferences->control_to_gamepad_button_mapping[_button_lean_left] = _gamepad_binary_button_dpad_left;
	preferences->control_to_gamepad_button_mapping[_button_lean_right] = _gamepad_binary_button_dpad_right;
	preferences->control_to_gamepad_button_mapping[_button_accept] = _gamepad_analog_button_a;
	preferences->control_to_gamepad_button_mapping[_button_cancel] = _gamepad_analog_button_b;

	for (long control_button_index = 0; control_button_index < NUMBER_OF_CONTROL_BUTTONS; control_button_index++)
	{
		long gamepad_button_index = preferences->control_to_gamepad_button_mapping[control_button_index];

		match_assert(THIS_FILE, 426, gamepad_button_index>=0 && gamepad_button_index<NUMBER_OF_GAMEPAD_BUTTONS);
	}

	preferences->joystick_controls = _joystick_preset_standard;
	preferences->invert_look = false;
	preferences->invert_aircraft_control = false;
}

void input_abstraction_get_controller_preferences(e_controller_index controller_index, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 441, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 442, preferences);

	csmemcpy(preferences, &input_abstraction_globals.player_controller_settings[controller_index], sizeof(gamepad_input_preferences));
}

void input_abstraction_set_controller_preferences(e_controller_index controller_index, gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 453, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 454, preferences);
	match_vassert(THIS_FILE, 458,
		preferences->control_to_gamepad_button_mapping[_button_start] == _gamepad_binary_button_start &&
		preferences->control_to_gamepad_button_mapping[_button_back] == _gamepad_binary_button_back,
		"invalid controller preferences; can't remap start & back buttons");

	for (long control_button_index = 0; control_button_index < NUMBER_OF_CONTROL_BUTTONS; control_button_index++)
	{
		long gamepad_button_index = preferences->control_to_gamepad_button_mapping[control_button_index];

		match_assert(THIS_FILE, 468, gamepad_button_index>=0 && gamepad_button_index<NUMBER_OF_GAMEPAD_BUTTONS);
	}

	csmemcpy(&input_abstraction_globals.player_controller_settings[controller_index], preferences, sizeof(gamepad_input_preferences));
}

void input_abstraction_get_input_state(e_controller_index controller_index, game_input_state *input_state)
{
	match_assert(THIS_FILE, 481, input_state);
	match_assert(THIS_FILE, 482, controller_index>=0 && controller_index<k_number_of_controllers);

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
			bink_playback_stop_due_to_input_device_change();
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

void input_abstraction_get_player_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity)
{
	match_assert(THIS_FILE, 527, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 528, angular_velocity);

	angular_velocity->yaw = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].yaw_rate);
	angular_velocity->pitch = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].pitch_rate);
}

/* ---------- private code */

static bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index)
{
	long controlled_unit_index = player_index_from_controller_index(controller_index) == NONE ? NONE :
		(DATUM_GET(player_data, player_index_from_controller_index(controller_index), player_datum))->unit_index;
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

				if (seat->flags.test(_unit_seat_driver_bit))
				{
					result = true;
				}
			}
		}
	}

	return result;
}
