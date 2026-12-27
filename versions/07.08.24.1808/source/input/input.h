#ifndef __INPUT_H__
#define __INPUT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "math/integer_math.h"

/* ---------- constants */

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

enum
{
	/* the keys are the virtual key codes of Windows */
	_key_backspace = 0x08,
	_key_tab = 0x09,
	_key_return = 0x0d,
	_key_pause = 0x13,
	_key_caps_lock = 0x14,
	_key_escape = 0x1b,
	_key_space = 0x20,
	_key_page_up = 0x21,
	_key_page_down = 0x22,
	_key_end = 0x23,
	_key_home = 0x24,
	_key_left_arrow = 0x25,
	_key_up_arrow = 0x26,
	_key_right_arrow = 0x27,
	_key_down_arrow = 0x28,
	_key_print_screen = 0x2c,
	_key_insert = 0x2d,
	_key_delete = 0x2e,
	_key_0 = 0x30,
	_key_1 = 0x31,
	_key_2 = 0x32,
	_key_3 = 0x33,
	_key_4 = 0x34,
	_key_5 = 0x35,
	_key_6 = 0x36,
	_key_7 = 0x37,
	_key_8 = 0x38,
	_key_9 = 0x39,
	_key_a = 0x41,
	_key_b = 0x42,
	_key_c = 0x43,
	_key_d = 0x44,
	_key_e = 0x45,
	_key_f = 0x46,
	_key_g = 0x47,
	_key_h = 0x48,
	_key_i = 0x49,
	_key_j = 0x4a,
	_key_k = 0x4b,
	_key_l = 0x4c,
	_key_m = 0x4d,
	_key_n = 0x4e,
	_key_o = 0x4f,
	_key_p = 0x50,
	_key_q = 0x51,
	_key_r = 0x52,
	_key_s = 0x53,
	_key_t = 0x54,
	_key_u = 0x55,
	_key_v = 0x56,
	_key_w = 0x57,
	_key_x = 0x58,
	_key_y = 0x59,
	_key_z = 0x5a,
	_key_left_windows = 0x5b,
	_key_right_windows = 0x5c,
	_key_menu = 0x5d,
	_key_f1 = 0x70,
	_key_f2 = 0x71,
	_key_f3 = 0x72,
	_key_f4 = 0x73,
	_key_f5 = 0x74,
	_key_f6 = 0x75,
	_key_f7 = 0x76,
	_key_f8 = 0x77,
	_key_f9 = 0x78,
	_key_f10 = 0x79,
	_key_f11 = 0x7a,
	_key_f12 = 0x7b,
	_key_scroll_lock = 0x91,
	_key_left_shift = 0xa0,
	_key_right_shift = 0xa1,
	_key_left_control = 0xa2,
	_key_right_control = 0xa3,
	_key_left_alt = 0xa4,
	_key_right_alt = 0xa5,

	_keypad_0 = 0x60,
	_keypad_1 = 0x61,
	_keypad_2 = 0x62,
	_keypad_3 = 0x63,
	_keypad_4 = 0x64,
	_keypad_5 = 0x65,
	_keypad_6 = 0x66,
	_keypad_7 = 0x67,
	_keypad_8 = 0x68,
	_keypad_9 = 0x69,
	_keypad_multiply = 0x6a,
	_keypad_add = 0x6b,
	_keypad_subtract = 0x6d,
	_keypad_decimal = 0x6e,
	_keypad_divide = 0x6f,
	_keypad_num_lock = 0x90,

	NUMBER_OF_KEYS = 0x100,

	_key_shift = 0x101,
	_key_control,
	_key_windows,
	_key_alt,

	_keypad_enter = 0x106,

	/* the place of these depends on the layout of the keyboard: g_key_remap */
	FIRST_REMAPPED_KEY,
	_key_backquote = FIRST_REMAPPED_KEY,
	_key_dash,
	_key_left_bracket,
	_key_right_bracket,
	_key_backslash,
	_key_semicolon,
	_key_apostrophe,
	_key_comma,
	_key_period,
	_key_forwardslash,
	_key_equal,
	_key_plus,
	_key_caret,
	_key_dollar,
	_key_asterisk,
	_key_colon,
	_key_exclamation,
	_key_ampersand,
	_key_quote,
	_key_u_umlaut,
	_key_o_umlaut,
	_key_a_umlaut,
	_key_sharp_s,
	_key_u_grave,
	_key_n_tilde,
	_key_acute,
	_key_e_grave,
	_key_o_grave,
	_key_a_grave,
	_key_c_cedilla
};

enum
{
	_key_modifier_shift_bit = 0,
	_key_modifier_control_bit,
	_key_modifier_alt_bit,
	NUMBER_OF_KEY_MODIFIER_FLAGS
};

enum
{
	_mouse_button_left = 0,
	_mouse_button_middle,
	_mouse_button_right,
	_mouse_button_4,
	_mouse_button_5,
	_mouse_button_6,
	_mouse_button_7,
	_mouse_button_8,
	NUMBER_OF_MOUSE_BUTTONS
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

struct key_stroke
{
	byte modifier_flags;
	char ascii_code;
	wchar_t character;
	short key_code;
	bool repeating;
};

/* the Xbox has no mouse */
struct mouse_state
{
	long dx;
	long dy;
	long dw;
	byte button_frames[NUMBER_OF_MOUSE_BUTTONS];
	word button_msec[NUMBER_OF_MOUSE_BUTTONS];
};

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

#endif // __INPUT_H__
