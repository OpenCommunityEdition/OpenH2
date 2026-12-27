/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "input/input.h"
#include "input/input_windows.h"
#include "input/input_xbox.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\input\\input_windows.cpp"

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_ASCII_CODES = 128,
	MAXIMUM_BUFFERED_KEYSTROKES = 64
};

/* the center of a joystick's axis, which goes from 0 to 65535 */
#define JOYSTICK_AXIS_CENTER 32767

#define STICK_DEAD_ZONE 1024
#define STICK_SATURATION_ZONE 4096

#define MAXIMUM_ELAPSED_MSEC 100

/* ---------- types */

struct s_input_globals
{
	bool initialized;
	bool active;
	bool suppressed;
	unsigned long last_update_time;
	LPDIRECTINPUT8 direct_input;
	byte key_frames[NUMBER_OF_KEYS];
	word key_msec[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
	LPDIRECTINPUTDEVICE8 mouse_device;
	long mouse_wheel_granularity;
	mouse_state mouse;
	mouse_state suppressed_mouse;
	LPDIRECTINPUTDEVICE8 gamepad_devices[k_number_of_controllers];
	gamepad_state gamepad_states[k_number_of_controllers];
	gamepad_state suppressed_gamepad_state;
};

/* ---------- prototypes */

static bool input_initialize_mouse(void);
static void input_dispose_mouse(void);
static void input_translate_mouse(DIMOUSESTATE const *input, mouse_state *mouse, long elapsed_msec);
static void input_dispose_gamepad(short gamepad_index);
static void input_translate_gamepad(DIJOYSTATE const *input, gamepad_state *gamepad, long elapsed_msec);
static short translate_stick(word value, bool invert);
static void input_error(HRESULT result, char const *format, ...);

/* ---------- globals */

extern byte const key_to_virtual_table[NUMBER_OF_KEYS] =
{
	VK_ESCAPE,
	VK_F1,
	VK_F2,
	VK_F3,
	VK_F4,
	VK_F5,
	VK_F6,
	VK_F7,
	VK_F8,
	VK_F9,
	VK_F10,
	VK_F11,
	VK_F12,
	VK_F13,
	VK_F14,
	VK_F15,
	VK_OEM_3,
	'1',
	'2',
	'3',
	'4',
	'5',
	'6',
	'7',
	'8',
	'9',
	'0',
	VK_OEM_MINUS,
	VK_OEM_PLUS,
	VK_BACK,
	VK_TAB,
	'Q',
	'W',
	'E',
	'R',
	'T',
	'Y',
	'U',
	'I',
	'O',
	'P',
	VK_OEM_4,
	VK_OEM_6,
	VK_OEM_5,
	VK_CAPITAL,
	'A',
	'S',
	'D',
	'F',
	'G',
	'H',
	'J',
	'K',
	'L',
	VK_OEM_1,
	VK_OEM_7,
	VK_RETURN,
	VK_LSHIFT,
	'Z',
	'X',
	'C',
	'V',
	'B',
	'N',
	'M',
	VK_OEM_COMMA,
	VK_OEM_PERIOD,
	VK_OEM_2,
	VK_RSHIFT,
	VK_LCONTROL,
	VK_LWIN,
	VK_LMENU,
	VK_SPACE,
	VK_RMENU,
	VK_RWIN,
	VK_APPS,
	VK_RCONTROL,
	VK_UP,
	VK_DOWN,
	VK_LEFT,
	VK_RIGHT,
	VK_INSERT,
	VK_HOME,
	VK_PRIOR,
	VK_DELETE,
	VK_END,
	VK_NEXT,
	VK_NUMLOCK,
	VK_DIVIDE,
	VK_MULTIPLY,
	VK_NUMPAD0,
	VK_NUMPAD1,
	VK_NUMPAD2,
	VK_NUMPAD3,
	VK_NUMPAD4,
	VK_NUMPAD5,
	VK_NUMPAD6,
	VK_NUMPAD7,
	VK_NUMPAD8,
	VK_NUMPAD9,
	VK_SUBTRACT,
	VK_ADD,
	VK_RETURN,
	VK_DECIMAL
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
	NONE,
	_key_page_up,
	_key_page_down,
	_key_end,
	_key_home,
	_key_left_arrow,
	_key_up_arrow,
	_key_right_arrow,
	_key_down_arrow,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_insert,
	_key_delete,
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
	_key_left_windows,
	_key_right_windows,
	_key_menu,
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

/* The buttons of a joystick, NONE for those of the direction pad, which is a point of view hat. */
static short const gamepad_button_to_joystick_button_table[NUMBER_OF_GAMEPAD_BUTTONS] =
{
	3,
	4,
	0,
	1,
	5,
	2,
	6,
	7,
	NONE,
	NONE,
	NONE,
	NONE,
	10,
	11,
	8,
	9
};

static s_input_globals input_globals;

bool g_display_rumble_status_lines;
long g_simulated_controller_index;

/* ---------- public code */

bool input_initialize(void)
{
	HRESULT result;

	match_assert(THIS_FILE, 100, !input_globals.direct_input);
	match_assert(THIS_FILE, 101, window_globals.hInstance);

	result = DirectInput8Create(window_globals.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (void **)&input_globals.direct_input, NULL);
	if (SUCCEEDED(result))
	{
		input_initialize_mouse();
		if (shell_application_type() == _shell_application_game)
		{
			input_activate();
		}
	}
	else
	{
		input_error(result, "DirectInputCreate");
	}

	if (FAILED(result))
	{
		input_dispose();
	}
	else
	{
		input_globals.initialized = true;
	}

	return input_globals.initialized;
}

void input_dispose(void)
{
	short gamepad_index;

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		input_dispose_gamepad(gamepad_index);
	}

	input_dispose_mouse();

	if (input_globals.direct_input)
	{
		input_globals.direct_input->Release();
		input_globals.direct_input = NULL;
	}
}

void input_activate(void)
{
	short gamepad_index;

	input_globals.last_update_time = system_milliseconds();
	input_globals.active = true;

	if (input_globals.mouse_device)
	{
		HRESULT result = input_globals.mouse_device->Acquire();

		if (SUCCEEDED(result))
		{
			DIPROPDWORD header;

			header.diph.dwSize = sizeof(header);
			header.diph.dwHeaderSize = sizeof(header.diph);
			header.diph.dwObj = DIMOFS_Z;
			header.diph.dwHow = DIPH_BYOFFSET;

			if (SUCCEEDED(input_globals.mouse_device->GetProperty(DIPROP_GRANULARITY, &header.diph)))
			{
				input_globals.mouse_wheel_granularity = header.dwData;
			}
		}
		else
		{
			input_error(result, "Acquire (mouse)");
		}
	}

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepad_devices[gamepad_index])
		{
			HRESULT result = input_globals.gamepad_devices[gamepad_index]->Acquire();

			if (FAILED(result))
			{
				input_error(result, "Acquire (gamepad)");
			}
		}
	}
}

void input_deactivate(void)
{
	short gamepad_index;

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepad_devices[gamepad_index])
		{
			HRESULT result = input_globals.gamepad_devices[gamepad_index]->Unacquire();

			if (FAILED(result))
			{
				input_error(result, "Unacquire (gamepad)");
			}
		}
	}

	if (input_globals.mouse_device)
	{
		HRESULT result = input_globals.mouse_device->Unacquire();

		if (FAILED(result))
		{
			input_error(result, "Unacquire (mouse)");
		}
	}

	input_globals.active = false;
}

bool input_is_active(void)
{
	return input_globals.active;
}

void input_acquire_mouse(void)
{
	if (!input_globals.mouse_device)
	{
		input_initialize_mouse();
	}
}

void input_unacquire_mouse(void)
{
	input_dispose_mouse();
}

void input_kick(void)
{
}

void input_update(void)
{
	if (input_globals.initialized && input_globals.active && (game_in_editor() || window_globals.hWnd == GetFocus()))
	{
		unsigned long time = system_milliseconds();
		long elapsed_msec = PIN((long)(time - input_globals.last_update_time), 0, MAXIMUM_ELAPSED_MSEC);
		short key_index;
		short gamepad_index;

		input_globals.suppressed = false;
		input_globals.last_update_time = time;
		input_globals.buffered_key_read_index = 0;
		input_globals.buffered_key_write_index = 0;

		for (key_index = 0; key_index < NUMBER_OF_KEYS; key_index++)
		{
			update_button(&input_globals.key_frames[key_index], &input_globals.key_msec[key_index], (GetKeyState(key_to_virtual_table[key_index]) & 0x8000) != 0, elapsed_msec);
		}

		if (input_globals.mouse_device)
		{
			DIMOUSESTATE state;
			HRESULT result = input_globals.mouse_device->GetDeviceState(sizeof(state), &state);

			if (result == DIERR_NOTACQUIRED || result == DIERR_INPUTLOST)
			{
				input_globals.mouse_device->Acquire();
			}
			else if (result != DI_OK)
			{
				input_error(result, "GetDeviceState (mouse)");
			}
			else
			{
				input_translate_mouse(&state, &input_globals.mouse, elapsed_msec);
			}

			if (FAILED(result))
			{
				csmemset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
			}
		}

		for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
		{
			if (input_globals.gamepad_devices[gamepad_index])
			{
				DIJOYSTATE state;
				HRESULT result = input_globals.gamepad_devices[gamepad_index]->Poll();

				if (SUCCEEDED(result))
				{
					result = input_globals.gamepad_devices[gamepad_index]->GetDeviceState(sizeof(state), &state);
				}

				if (result == DIERR_NOTACQUIRED || result == DIERR_INPUTLOST)
				{
					input_globals.gamepad_devices[gamepad_index]->Acquire();
				}
				else if (result != DI_OK)
				{
					input_error(result, "Poll/GetDeviceState (gamepad)");
				}
				else
				{
					input_translate_gamepad(&state, &input_globals.gamepad_states[gamepad_index], elapsed_msec);
				}

				if (FAILED(result))
				{
					csmemset(&input_globals.gamepad_states[gamepad_index], 0, sizeof(input_globals.gamepad_states[gamepad_index]));
				}
			}
		}
	}
}

void input_flush(void)
{
	csmemset(input_globals.key_frames, 0, sizeof(input_globals.key_frames));
	csmemset(input_globals.key_msec, 0, sizeof(input_globals.key_msec));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	csmemset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
	csmemset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
	csmemset(input_globals.gamepad_states, 0, sizeof(input_globals.gamepad_states));
}

void input_suppress(void)
{
	input_globals.suppressed = true;
}

void input_feedback_suppress(bool suppress)
{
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
			match_assert(THIS_FILE, 424, key_code>=0 && key_code<NUMBER_OF_KEYS);
			down = input_globals.key_frames[key_code];
			break;
		}
	}

	return down;
}

word input_key_msec_down(short key_code)
{
	word down = 0;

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
			match_assert(THIS_FILE, 448, key_code>=0 && key_code<NUMBER_OF_KEYS);
			down = input_globals.key_msec[key_code];
			break;
		}
	}

	return down;
}

void input_add_key(unsigned int message, unsigned int wParam, long lParam)
{
	if (input_globals.active)
	{
		key_stroke key;

		key.modifier_flags = 0;
		key.ascii_code = NONE;
		key.key_code = NONE;

		if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
		{
			match_assert(THIS_FILE, 472, wParam>=0 && wParam<NUMBER_OF_VIRTUAL_CODES);
			short key_code = virtual_to_key_table[wParam];
			if (key_code != NONE)
			{
				key.key_code = key_code;
				key.ascii_code = NONE;
			}
		}
		else if (message == WM_CHAR || message == WM_SYSCHAR)
		{
			match_assert(THIS_FILE, 481, wParam>=0 && wParam<NUMBER_OF_ASCII_CODES);
			short key_code = ascii_to_key_table[wParam];
			if (key_code != NONE)
			{
				key.key_code = key_code;
				key.ascii_code = (char)wParam;
			}
		}

		key.repeating = TEST_BIT(lParam, 30);

		if (key.key_code != NONE)
		{
			SET_FLAG(key.modifier_flags, _key_modifier_shift_bit, GetKeyState(VK_SHIFT) & 0x8000);
			SET_FLAG(key.modifier_flags, _key_modifier_control_bit, GetKeyState(VK_CONTROL) & 0x8000);
			SET_FLAG(key.modifier_flags, _key_modifier_alt_bit, GetKeyState(VK_MENU) & 0x8000);

			if (input_globals.buffered_key_write_index < MAXIMUM_BUFFERED_KEYSTROKES)
			{
				input_globals.buffered_keys[input_globals.buffered_key_write_index] = key;
				input_globals.buffered_key_write_index++;
			}

			if (!input_globals.key_frames[key.key_code])
			{
				input_globals.key_frames[key.key_code] = 1;
				input_globals.key_msec[key.key_code] = 1;
			}
		}
	}
}

bool input_peek_key(key_stroke *key)
{
	bool success = false;

	if (input_globals.buffered_key_read_index < input_globals.buffered_key_write_index)
	{
		match_assert(THIS_FILE, 523, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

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
		match_assert(THIS_FILE, 539, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);
		input_globals.buffered_key_read_index++;
	}

	return success;
}

mouse_state const *input_get_mouse_state(void)
{
	mouse_state const *mouse = NULL;

	if (input_globals.mouse_device)
	{
		if (input_globals.suppressed)
		{
			mouse = &input_globals.suppressed_mouse;
		}
		else
		{
			mouse = &input_globals.mouse;
		}
	}

	return mouse;
}

byte input_mouse_button_ticks_down(short button_index)
{
	byte down = 0;

	match_assert(THIS_FILE, 571, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.mouse_device && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_frames[button_index];
	}

	return down;
}

word input_mouse_button_msec_down(short button_index)
{
	word down = 0;

	match_assert(THIS_FILE, 587, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.mouse_device && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_msec[button_index];
	}

	return down;
}

bool input_has_gamepad(short gamepad_index)
{
	match_assert(THIS_FILE, 601, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	return input_globals.gamepad_devices[gamepad_index] != NULL;
}

gamepad_state const *input_get_gamepad_state(short gamepad_index)
{
	gamepad_state const *gamepad = NULL;

	match_assert(THIS_FILE, 611, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (input_globals.gamepad_devices[gamepad_index])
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
	return (e_gamepad_type)0;
}

bool input_gamepad_has_memory_unit(e_memory_unit memory_unit, char *drive_letter)
{
	match_assert(THIS_FILE, 638, drive_letter!=NULL);

	*drive_letter = memory_unit == _memory_unit_hard_drive ? 'C' : 0;

	return memory_unit == _memory_unit_hard_drive;
}

void input_clear_all_rumblers(void)
{
}

void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed)
{
}

void input_vertical_blank_interrupt(void)
{
}

long input_get_memory_units_last_change_time(void)
{
	return 0;
}

void input_get_raw_data_string(char *buffer, short size)
{
}

/* ---------- private code */

static bool input_initialize_mouse(void)
{
	HRESULT result;

	match_assert(THIS_FILE, 678, window_globals.hWnd);

	result = input_globals.direct_input->CreateDevice(GUID_SysMouse, &input_globals.mouse_device, NULL);
	if (SUCCEEDED(result))
	{
		result = input_globals.mouse_device->SetCooperativeLevel(window_globals.hWnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
		if (SUCCEEDED(result))
		{
			result = input_globals.mouse_device->SetDataFormat(&c_dfDIMouse);
			if (FAILED(result))
			{
				input_error(result, "SetDataFormat (mouse)");
			}
		}
		else
		{
			input_error(result, "SetCooperativeLevel (mouse)");
		}
	}
	else
	{
		input_error(result, "CreateDevice (mouse)");
	}

	if (FAILED(result))
	{
		input_dispose_mouse();
	}

	return true;
}

static void input_dispose_mouse(void)
{
	if (input_globals.mouse_device)
	{
		input_globals.mouse_device->Unacquire();
		input_globals.mouse_device->Release();
		input_globals.mouse_device = NULL;
	}
}

static void input_translate_mouse(DIMOUSESTATE const *input, mouse_state *mouse, long elapsed_msec)
{
	mouse->dx = input->lX;
	mouse->dy = input->lY;

	if (input_globals.mouse_wheel_granularity)
	{
		mouse->dw = input->lZ / input_globals.mouse_wheel_granularity;
	}

	short const button_table[NUMBER_OF_MOUSE_BUTTONS] = {0, 2, 1};
	short button_index;

	for (button_index = 0; button_index < NUMBER_OF_MOUSE_BUTTONS; button_index++)
	{
		update_button(&mouse->button_frames[button_index], &mouse->button_msec[button_index], (input->rgbButtons[button_table[button_index]] & 0x80) != 0, elapsed_msec);
	}
}

static void input_dispose_gamepad(short gamepad_index)
{
	match_assert(THIS_FILE, 838, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (input_globals.gamepad_devices[gamepad_index])
	{
		input_globals.gamepad_devices[gamepad_index]->Unacquire();
		input_globals.gamepad_devices[gamepad_index]->Release();
		input_globals.gamepad_devices[gamepad_index] = NULL;
	}
}

static void input_translate_gamepad(DIJOYSTATE const *input, gamepad_state *gamepad, long elapsed_msec)
{
	short button_index;

	for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
	{
		short joystick_button_index = gamepad_button_to_joystick_button_table[button_index];

		if (joystick_button_index != NONE)
		{
			update_button(&gamepad->button_frames[button_index], &gamepad->button_msec[button_index], (input->rgbButtons[joystick_button_index] & 0x80) != 0, elapsed_msec);

			if (button_index >= FIRST_GAMEPAD_ANALOG_BUTTON && button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS)
			{
				gamepad->analog_buttons[button_index] = gamepad->button_frames[button_index] ? UNSIGNED_CHAR_MAX : 0;
			}
		}
	}

	bool up = false;
	bool down = false;
	bool left = false;
	bool right = false;

	switch (input->rgdwPOV[0])
	{
	case 0:
		up = true;
		break;
	case 4500:
		up = true;
		right = true;
		break;
	case 9000:
		right = true;
		break;
	case 13500:
		down = true;
		right = true;
		break;
	case 18000:
		down = true;
		break;
	case 22500:
		left = true;
		down = true;
		break;
	case 27000:
		left = true;
		break;
	case 31500:
		up = true;
		left = true;
		break;
	}

	update_button(&gamepad->button_frames[_gamepad_binary_button_dpad_up], &gamepad->button_msec[_gamepad_binary_button_dpad_up], up, elapsed_msec);
	update_button(&gamepad->button_frames[_gamepad_binary_button_dpad_down], &gamepad->button_msec[_gamepad_binary_button_dpad_down], down, elapsed_msec);
	update_button(&gamepad->button_frames[_gamepad_binary_button_dpad_left], &gamepad->button_msec[_gamepad_binary_button_dpad_left], left, elapsed_msec);
	update_button(&gamepad->button_frames[_gamepad_binary_button_dpad_right], &gamepad->button_msec[_gamepad_binary_button_dpad_right], right, elapsed_msec);

	gamepad->sticks[_gamepad_stick_left].x = translate_stick((word)input->lX, false);
	gamepad->sticks[_gamepad_stick_left].y = translate_stick((word)input->lY, true);
	gamepad->sticks[_gamepad_stick_right].x = translate_stick((word)input->lZ, false);
	gamepad->sticks[_gamepad_stick_right].y = translate_stick((word)input->lRz, true);
}

static short translate_stick(word value, bool invert)
{
	long position = (invert ? UNSIGNED_SHORT_MAX - value : value) - JOYSTICK_AXIS_CENTER;

	if (ABS(position) <= STICK_DEAD_ZONE)
	{
		return 0;
	}

	if (position < SHORT_MIN + STICK_SATURATION_ZONE)
	{
		return SHORT_MIN;
	}

	if (position > SHORT_MAX - STICK_SATURATION_ZONE)
	{
		return SHORT_MAX;
	}

	return (short)position;
}

static void input_error(HRESULT result, char const *format, ...)
{
	static HRESULT last_result = NONE;

	char const *name = "<unknown error>";

	if (result != last_result)
	{
		char errbuf[4096];
		va_list arglist;

		last_result = result;

		va_start(arglist, format);
		cvsnzprintf(errbuf, sizeof(errbuf), format, arglist);
		va_end(arglist);

		switch (result)
		{
		case DIERR_GENERIC:
			name = "DIERR_GENERIC";
			break;
		case DIERR_NOINTERFACE:
			name = "DIERR_NOINTERFACE";
			break;
		case DIERR_UNSUPPORTED:
			name = "DIERR_UNSUPPORTED";
			break;
		case DIERR_NOAGGREGATION:
			name = "DIERR_NOAGGREGATION";
			break;
		case DIERR_DEVICEFULL:
			name = "DIERR_DEVICEFULL";
			break;
		case DIERR_INSUFFICIENTPRIVS:
			name = "DIERR_INSUFFICIENTPRIVS";
			break;
		case DIERR_DEVICENOTREG:
			name = "DIERR_DEVICENOTREG";
			break;
		case DIERR_MOREDATA:
			name = "DIERR_MOREDATA";
			break;
		case DIERR_NOTDOWNLOADED:
			name = "DIERR_NOTDOWNLOADED";
			break;
		case DIERR_HASEFFECTS:
			name = "DIERR_HASEFFECTS";
			break;
		case DIERR_NOTEXCLUSIVEACQUIRED:
			name = "DIERR_NOTEXCLUSIVEACQUIRED";
			break;
		case DIERR_INCOMPLETEEFFECT:
			name = "DIERR_INCOMPLETEEFFECT";
			break;
		case DIERR_NOTBUFFERED:
			name = "DIERR_NOTBUFFERED";
			break;
		case DIERR_EFFECTPLAYING:
			name = "DIERR_EFFECTPLAYING";
			break;
		case DIERR_UNPLUGGED:
			name = "DIERR_UNPLUGGED";
			break;
		case DIERR_OBJECTNOTFOUND:
			name = "DIERR_OBJECTNOTFOUND";
			break;
		case DIERR_MAPFILEFAIL:
			name = "DIERR_MAPFILEFAIL";
			break;
		case DIERR_REPORTFULL:
			name = "DIERR_REPORTFULL";
			break;
		case DIERR_OTHERAPPHASPRIO:
			name = "DIERR_OTHERAPPHASPRIO";
			break;
		case DIERR_NOTINITIALIZED:
			name = "DIERR_NOTINITIALIZED";
			break;
		case DIERR_OUTOFMEMORY:
			name = "DIERR_OUTOFMEMORY";
			break;
		case DIERR_NOTACQUIRED:
			name = "DIERR_NOTACQUIRED";
			break;
		case DIERR_INPUTLOST:
			name = "DIERR_INPUTLOST";
			break;
		case DIERR_ACQUIRED:
			name = "DIERR_ACQUIRED";
			break;
		case DIERR_BADDRIVERVER:
			name = "DIERR_BADDRIVERVER";
			break;
		case DIERR_INVALIDPARAM:
			name = "DIERR_INVALIDPARAM";
			break;
		case DIERR_OLDDIRECTINPUTVERSION:
			name = "DIERR_OLDDIRECTINPUTVERSION";
			break;
		case DIERR_ALREADYINITIALIZED:
			name = "DIERR_ALREADYINITIALIZED";
			break;
		case DIERR_BETADIRECTINPUTVERSION:
			name = "DIERR_BETADIRECTINPUTVERSION";
			break;
		}

		error(_error_silent, "DirectInput: '%s' returned (%s#%d)", errbuf, name, result);
	}
}
