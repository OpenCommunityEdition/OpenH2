/* ---------- headers */

#include "cseries/cseries.h"

#include <string>
#include <xtl.h>
#define DEBUG_KEYBOARD
extern "C"
{
#include <xkbd.h>
}

#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_time.h"
#include "input/haloautotest.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "test/xcr.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\input\\input_xbox.cpp"

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_ASCII_CODES = 128,
	MAXIMUM_BUFFERED_KEYSTROKES = 64,
	MAXIMUM_ELAPSED_MSEC = 100,
	KEY_REPEAT_DELAY = 500,
	KEY_REPEAT_INTERVAL = 100,
	GAMEPAD_STICK_DEAD_ZONE = 9000,
	ANALOG_BUTTON_DOWN = 64,
	ANALOG_BUTTON_UP = 32
};

/* ---------- types */

struct rumble_state
{
	word left_speed;
	word right_speed;
};

struct s_input_globals
{
	bool initialized;
	bool suppressed;
	bool feedback_suppressed;
	long last_milliseconds;
	word memory_unit_flags;
	char memory_unit_drive_letters[k_number_of_controller_memory_units];
	HANDLE gamepad_handles[k_number_of_controllers];
	gamepad_state gamepad_states[k_number_of_controllers];
	e_gamepad_type gamepad_types[k_number_of_controllers];
	gamepad_state suppressed_gamepad_state;
	rumble_state rumble_states[k_number_of_controllers];
	long memory_units_last_change_time;
	HANDLE keyboard_handle;
	short keyboard_port;
	byte key_frames[NUMBER_OF_KEYS];
	word key_msec[NUMBER_OF_KEYS];
	bool key_latches[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
};

/* ---------- prototypes */

static void input_update_device_connections(void);
static void input_update_gamepads(long elapsed_msec);
static void update_threshold(byte *threshold, bool down, byte current_value);
static void input_update_gamepads_rumble(void);
static void input_update_keyboard(long elapsed_msec);

/* ---------- globals */

extern byte const analog_button_table[NUMBER_OF_GAMEPAD_ANALOG_BUTTONS] =
{
	XINPUT_GAMEPAD_A,
	XINPUT_GAMEPAD_B,
	XINPUT_GAMEPAD_X,
	XINPUT_GAMEPAD_Y,
	XINPUT_GAMEPAD_BLACK,
	XINPUT_GAMEPAD_WHITE,
	XINPUT_GAMEPAD_LEFT_TRIGGER,
	XINPUT_GAMEPAD_RIGHT_TRIGGER
};

extern byte const binary_button_table[NUMBER_OF_GAMEPAD_BINARY_BUTTONS] =
{
	XINPUT_GAMEPAD_DPAD_UP,
	XINPUT_GAMEPAD_DPAD_DOWN,
	XINPUT_GAMEPAD_DPAD_LEFT,
	XINPUT_GAMEPAD_DPAD_RIGHT,
	XINPUT_GAMEPAD_START,
	XINPUT_GAMEPAD_BACK,
	XINPUT_GAMEPAD_LEFT_THUMB,
	XINPUT_GAMEPAD_RIGHT_THUMB
};

extern short const virtual_to_key_table[NUMBER_OF_VIRTUAL_CODES] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_backspace,
	_key_tab,
	NONE,
	NONE,
	NONE,
	_key_return,
	NONE,
	NONE,
	_key_shift,
	_key_control,
	_key_left_alt,
	_key_pause,
	_key_caps_lock,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_escape,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_space,
	_key_page_up,
	_key_page_down,
	_key_end,
	_key_home,
	_key_left_arrow,
	_key_up_arrow,
	_key_right_arrow,
	_key_down_arrow,
	NONE,
	_key_print_screen,
	NONE,
	NONE,
	_key_insert,
	_key_delete,
	NONE,
	_key_0,
	_key_1,
	_key_2,
	_key_3,
	_key_4,
	_key_5,
	_key_6,
	_key_7,
	_key_8,
	_key_9,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_windows,
	_key_right_windows,
	_key_menu,
	NONE,
	NONE,
	_keypad_0,
	_keypad_1,
	_keypad_2,
	_keypad_3,
	_keypad_4,
	_keypad_5,
	_keypad_6,
	_keypad_7,
	_keypad_8,
	_keypad_9,
	_keypad_multiply,
	_keypad_add,
	NONE,
	_keypad_subtract,
	_keypad_decimal,
	_keypad_divide,
	_key_f1,
	_key_f2,
	_key_f3,
	_key_f4,
	_key_f5,
	_key_f6,
	_key_f7,
	_key_f8,
	_key_f9,
	_key_f10,
	_key_f11,
	_key_f12,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_keypad_num_lock,
	_key_scroll_lock,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_left_shift,
	_key_right_shift,
	_key_left_control,
	_key_right_control,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_semicolon,
	_key_equal,
	_key_comma,
	_key_dash,
	_key_period,
	_key_forwardslash,
	_key_backquote,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_apostrophe,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE
};

extern short const ascii_to_key_table[NUMBER_OF_ASCII_CODES] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_space,
	_key_1,
	_key_apostrophe,
	_key_3,
	_key_4,
	_key_5,
	_key_7,
	_key_apostrophe,
	_key_9,
	_key_0,
	_key_8,
	_key_equal,
	_key_comma,
	_key_dash,
	_key_period,
	_key_forwardslash,
	_key_0,
	_key_1,
	_key_2,
	_key_3,
	_key_4,
	_key_5,
	_key_6,
	_key_7,
	_key_8,
	_key_9,
	_key_semicolon,
	_key_semicolon,
	_key_comma,
	_key_equal,
	_key_period,
	_key_forwardslash,
	_key_2,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_6,
	_key_dash,
	_key_backquote,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_backquote,
	_key_delete
};

XINPUT_FEEDBACK gFeedback[k_number_of_controllers];
#ifdef DEBUG
static point2d raw_sticks[k_number_of_controllers][NUMBER_OF_GAMEPAD_STICKS];
#endif
static s_input_globals input_globals;

bool g_display_rumble_status_lines;
s_status_line g_rumble_status_lines[k_number_of_controllers];

/* ---------- code */

bool input_initialize(void)
{
	XDEVICE_PREALLOC_TYPE device_types[] =
	{
		{ XDEVICE_TYPE_GAMEPAD, k_number_of_controllers },
		{ XDEVICE_TYPE_DEBUG_KEYBOARD, 1 },
		{ XDEVICE_TYPE_VOICE_MICROPHONE, k_number_of_controllers },
		{ XDEVICE_TYPE_VOICE_HEADPHONE, k_number_of_controllers }
	};
	XINPUT_DEBUG_KEYQUEUE_PARAMETERS keyboard_parameters;
	HRESULT result;

	XInitDevices(NUMBEROF(device_types), device_types);

	csmemset(&keyboard_parameters, 0, sizeof(keyboard_parameters));
	keyboard_parameters.dwFlags = XINPUT_DEBUG_KEYQUEUE_FLAG_KEYDOWN | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYREPEAT | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYUP;
	keyboard_parameters.dwQueueSize = MAXIMUM_BUFFERED_KEYSTROKES;
	keyboard_parameters.dwRepeatDelay = KEY_REPEAT_DELAY;
	keyboard_parameters.dwRepeatInterval = KEY_REPEAT_INTERVAL;
	result = XInputDebugInitKeyboardQueue(&keyboard_parameters);
	if (FAILED(result))
	{
		error(_error_silent, "XInputDebugInitKeyboardQueue failed (#%d) during input_initialize()", result);
	}

	match_assert(THIS_FILE, 218, !input_globals.initialized);

	csmemset(&input_globals, 0, sizeof(input_globals));
	SET_FLAG(input_globals.memory_unit_flags, _memory_unit_hard_drive, true);
	input_globals.initialized = true;

#ifdef DEBUG
	HATInit();
#endif
	status_lines_initialize(g_rumble_status_lines, &g_display_rumble_status_lines, NUMBEROF(g_rumble_status_lines));
	input_update();

	return input_globals.initialized;
}

void input_dispose(void)
{
#ifdef DEBUG
	HATCleanup();
#endif

	if (input_globals.keyboard_handle)
	{
		XInputClose(input_globals.keyboard_handle);
		input_globals.keyboard_handle = NULL;
	}

	for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepad_handles[gamepad_index])
		{
			XInputClose(input_globals.gamepad_handles[gamepad_index]);
			input_globals.gamepad_handles[gamepad_index] = NULL;
		}
	}
}

void input_activate(void)
{
}

void input_deactivate(void)
{
}

bool input_is_active(void)
{
	return true;
}

void input_kick(void)
{
	if (input_globals.initialized)
	{
		input_update_device_connections();
	}
}

void input_update(void)
{
	if (input_globals.initialized)
	{
		long milliseconds = system_milliseconds();
		long elapsed_msec = PIN(milliseconds - input_globals.last_milliseconds, 0, MAXIMUM_ELAPSED_MSEC);

		input_globals.suppressed = false;
		input_globals.last_milliseconds = milliseconds;

		input_update_device_connections();
		input_update_gamepads(elapsed_msec);
		input_update_keyboard(elapsed_msec);

#ifdef DEBUG
		HATRun(&input_globals.gamepad_states[0]);
		HATRun(&input_globals.gamepad_states[1]);
		HATRun(&input_globals.gamepad_states[2]);
		HATRun(&input_globals.gamepad_states[3]);
#endif
		input_update_gamepads_rumble();
	}
}

void input_flush(void)
{
	csmemset(input_globals.gamepad_states, 0, sizeof(input_globals.gamepad_states));
	csmemset(input_globals.key_frames, 0, sizeof(input_globals.key_frames));
	csmemset(input_globals.key_msec, 0, sizeof(input_globals.key_msec));
	csmemset(input_globals.key_latches, 0, sizeof(input_globals.key_latches));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	csmemset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
}

byte input_key_frames_down(short key_code)
{
	byte down = 0;

	if (!input_globals.suppressed)
	{
		switch (key_code)
		{
		case _key_shift:
			down = MAX(input_globals.key_frames[_key_left_shift], input_globals.key_frames[_key_right_shift]);
			break;
		case _key_control:
			down = MAX(input_globals.key_frames[_key_left_control], input_globals.key_frames[_key_right_control]);
			break;
		case _key_windows:
			down = MAX(input_globals.key_frames[_key_left_windows], input_globals.key_frames[_key_right_windows]);
			break;
		case _key_alt:
			down = MAX(input_globals.key_frames[_key_left_alt], input_globals.key_frames[_key_right_alt]);
			break;
		default:
			match_assert(THIS_FILE, 360, key_code>=0 && key_code<NUMBER_OF_KEYS);

			down = input_globals.key_frames[key_code];
			break;
		}
	}

	return down;
}

word input_key_msec_down(short key_code)
{
	/* an original bug: a byte cannot hold the time, so the result wraps around every 256 milliseconds */
	byte down = 0;

	if (!input_globals.suppressed)
	{
		switch (key_code)
		{
		case _key_shift:
			down = MAX(input_globals.key_msec[_key_left_shift], input_globals.key_msec[_key_right_shift]);
			break;
		case _key_control:
			down = MAX(input_globals.key_msec[_key_left_control], input_globals.key_msec[_key_right_control]);
			break;
		case _key_windows:
			down = MAX(input_globals.key_msec[_key_left_windows], input_globals.key_msec[_key_right_windows]);
			break;
		case _key_alt:
			down = MAX(input_globals.key_msec[_key_left_alt], input_globals.key_msec[_key_right_alt]);
			break;
		default:
			match_assert(THIS_FILE, 388, key_code>=0 && key_code<NUMBER_OF_KEYS);

			down = input_globals.key_msec[key_code];
			break;
		}
	}

	return down;
}

bool input_peek_key(key_stroke *key)
{
	bool success = false;

	if (input_globals.buffered_key_read_index < input_globals.buffered_key_write_index)
	{
		match_assert(THIS_FILE, 408, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

		*key = input_globals.buffered_keys[input_globals.buffered_key_read_index];
		success = true;
	}

	return success;
}

bool input_get_key(key_stroke *key)
{
	bool success = input_peek_key(key);

	if (success)
	{
		match_assert(THIS_FILE, 428, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

		input_globals.buffered_key_read_index += 1;
	}

	return success;
}

mouse_state const *input_get_mouse_state(void)
{
	return NULL;
}

void input_suppress(void)
{
	input_globals.suppressed = true;
}

void input_feedback_suppress(bool suppress)
{
	input_globals.feedback_suppressed = suppress;
}

byte input_mouse_button_ticks_down(short button_index)
{
	return 0;
}

word input_mouse_button_msec_down(short button_index)
{
	return 0;
}

bool input_has_gamepad(short gamepad_index)
{
	match_assert(THIS_FILE, 475, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	return input_globals.gamepad_handles[gamepad_index] != NULL;
}

gamepad_state const *input_get_gamepad_state(short gamepad_index)
{
	gamepad_state const *gamepad = NULL;

	match_assert(THIS_FILE, 485, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (input_globals.gamepad_handles[gamepad_index])
	{
		if (input_globals.suppressed)
		{
			gamepad = &input_globals.suppressed_gamepad_state;
		}
		else
		{
			gamepad = &input_globals.gamepad_states[gamepad_index];
		}
	}

	return gamepad;
}

e_gamepad_type input_get_gamepad_type(short gamepad_index)
{
	match_assert(THIS_FILE, 505, 0<=gamepad_index && gamepad_index<k_number_of_controllers);

	return input_globals.gamepad_handles[gamepad_index] ? input_globals.gamepad_types[gamepad_index] : _gamepad_type_unknown;
}

bool input_gamepad_has_memory_unit(e_memory_unit memory_unit, char *drive_letter)
{
	match_assert(THIS_FILE, 515, memory_unit<k_number_of_memory_units);
	match_assert(THIS_FILE, 516, drive_letter!=NULL);

	if (TEST_FLAG(input_globals.memory_unit_flags, memory_unit))
	{
		switch (memory_unit)
		{
		case _memory_unit_hard_drive:
			*drive_letter = 'u';
			break;
		case _memory_unit_controller0_top:
		case _memory_unit_controller0_bottom:
		case _memory_unit_controller1_top:
		case _memory_unit_controller1_bottom:
		case _memory_unit_controller2_top:
		case _memory_unit_controller2_bottom:
		case _memory_unit_controller3_top:
		case _memory_unit_controller3_bottom:
			*drive_letter = input_globals.memory_unit_drive_letters[memory_unit - k_number_of_default_memory_units];
			break;
		default:
			match_unreachable(THIS_FILE, 535);
			break;
		}
	}
	else
	{
		*drive_letter = 0;
	}

	return TEST_FLAG(input_globals.memory_unit_flags, memory_unit) ? true : false;
}

void input_clear_all_rumblers(void)
{
	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_has_gamepad((short)gamepad_index))
		{
			input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0);
		}
	}
}

void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed)
{
	match_assert(THIS_FILE, 565, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (user_interface_controller_get_rumble_enabled((e_controller_index)gamepad_index))
	{
		input_globals.rumble_states[gamepad_index].left_speed = left_speed;
		input_globals.rumble_states[gamepad_index].right_speed = right_speed;
	}
	else
	{
		input_globals.rumble_states[gamepad_index].left_speed = 0;
		input_globals.rumble_states[gamepad_index].right_speed = 0;
	}
}

void input_vertical_blank_interrupt(void)
{
}

long input_get_memory_units_last_change_time(void)
{
	return input_globals.memory_units_last_change_time;
}

static void input_update_device_connections(void)
{
	unsigned long device_change_flags = 0;

	{
		DWORD connected_mus, disconnected_mus;
		DWORD connected_gamepads, disconnected_gamepads;

		if (XGetDeviceChanges(XDEVICE_TYPE_GAMEPAD, &connected_gamepads, &disconnected_gamepads))
		{
			for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
			{
				if ((disconnected_gamepads & FLAG(gamepad_index)) && input_globals.gamepad_handles[gamepad_index])
				{
					XInputClose(input_globals.gamepad_handles[gamepad_index]);
					input_globals.gamepad_handles[gamepad_index] = NULL;
				}

				if (connected_gamepads & FLAG(gamepad_index))
				{
					match_assert(THIS_FILE, 622, input_globals.gamepad_handles[gamepad_index]==NULL);

					input_globals.gamepad_types[gamepad_index] = _gamepad_type_unknown;
					input_globals.gamepad_handles[gamepad_index] = XInputOpen(XDEVICE_TYPE_GAMEPAD, gamepad_index, XDEVICE_NO_SLOT, NULL);

					if (input_globals.gamepad_handles[gamepad_index])
					{
						XINPUT_CAPABILITIES capabilities;
						DWORD result = XInputGetCapabilities(input_globals.gamepad_handles[gamepad_index], &capabilities);

						if (result == ERROR_SUCCESS)
						{
							if (capabilities.SubType == XINPUT_DEVSUBTYPE_GC_GAMEPAD)
							{
								input_globals.gamepad_types[gamepad_index] = _gamepad_type_duke;
							}
							else if (capabilities.SubType == XINPUT_DEVSUBTYPE_GC_GAMEPAD_ALT)
							{
								input_globals.gamepad_types[gamepad_index] = _gamepad_type_s;
							}
						}
					}
					else
					{
						error(_error_silent, "XInputOpen (gamepad) failed (#%d) during input_update()", GetLastError());
					}
				}
			}

			if (disconnected_gamepads & XDEVICE_PORT0_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller0_removed_bit);
			}
			if (disconnected_gamepads & XDEVICE_PORT1_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller1_removed_bit);
			}
			if (disconnected_gamepads & XDEVICE_PORT2_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller2_removed_bit);
			}
			if (disconnected_gamepads & XDEVICE_PORT3_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller3_removed_bit);
			}

			if (connected_gamepads & XDEVICE_PORT0_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller0_inserted_bit);
			}
			if (connected_gamepads & XDEVICE_PORT1_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller1_inserted_bit);
			}
			if (connected_gamepads & XDEVICE_PORT2_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller2_inserted_bit);
			}
			if (connected_gamepads & XDEVICE_PORT3_MASK)
			{
				device_change_flags |= FLAG(_device_change_controller3_inserted_bit);
			}
		}

		if (XGetDeviceChanges(XDEVICE_TYPE_MEMORY_UNIT, &connected_mus, &disconnected_mus))
		{
			input_globals.memory_units_last_change_time = system_milliseconds();
		}
	}

	input_abstraction_update_device_changes(device_change_flags);

	{
		DWORD connected_keyboard, disconnected_keyboard;

		if (XGetDeviceChanges(XDEVICE_TYPE_DEBUG_KEYBOARD, &connected_keyboard, &disconnected_keyboard))
		{
			if (input_globals.keyboard_handle && (disconnected_keyboard & FLAG(input_globals.keyboard_port)))
			{
				XInputClose(input_globals.keyboard_handle);
				input_globals.keyboard_handle = NULL;
			}

			if (!input_globals.keyboard_handle && connected_keyboard)
			{
				short port;

				for (port = 0; port < LONG_BITS; port++)
				{
					if (connected_keyboard & FLAG(port))
					{
						break;
					}
				}

				input_globals.keyboard_handle = XInputOpen(XDEVICE_TYPE_DEBUG_KEYBOARD, port, XDEVICE_NO_SLOT, NULL);

				if (input_globals.keyboard_handle)
				{
					input_globals.keyboard_port = port;
				}
				else
				{
					error(_error_silent, "XInputOpen (keyboard) failed (#%d) during input_update()", GetLastError());
				}
			}
		}
	}
}

static void input_update_gamepads(long elapsed_msec)
{
	for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepad_handles[gamepad_index])
		{
			XINPUT_STATE state;
			HRESULT result = XInputGetState(input_globals.gamepad_handles[gamepad_index], &state);

			if (SUCCEEDED(result))
			{
				gamepad_state *gamepad = &input_globals.gamepad_states[gamepad_index];

				for (short button_index = 0; button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; button_index++)
				{
					bool down = gamepad->analog_buttons[button_index] > gamepad->analog_button_thresholds[button_index];

					gamepad->analog_buttons[button_index] = state.Gamepad.bAnalogButtons[analog_button_table[button_index]];
					update_button(&gamepad->button_frames[button_index], &gamepad->button_msec[button_index], down, elapsed_msec);
					update_threshold(&gamepad->analog_button_thresholds[button_index], down, gamepad->analog_buttons[button_index]);
				}

				for (short button_index = 0; button_index < NUMBER_OF_GAMEPAD_BINARY_BUTTONS; button_index++)
				{
					update_button(
						&gamepad->button_frames[FIRST_GAMEPAD_BINARY_BUTTON + button_index],
						&gamepad->button_msec[FIRST_GAMEPAD_BINARY_BUTTON + button_index],
						(state.Gamepad.wButtons & binary_button_table[button_index]) > 0,
						elapsed_msec);
				}

#ifdef DEBUG
				raw_sticks[gamepad_index][_gamepad_stick_left].x = state.Gamepad.sThumbLX;
				raw_sticks[gamepad_index][_gamepad_stick_left].y = state.Gamepad.sThumbLY;
				raw_sticks[gamepad_index][_gamepad_stick_right].x = state.Gamepad.sThumbRX;
				raw_sticks[gamepad_index][_gamepad_stick_right].y = state.Gamepad.sThumbRY;
#endif
				gamepad->sticks[_gamepad_stick_left].x = fix_dead_zone(state.Gamepad.sThumbLX, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_left].y = fix_dead_zone(state.Gamepad.sThumbLY, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_right].x = fix_dead_zone(state.Gamepad.sThumbRX, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_right].y = fix_dead_zone(state.Gamepad.sThumbRY, GAMEPAD_STICK_DEAD_ZONE);
			}
			else
			{
				error(_error_silent, "XGetState (gamepad) failed (#%d) during input_update()", result);
			}
		}
	}
}

static void update_threshold(byte *threshold, bool down, byte current_value)
{
	if (down)
	{
		byte new_threshold = current_value < ANALOG_BUTTON_UP ? 0 : current_value - ANALOG_BUTTON_UP;

		if (new_threshold > *threshold)
		{
			*threshold = new_threshold;
		}
	}
	else
	{
		byte new_threshold = current_value > UNSIGNED_CHAR_MAX - ANALOG_BUTTON_DOWN ? UNSIGNED_CHAR_MAX : current_value + ANALOG_BUTTON_DOWN;

		if (new_threshold < *threshold)
		{
			*threshold = new_threshold;
		}
	}
}

static void input_update_gamepads_rumble(void)
{
	short gamepad_index;
	bool suppress_rumble = input_globals.feedback_suppressed || input_globals.suppressed || console_is_active();

	if (!game_in_progress())
	{
		suppress_rumble = true;
	}
	else if (game_time_get_paused())
	{
		suppress_rumble = true;
	}

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (g_display_rumble_status_lines)
		{
			g_rumble_status_lines[gamepad_index].text.clear();
		}

		if (input_globals.gamepad_handles[gamepad_index])
		{
			DWORD status = gFeedback[gamepad_index].Header.dwStatus;

			if (status == ERROR_SUCCESS)
			{
				gFeedback[gamepad_index].Rumble.wLeftMotorSpeed = suppress_rumble ? 0 : input_globals.rumble_states[gamepad_index].left_speed;
				gFeedback[gamepad_index].Rumble.wRightMotorSpeed = suppress_rumble ? 0 : input_globals.rumble_states[gamepad_index].right_speed;

				if (g_display_rumble_status_lines)
				{
					real left_speed = gFeedback[gamepad_index].Rumble.wLeftMotorSpeed / (real)UNSIGNED_SHORT_MAX;
					real right_speed = gFeedback[gamepad_index].Rumble.wRightMotorSpeed / (real)UNSIGNED_SHORT_MAX;

					g_rumble_status_lines[gamepad_index].text.print("#%d %.2f,%.2f", gamepad_index, left_speed, right_speed);
				}

				DWORD result = XInputSetState(input_globals.gamepad_handles[gamepad_index], &gFeedback[gamepad_index]);
			}
			else if (status != ERROR_IO_PENDING)
			{
				gFeedback[gamepad_index].Header.dwStatus = ERROR_SUCCESS;
			}
		}
	}
}

static void input_update_keyboard(long elapsed_msec)
{
	for (short key_index = 0; key_index < NUMBER_OF_KEYS; key_index++)
	{
		update_button(&input_globals.key_frames[key_index], &input_globals.key_msec[key_index], input_globals.key_latches[key_index], elapsed_msec);
	}

	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;

	{
		XINPUT_DEBUG_KEYSTROKE keystroke;

		while (XInputDebugGetKeystroke(&keystroke) == ERROR_SUCCESS)
		{
			bool ignore_key = false;
			key_stroke key;

			csmemset(&key, 0, sizeof(key));

			key.repeating = (keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_REPEAT) != 0;
			if (key.repeating)
			{
				switch (keystroke.VirtualKey)
				{
				case VK_BACK:
				case VK_LEFT:
				case VK_UP:
				case VK_RIGHT:
				case VK_DOWN:
				case VK_DELETE:
					break;
				default:
					ignore_key = true;
					break;
				}
			}

			key.modifier_flags = 0;
			SET_FLAG(key.modifier_flags, _key_modifier_shift_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_SHIFT);
			SET_FLAG(key.modifier_flags, _key_modifier_control_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_CTRL);
			SET_FLAG(key.modifier_flags, _key_modifier_alt_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_ALT);

			match_assert(THIS_FILE, 920, keystroke.Ascii>=0 && keystroke.Ascii<NUMBER_OF_ASCII_CODES);
			key.ascii_code = ascii_to_key_table[keystroke.Ascii] != NONE ? keystroke.Ascii : NONE;

			match_assert(THIS_FILE, 923, keystroke.VirtualKey>=0 && keystroke.VirtualKey<NUMBER_OF_VIRTUAL_CODES);
			key.key_code = virtual_to_key_table[keystroke.VirtualKey];

			if (key.key_code != NONE && !ignore_key)
			{
				match_assert(THIS_FILE, 929, key.key_code>=0 && key.key_code<NUMBER_OF_KEYS);

				if (keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_KEYUP)
				{
					input_globals.key_latches[key.key_code] = false;

					if (input_globals.key_frames[key.key_code] > 1)
					{
						input_globals.key_frames[key.key_code] = 0;
						input_globals.key_msec[key.key_code] = 0;
					}
				}
				else
				{
					if (input_globals.buffered_key_write_index < MAXIMUM_BUFFERED_KEYSTROKES)
					{
						input_globals.buffered_keys[input_globals.buffered_key_write_index] = key;
						input_globals.buffered_key_write_index++;
					}

					input_globals.key_latches[key.key_code] = true;

					if (!input_globals.key_frames[key.key_code])
					{
						input_globals.key_frames[key.key_code] = 1;
						input_globals.key_msec[key.key_code] = 1;
					}
				}
			}
		}
	}
}

void input_get_raw_data_string(char *buffer, short size)
{
	match_assert(THIS_FILE, 1030, buffer);
	match_assert(THIS_FILE, 1031, size>0);

#ifdef DEBUG
	if (buffer && size > 0)
	{
		csnzprintf(buffer, size, "|n|n|n|ngamepad|tleft stick|tright stick|t|n");

		for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
		{
			if (input_globals.gamepad_handles[gamepad_index])
			{
				csnzappendf(buffer, size, "gamepad %d|t(%d, %d)|t(%d, %d)|n",
					gamepad_index,
					raw_sticks[gamepad_index][_gamepad_stick_left].x,
					raw_sticks[gamepad_index][_gamepad_stick_left].y,
					raw_sticks[gamepad_index][_gamepad_stick_right].x,
					raw_sticks[gamepad_index][_gamepad_stick_right].y);
			}
		}
	}
#else
	buffer[0] = '\0';
#endif
}
