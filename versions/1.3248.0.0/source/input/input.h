#ifndef __INPUT_H__
#define __INPUT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- constants */

#define CONTROLLERS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\controllers.h"

enum e_controller_index
{
	_controller0 = 0,
	_controller1,
	_controller2,
	_controller3,
	k_number_of_controllers,
	k_no_controller = NONE,
	k_any_controller = 0xFF
};

enum e_memory_unit
{
	_memory_unit_hard_drive = 0,
	k_number_of_default_memory_units,
	_memory_unit_controller0_top = k_number_of_default_memory_units,
	_memory_unit_controller0_bottom,
	_memory_unit_controller1_top,
	_memory_unit_controller1_bottom,
	_memory_unit_controller2_top,
	_memory_unit_controller2_bottom,
	_memory_unit_controller3_top,
	_memory_unit_controller3_bottom,
	k_number_of_memory_units
};

enum
{
	k_number_of_controller_memory_units = 8,
	k_memory_unit_slots_per_gamepad = 2
};

enum e_gamepad_button
{
	FIRST_GAMEPAD_ANALOG_BUTTON = 0,
	_gamepad_analog_button_left_trigger = FIRST_GAMEPAD_ANALOG_BUTTON,
	_gamepad_analog_button_right_trigger,
	NUMBER_OF_GAMEPAD_ANALOG_BUTTONS,

	/* in the order of the bits of XINPUT_GAMEPAD; the last six kept their names of 2004 */
	FIRST_GAMEPAD_BINARY_BUTTON = NUMBER_OF_GAMEPAD_ANALOG_BUTTONS,
	_gamepad_binary_button_dpad_up = FIRST_GAMEPAD_BINARY_BUTTON,
	_gamepad_binary_button_dpad_down,
	_gamepad_binary_button_dpad_left,
	_gamepad_binary_button_dpad_right,
	_gamepad_binary_button_start,
	_gamepad_binary_button_back,
	_gamepad_binary_button_left_thumb,
	_gamepad_binary_button_right_thumb,
	_gamepad_analog_button_white,
	_gamepad_analog_button_black,
	_gamepad_analog_button_a,
	_gamepad_analog_button_b,
	_gamepad_analog_button_x,
	_gamepad_analog_button_y,
	NUMBER_OF_GAMEPAD_BUTTONS,

	NUMBER_OF_GAMEPAD_BINARY_BUTTONS = NUMBER_OF_GAMEPAD_BUTTONS - FIRST_GAMEPAD_BINARY_BUTTON
};

enum e_gamepad_stick
{
	_gamepad_stick_left = 0,
	_gamepad_stick_right,
	NUMBER_OF_GAMEPAD_STICKS
};

enum e_gamepad_type
{
	_gamepad_type_unknown = 0,
	_gamepad_type_duke,
	_gamepad_type_s,
	k_number_of_gamepad_types
};

/* ---------- types */

typedef unsigned char byte;
typedef unsigned short word;

struct gamepad_state
{
	byte analog_buttons[NUMBER_OF_GAMEPAD_ANALOG_BUTTONS];
	byte analog_button_thresholds[NUMBER_OF_GAMEPAD_ANALOG_BUTTONS];
	byte button_frames[NUMBER_OF_GAMEPAD_BUTTONS];
	word button_msec[NUMBER_OF_GAMEPAD_BUTTONS];
	point2d sticks[NUMBER_OF_GAMEPAD_STICKS];
};

/* ---------- prototypes */

bool input_any_controller_button_down(e_gamepad_button button);
e_controller_index gamepad_from_memory_unit(e_memory_unit mu);

/* ---------- public code */

inline e_controller_index first_controller(void)
{
	return _controller0;
}

inline e_controller_index next_controller(e_controller_index controller_index)
{
	e_controller_index next_controller_index = k_no_controller;

	match_assert(CONTROLLERS_H, 45, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));

	if (controller_index >= 0 && controller_index < k_number_of_controllers - 1)
	{
		next_controller_index = (e_controller_index)(controller_index + 1);
	}

	return next_controller_index;
}

#endif // __INPUT_H__
