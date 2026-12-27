#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "input/input_devices.h"
#include "input/input_abstraction.h"
#include "interface/user_interface_guide.h"
#include "input/input_windows.h"
#include "input/input_xbox.h"
#include "shell/shell.h"
#include "shell/shell_pc.h"
#include "main/console.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_windows.cpp"

#include <stdlib.h>
#include <windows.h>

extern "C" __declspec(dllimport) HMODULE WINAPI GetModuleHandleA(char const *);
enum : long { E_FAIL = (long)0x80004005 };

#undef memset
extern "C" void *memset(void *, int, size_t);
#define csmemset memset
#include "input/input_dx9_mouse_cursor.h"
#undef csmemset

bool shell_has_external_host(void);

#define VK_MENU 0x12
#define VK_LWIN 0x5B

extern "C" __declspec(dllimport) unsigned int MapVirtualKeyA(unsigned int, unsigned int);
extern "C" __declspec(dllimport) short VkKeyScanW(wchar_t);
bool user_interface_controller_get_rumble_enabled(e_controller_index controller_index);

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_REMAPPED_KEYS = 30,
	MAXIMUM_BUFFERED_KEYSTROKES = 64
};

/* what a stick may be off its center without being in use, the values are those of XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ... */
#define LEFT_STICK_DEAD_ZONE 7849
#define RIGHT_STICK_DEAD_ZONE 8689

/* ---------- types */

struct s_key_remap
{
	short key;
	wchar_t character;
	unsigned long virtual_code;
};

struct s_virtual_code
{
	short key;
	bool valid;
	string_id name;
	word character;
};

struct s_gamepad
{
	bool connected;
	bool just_connected;
	bool just_disconnected;
	gamepad_state state;
};

struct s_gamepad_rumbler
{
	word left_motor_speed;
	word right_motor_speed;
	real left_trigger;
	real right_trigger;
};

struct s_input_globals
{
	bool initialized;
	bool active;
	bool suppressed;
	bool feedback_suppressed;
	unsigned long last_update_time;
	long elapsed_msec;
	byte key_frames[NUMBER_OF_KEYS];
	word key_msec[NUMBER_OF_KEYS];
	bool key_consumed[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
	bool mouse_shared;
	long mouse_wheel_granularity;
	mouse_state mouse;
	mouse_state suppressed_mouse;
	bool cursor_locked;
	point2d cursor_position;
	s_gamepad gamepads[k_number_of_controllers];
	gamepad_state suppressed_gamepad_state;
	s_gamepad_rumbler rumblers[k_number_of_controllers];
	long current_device_index;
	bool enumerate_devices;
	IDirectInput8 *direct_input;
	IDirectInputDevice8 *mouse_device;
	long cursor_state;
	c_dx9_mouse_cursor *mouse_cursor;
};

static_assert(sizeof(s_gamepad) == 0x40);
static_assert(sizeof(s_input_globals) == 0x800);

extern s_input_globals input_globals;
extern long g_simulated_controller_index;
extern s_key_remap g_key_remap[NUMBER_OF_REMAPPED_KEYS];
extern s_virtual_code virtual_code_table[NUMBER_OF_VIRTUAL_CODES];

static long input_get_simulated_gamepad_index(void);
byte key_code_to_virtual_code(short key_code);

long input_get_elapsed_msec(void)
{
	return input_globals.elapsed_msec;
}

bool input_host_is_using_gamepad(e_controller_index controller_index)
{
	return g_host_input_states[controller_index].active_input == 0;
}

bool input_gamepad_is_connected(long gamepad_index)
{
	return input_globals.gamepads[gamepad_index].connected;
}

bool input_is_active(void)
{
	return input_globals.active;
}

void input_request_device_enumeration(void)
{
	if (input_globals.initialized)
	{
		input_globals.enumerate_devices = true;
	}
}

void input_flush(void)
{
	memset(input_globals.key_frames, 0, sizeof(input_globals.key_frames));
	memset(input_globals.key_msec, 0, sizeof(input_globals.key_msec));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	memset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
	memset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
	memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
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
			key_code = key_code_to_virtual_code((short)key_code);

			if (key_code != 0xff)
			{
				down = input_globals.key_frames[key_code];
			}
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
			key_code = key_code_to_virtual_code((short)key_code);

			if (key_code != 0xff)
			{
				down = input_globals.key_msec[key_code];
			}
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
		match_assert(THIS_FILE, 1166, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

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
		match_assert(THIS_FILE, 1182, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);
		input_globals.buffered_key_read_index += 1;
	}

	return success;
}

mouse_state const *input_get_mouse_state(void)
{
	mouse_state const *mouse = NULL;

	if (input_globals.initialized)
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

	match_assert(THIS_FILE, 1229, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.initialized && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_frames[button_index];
	}

	return down;
}

word input_mouse_button_msec_down(short button_index)
{
	word down = 0;

	match_assert(THIS_FILE, 1245, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.initialized && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_msec[button_index];
	}

	return down;
}

bool input_has_gamepad(short gamepad_index, bool *emulated)
{
	bool has_gamepad;

	match_assert(THIS_FILE, 1260, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (emulated)
	{
		*emulated = false;
	}

	has_gamepad = input_globals.gamepads[gamepad_index].connected;

	if (!has_gamepad && gamepad_index == (short)input_get_simulated_gamepad_index())
	{
		if (emulated)
		{
			*emulated = true;
		}

		has_gamepad = true;
	}

	return has_gamepad;
}

gamepad_state const *input_get_gamepad_state(short gamepad_index)
{
	gamepad_state const *gamepad = NULL;

	match_assert(THIS_FILE, 1287, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (input_has_gamepad(gamepad_index, NULL))
	{
		if (input_globals.suppressed)
		{
			gamepad = &input_globals.suppressed_gamepad_state;
		}
		else
		{
			gamepad = &input_globals.gamepads[gamepad_index].state;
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
	match_assert(THIS_FILE, 1314, drive_letter!=NULL);

	*drive_letter = memory_unit == _memory_unit_hard_drive ? 'C' : '\0';

	return memory_unit == _memory_unit_hard_drive;
}

void input_clear_all_rumblers(void)
{
	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_has_gamepad((short)gamepad_index, NULL))
		{
			input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0, 0.0f, 0.0f);
		}
	}
}

/* the tools leave the speeds away */
void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed, real left_trigger, real right_trigger)
{
	match_assert(THIS_FILE, 1337, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (user_interface_controller_get_rumble_enabled((e_controller_index)gamepad_index))
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = left_speed;
		input_globals.rumblers[gamepad_index].right_motor_speed = right_speed;
		input_globals.rumblers[gamepad_index].left_trigger = left_trigger;
		input_globals.rumblers[gamepad_index].right_trigger = right_trigger;
	}
	else
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = 0;
		input_globals.rumblers[gamepad_index].right_motor_speed = 0;
		input_globals.rumblers[gamepad_index].left_trigger = 0.0f;
		input_globals.rumblers[gamepad_index].right_trigger = 0.0f;
	}
}

void input_get_raw_data_string(char *buffer, short size)
{
}

long input_get_memory_units_last_change_time(void)
{
	return 0;
}

static long input_get_simulated_gamepad_index(void)
{
	long simulated_gamepad_index = g_simulated_controller_index;

	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepads[gamepad_index].connected)
		{
			simulated_gamepad_index = NONE;
		}
	}

	return simulated_gamepad_index;
}

/* a button that is consumed counts as released until somebody presses it again */
void update_button(byte *frames, word *msec, bool *consumed, bool down, long elapsed_msec)
{
	if (down && (!consumed || !*consumed))
	{
		*frames = MIN(*frames + 1, UNSIGNED_CHAR_MAX);
		*msec = MIN(*msec + elapsed_msec, UNSIGNED_SHORT_MAX);
	}
	else
	{
		*frames = 0;
		*msec = 0;

		if (consumed && *consumed && !down)
		{
			*consumed = false;
		}
	}
}

void input_initialize_keys(void)
{
	long i;

	for (i = 0; i < NUMBER_OF_VIRTUAL_CODES; i++)
	{
		if (!virtual_code_table[i].valid)
		{
			word character = (word)MapVirtualKeyA(i, 2);

			if (character)
			{
				virtual_code_table[i].valid = true;
				virtual_code_table[i].character = character;
			}
		}
	}

	if (shell_has_external_host())
		return;

	for (i = 0; i < NUMBEROF(g_key_remap); i++)
	{
		match_assert(THIS_FILE, 1677, g_key_remap[i].key == i + FIRST_REMAPPED_KEY);

		g_key_remap[i].virtual_code = VkKeyScanW(g_key_remap[i].character) & 0xff;
		virtual_code_table[g_key_remap[i].virtual_code].key = g_key_remap[i].key;
	}
}

byte key_code_to_virtual_code(short key_code)
{
	byte virtual_code = NONE;

	if (key_code < NUMBER_OF_VIRTUAL_CODES)
	{
		virtual_code = (byte)key_code;
	}
	else if (key_code < 0x105)
	{
		switch (key_code)
		{
		case _key_control:
			virtual_code = VK_CONTROL;
			break;
		case _key_windows:
			virtual_code = VK_LWIN;
			break;
		case _key_alt:
			virtual_code = VK_MENU;
			break;
		default:
			match_vassert(THIS_FILE, 1714, false, "false");
			break;
		}
	}
	else if (key_code >= FIRST_REMAPPED_KEY && key_code < FIRST_REMAPPED_KEY + NUMBER_OF_REMAPPED_KEYS)
	{
		match_vassert(THIS_FILE, 1720, (key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < NUMBEROF(g_key_remap),
			"(key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < _countof( g_key_remap )");
		virtual_code = (byte)g_key_remap[key_code - FIRST_REMAPPED_KEY].virtual_code;
	}

	return virtual_code;
}

void input_set_key_consumed(short key_code, bool consumed)
{
	match_assert(THIS_FILE, 2220, key_code>=0 && key_code<NUMBER_OF_KEYS);

	input_globals.key_consumed[key_code] = consumed;
}

bool input_key_is_consumed(short key_code)
{
	match_assert(THIS_FILE, 2227, key_code>=0 && key_code<NUMBER_OF_KEYS);

	return input_globals.key_consumed[key_code];
}

void input_set_cursor_locked(bool locked)
{
	input_globals.cursor_locked = locked;
}

bool input_cursor_is_locked(void)
{
	return input_globals.cursor_locked;
}

void input_set_cursor_definition(mouse_cursor_definition *cursor_definition)
{
	if (input_globals.mouse_cursor)
	{
		input_globals.mouse_cursor->set_definition(cursor_definition);
	}
}

void input_refresh_cursor(void)
{
	if (input_globals.mouse_cursor)
	{
		input_globals.mouse_cursor->set_bitmap(input_globals.cursor_state);
		input_globals.mouse_cursor->show(input_globals.mouse_shared);
	}
}

void input_set_cursor_state(long state)
{
	match_vassert(THIS_FILE, 2342, state < k_maximum_cursor_bitmaps, "state < k_maximum_cursor_bitmaps");

	input_globals.cursor_state = state;
	input_refresh_cursor();
}

extern bool g_host_input_available[k_number_of_controllers];

template<typename t_code>
static short lookup_key_code(t_code virtual_code)
{
	short key_code = virtual_code;
	if (!g_host_input_available[0] && virtual_code_table[virtual_code].key != NONE)
		key_code = virtual_code_table[virtual_code].key;
	return key_code;
}

short virtual_code_to_key_code(byte virtual_code)
{
	return lookup_key_code((word)virtual_code);
}

extern dinput_device_enumerator *dinput_enumerator;
extern input_device *all_input_devices[k_number_of_controllers + k_maximum_dinput_devices];

void input_update_gamepad_connections(void);
void input_choose_current_device(void);

static void input_poll_devices(void)
{
	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->update();
		}
	}
}

void input_update_devices(void)
{
	if (input_globals.initialized)
	{
		input_poll_devices();
		input_choose_current_device();
		input_update_gamepad_connections();
	}
}

__declspec(noinline) bool input_device_in_use(long index)
{
	bool in_use = false;

	match_assert(THIS_FILE, 593, index < NUMBEROF(all_input_devices));

	if (all_input_devices[index])
	{
		input_device_state state;
		unsigned long result = all_input_devices[index]->get_state(&state);

		if (result == 0)
		{
			if (state.left_trigger ||
				state.right_trigger ||
				abs(state.thumb_left_x) > LEFT_STICK_DEAD_ZONE ||
				abs(state.thumb_left_y) > LEFT_STICK_DEAD_ZONE ||
				abs(state.thumb_right_x) > RIGHT_STICK_DEAD_ZONE ||
				abs(state.thumb_right_y) > RIGHT_STICK_DEAD_ZONE ||
				state.buttons)
			{
				in_use = true;
			}
		}
	}

	return in_use;
}

/* another device takes over as soon as somebody uses it and nobody the current one */
void input_choose_current_device(void)
{
	if (!input_device_in_use(input_globals.current_device_index))
	{
		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			if (device_index != input_globals.current_device_index && input_device_in_use(device_index))
			{
				input_device_vibration vibration_stop = {};
				all_input_devices[device_index]->set_vibration(&vibration_stop);
				input_globals.current_device_index = device_index;
				break;
			}
		}
	}
}

void input_enumerate_devices(void)
{
	if (input_globals.initialized)
	{
		match_assert(THIS_FILE, 663, dinput_enumerator!=NULL);

		dinput_enumerator->enumerate();

		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			all_input_devices[device_index]->refresh();
		}
	}
}

extern void *g_external_gamepad;

void input_update_gamepad_connections(void)
{
	unsigned long device_change_flags = 0;
	s_gamepad *gamepads = input_globals.gamepads;
	short gamepad_index = 0;
	input_device_state InputState;
	unsigned long result = ERROR_DEVICE_NOT_CONNECTED;

	if (all_input_devices[input_globals.current_device_index])
	{
		result = all_input_devices[input_globals.current_device_index]->get_state(&InputState);
	}

	if (g_external_gamepad)
		result = ERROR_SUCCESS;

	if (result == ERROR_SUCCESS || result == ERROR_DEVICE_NOT_CONNECTED)
	{
		bool was_connected = gamepads[gamepad_index].connected;

		gamepads[gamepad_index].connected = result == ERROR_SUCCESS;
		gamepads[gamepad_index].just_connected = !was_connected && gamepads[gamepad_index].connected;
		gamepads[gamepad_index].just_disconnected = was_connected && !gamepads[gamepad_index].connected;
	}

	if (gamepads->just_disconnected)
	{
		device_change_flags |= FLAG(_device_change_controller0_removed_bit);
	}

	if (gamepads->just_connected)
	{
		device_change_flags |= FLAG(_device_change_controller1_inserted_bit);
	}

	input_abstraction_update_device_changes(device_change_flags);
}

void input_error(long result, char const *format, ...);

void input_deactivate(void)
{
	if (input_globals.mouse_device)
	{
		long result = input_globals.mouse_device->Unacquire();

		if (result < 0)
		{
			input_error(result, "Unacquire (mouse)");
		}
	}

	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->unacquire();
		}
	}

	input_globals.active = false;
}

extern void *g_input_window;
extern "C" __declspec(dllimport) void *GetFocus(void);
extern "C" __declspec(dllimport) void *GetForegroundWindow(void);
bool main_time_is_throttled(void);
c_user_interface_guide_state_manager *user_interface_guide_get(void);

bool input_is_suspended(void)
{
	return user_interface_guide_get()->is_showing() ||
		(!shell_has_external_host() && (g_input_window != GetFocus() || g_input_window != GetForegroundWindow())) ||
		main_time_is_throttled();
}

bool input_set_mouse_cooperative_level(bool force);
void input_update_rumblers(void);
void input_dispose_mouse(void);

void input_dispose_mouse(void)
{
	if (input_globals.mouse_device)
	{
		input_globals.mouse_device->Unacquire();
		input_globals.mouse_device->Release();
		input_globals.mouse_device = NULL;
	}

	if (input_globals.mouse_cursor)
	{
		delete input_globals.mouse_cursor;
		input_globals.mouse_cursor = NULL;
	}
}

bool input_initialize_mouse(void)
{
	long result;

	if (shell_has_external_host())
		return false;

	match_vassert(THIS_FILE, 1756, g_input_window, "window_globals.hWnd");

	input_globals.cursor_state = 0;
	input_globals.mouse_cursor = new c_dx9_mouse_cursor();

	result = input_globals.direct_input->CreateDevice(GUID_SysMouse, &input_globals.mouse_device, NULL);
	if (result >= 0)
	{
		result = input_globals.mouse_device->SetDataFormat(&c_dfDIMouse2);
		if (result >= 0)
		{
			result = input_set_mouse_cooperative_level(true) ? 0 : (long)0x80004005;
			if (result >= 0)
			{
			}
			else
			{
				input_error(result, "SetCooperativeLevel (mouse)");
			}
		}
		else
		{
			input_error(result, "SetDataFormat (mouse)");
		}
	}
	else
	{
		input_error(result, "CreateDevice (mouse)");
	}

	if (result < 0)
	{
		input_dispose_mouse();
	}

	return true;
}

void input_unacquire_mouse(void)
{
	input_dispose_mouse();
}

void input_dispose(void)
{
	long device_index;
	short gamepad_index;

	for (device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			input_device_vibration vibration_stop = {};
			all_input_devices[device_index]->set_vibration(&vibration_stop);
		}
	}
	input_update_rumblers();

	for (device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			delete all_input_devices[device_index];
			all_input_devices[device_index] = NULL;
		}
	}

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepads[gamepad_index].connected)
		{
			input_globals.gamepads[gamepad_index].connected = false;
		}
	}

	delete dinput_enumerator;
	input_dispose_mouse();

	if (input_globals.direct_input)
	{
		dinput_device::set_dinput(NULL);
		input_globals.direct_input->Release();
		input_globals.direct_input = NULL;
	}

	xinput_device::unload();
}

#include "interface/user_interface_utilities.h"
#include "tag_files/string_ids.h"

#define WM_KEYDOWN 0x0100
#define WM_SYSKEYDOWN 0x0104
#define WM_CHAR 0x0102
#define WM_SYSCHAR 0x0106
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5

extern "C" __declspec(dllimport) short GetKeyState(int key);
extern "C" __declspec(dllimport) int GetKeyboardState(byte *state);
extern "C" __declspec(dllimport) int SetKeyboardState(byte *state);

void input_add_key(unsigned int message, size_t wParam, __int64 lParam, unsigned long flags)
{
	if (input_globals.active)
	{
		bool extended_character = false;
		byte virtual_code = NONE;
		key_stroke key;

		key.modifier_flags = 0;
		key.ascii_code = NONE;
		key.key_code = NONE;

		if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
		{
			match_assert(THIS_FILE, 1051, wParam>=0 && wParam<NUMBER_OF_VIRTUAL_CODES);

			virtual_code = (byte)wParam;
			key.ascii_code = NONE;
			key.character = NONE;

			if (get_current_language() == _language_german && GetKeyState(VK_CONTROL) && GetKeyState(VK_LMENU))
			{
				/* only what is left of a breakpoint on the right alt key of the German keyboard */
				long a = 10;

				a++;
			}

			if (virtual_code == VK_SHIFT)
			{
				if (GetKeyState(VK_RSHIFT))
				{
					virtual_code = VK_RSHIFT;
				}
				else if (GetKeyState(VK_LSHIFT))
				{
					virtual_code = VK_LSHIFT;
				}
			}

			if (virtual_code == VK_CONTROL)
			{
				if (GetKeyState(VK_LCONTROL))
				{
					virtual_code = VK_LCONTROL;
				}
				else if (GetKeyState(VK_RCONTROL))
				{
					virtual_code = VK_RCONTROL;
				}
			}

			if (virtual_code == VK_MENU)
			{
				if (GetKeyState(VK_RMENU))
				{
					virtual_code = VK_RMENU;
				}
				else if (GetKeyState(VK_LMENU))
				{
					virtual_code = VK_LMENU;
				}
			}

			key.key_code = lookup_key_code(virtual_code);
		}
		else if (message == WM_CHAR || message == WM_SYSCHAR)
		{
			virtual_code = VkKeyScanW((wchar_t)wParam) & 0xff;
			extended_character = (wParam & 0xff00) != 0;

			if (extended_character || wParam >= ' ')
			{
				key.ascii_code = extended_character ? NONE : wParam;
				key.character = (wchar_t)wParam;
				key.key_code = lookup_key_code(virtual_code);
			}
		}

		key.repeating = TEST_BIT(lParam, 30);

		if (key.key_code != NONE || extended_character)
		{
			if (flags && key.key_code != NONE)
			{
				input_globals.key_consumed[virtual_code] = true;
				return;
			}

			SET_FLAG(key.modifier_flags, _key_modifier_shift_bit, GetKeyState(VK_SHIFT) & 0x8000);
			SET_FLAG(key.modifier_flags, _key_modifier_control_bit, GetKeyState(VK_CONTROL) & 0x8000);
			SET_FLAG(key.modifier_flags, _key_modifier_alt_bit, GetKeyState(VK_MENU) & 0x8000);

			if (input_globals.buffered_key_write_index < MAXIMUM_BUFFERED_KEYSTROKES)
			{
				input_globals.buffered_keys[input_globals.buffered_key_write_index] = key;
				input_globals.buffered_key_write_index++;
			}

			if (!input_globals.key_frames[virtual_code])
			{
				input_globals.key_frames[virtual_code] = 1;
				input_globals.key_msec[virtual_code] = 1;
			}
		}
	}

	{
		byte pKeybState[NUMBER_OF_VIRTUAL_CODES];

		GetKeyboardState(pKeybState);
		pKeybState[VK_RSHIFT] = 0;
		pKeybState[VK_LSHIFT] = 0;
		pKeybState[VK_LCONTROL] = 0;
		pKeybState[VK_RCONTROL] = 0;
		pKeybState[VK_RMENU] = 0;
		pKeybState[VK_LMENU] = 0;
		SetKeyboardState(pKeybState);
	}
}

// Inferred host interface for input polling, keyboard labels and controller connection checks.
struct s_input_host
{
#define INPUT_HOST_SLOT(n) virtual void unknown_##n() = 0
	INPUT_HOST_SLOT(0); INPUT_HOST_SLOT(1); INPUT_HOST_SLOT(2); INPUT_HOST_SLOT(3);
	INPUT_HOST_SLOT(4); INPUT_HOST_SLOT(5); INPUT_HOST_SLOT(6); INPUT_HOST_SLOT(7);
	INPUT_HOST_SLOT(8); INPUT_HOST_SLOT(9); INPUT_HOST_SLOT(10); INPUT_HOST_SLOT(11);
	INPUT_HOST_SLOT(12); INPUT_HOST_SLOT(13); INPUT_HOST_SLOT(14); INPUT_HOST_SLOT(15);
	INPUT_HOST_SLOT(16); INPUT_HOST_SLOT(17); INPUT_HOST_SLOT(18); INPUT_HOST_SLOT(19);
	INPUT_HOST_SLOT(20); INPUT_HOST_SLOT(21); INPUT_HOST_SLOT(22); INPUT_HOST_SLOT(23);
	INPUT_HOST_SLOT(24); INPUT_HOST_SLOT(25); INPUT_HOST_SLOT(26); INPUT_HOST_SLOT(27);
	INPUT_HOST_SLOT(28); INPUT_HOST_SLOT(29); INPUT_HOST_SLOT(30); INPUT_HOST_SLOT(31);
	INPUT_HOST_SLOT(32); INPUT_HOST_SLOT(33); INPUT_HOST_SLOT(34); INPUT_HOST_SLOT(35);
	virtual bool poll_input(long gamepad_index, s_host_input_state *state) = 0;
	INPUT_HOST_SLOT(37); INPUT_HOST_SLOT(38); INPUT_HOST_SLOT(39);
	INPUT_HOST_SLOT(40); INPUT_HOST_SLOT(41); INPUT_HOST_SLOT(42); INPUT_HOST_SLOT(43);
	INPUT_HOST_SLOT(44); INPUT_HOST_SLOT(45); INPUT_HOST_SLOT(46); INPUT_HOST_SLOT(47);
	INPUT_HOST_SLOT(48); INPUT_HOST_SLOT(49); INPUT_HOST_SLOT(50); INPUT_HOST_SLOT(51);
	INPUT_HOST_SLOT(52);
	virtual utf8 const *get_localized_string(char const *) = 0;
	INPUT_HOST_SLOT(54); INPUT_HOST_SLOT(55); INPUT_HOST_SLOT(56); INPUT_HOST_SLOT(57);
	INPUT_HOST_SLOT(58); INPUT_HOST_SLOT(59); INPUT_HOST_SLOT(60); INPUT_HOST_SLOT(61);
	INPUT_HOST_SLOT(62); INPUT_HOST_SLOT(63); INPUT_HOST_SLOT(64); INPUT_HOST_SLOT(65);
	INPUT_HOST_SLOT(66); INPUT_HOST_SLOT(67); INPUT_HOST_SLOT(68); INPUT_HOST_SLOT(69);
	INPUT_HOST_SLOT(70); INPUT_HOST_SLOT(71); INPUT_HOST_SLOT(72); INPUT_HOST_SLOT(73);
	INPUT_HOST_SLOT(74); INPUT_HOST_SLOT(75); INPUT_HOST_SLOT(76); INPUT_HOST_SLOT(77);
	INPUT_HOST_SLOT(78); INPUT_HOST_SLOT(79); INPUT_HOST_SLOT(80); INPUT_HOST_SLOT(81);
	INPUT_HOST_SLOT(82); INPUT_HOST_SLOT(83); INPUT_HOST_SLOT(84); INPUT_HOST_SLOT(85);
	INPUT_HOST_SLOT(86); INPUT_HOST_SLOT(87);
#undef INPUT_HOST_SLOT
	virtual bool get_input_state(void *, void *, void *, long gamepad_index) = 0;
};

extern s_input_host *g_input_host;

void input_get_key_name(short key_code, c_static_wchar_string<512> *name)
{
	c_static_wchar_string<512> key_string;
	byte virtual_key = key_code_to_virtual_code(key_code);
	s_virtual_code const *entry = &virtual_code_table[virtual_key];

	switch (key_code)
	{
	case _key_left_bracket:
		if (get_current_language() == _language_german)
		{
			user_interface_global_string_get(_string_id_key_beta, &key_string);
			name->set(key_string);
		}
		break;
	case _key_backslash:
		if (get_current_language() == _language_japanese)
		{
			user_interface_global_string_get(_string_id_key_yen, &key_string);
			name->set(key_string);
		}
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_asterisk, &key_string);
			name->set(key_string);
		}
		break;
	case _key_right_bracket:
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_acute, &key_string);
			name->set(key_string);
		}
		break;
	case _key_forwardslash:
		if (get_current_language() == _language_italian)
		{
			user_interface_global_string_get(_string_id_key_grave_u, &key_string);
			name->set(key_string);
		}
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_colon, &key_string);
			name->set(key_string);
		}
		break;
	case _key_quote:
		if (get_current_language() == _language_italian)
		{
			user_interface_global_string_get(_string_id_key_grave_a, &key_string);
			name->set(key_string);
		}
		break;
	case _key_colon:
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_dollar, &key_string);
			name->set(key_string);
		}
		if (get_current_language() == _language_italian)
		{
			user_interface_global_string_get(_string_id_key_grave_e, &key_string);
			name->set(key_string);
		}
		break;
	case 0xdf:
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_exclamation, &key_string);
			name->set(key_string);
		}
		break;
	case _key_backquote:
		if (get_current_language() == _language_italian)
		{
			user_interface_global_string_get(_string_id_key_grave_o, &key_string);
			name->set(key_string);
			break;
		}
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_grave_u, &key_string);
			name->set(key_string);
			break;
		}
		[[fallthrough]];
	default:
		if (virtual_key != 0xff && entry->valid)
		{
			if (entry->name != NONE)
			{
				user_interface_global_string_get(entry->name, &key_string);
				name->set(key_string);
				return;
			}
			if (entry->character != 0)
			{
				wchar_t character_string[2] = { entry->character, 0 };
				name->set(character_string);
				return;
			}
		}
		user_interface_global_string_get((string_id)NONE, &key_string);
		name->set(key_string);
		break;
	case 0xC0:
		if (shell_has_external_host())
		{
			wchar_t tilde[128];
			utf8_string_to_wchar_string(g_input_host->get_localized_string("Tilde"), tilde, NUMBEROF(tilde));
			name->set(tilde);
		}
		break;
	}
}

enum
{
	WM_LBUTTONDOWN = 0x0201,
	WM_LBUTTONUP = 0x0202,
	WM_MBUTTONDOWN = 0x0207,
	WM_MBUTTONUP = 0x0208
};

void input_mouse_button_message(unsigned int message)
{
	switch (message)
	{
	case WM_LBUTTONDOWN:
		input_globals.mouse.button_frames[_mouse_button_left] = 1;
		input_globals.mouse.button_msec[_mouse_button_left] = 1;
		break;
	case WM_MBUTTONDOWN:
		input_globals.mouse.button_frames[_mouse_button_middle] = 1;
		input_globals.mouse.button_msec[_mouse_button_middle] = 1;
		break;
	case WM_MBUTTONUP:
		input_globals.mouse.button_frames[_mouse_button_middle] = 0;
		input_globals.mouse.button_msec[_mouse_button_middle] = 0;
		break;
	case WM_LBUTTONUP:
		input_globals.mouse.button_frames[_mouse_button_left] = 0;
		input_globals.mouse.button_msec[_mouse_button_left] = 0;
		break;
	}
}

void input_acquire_mouse(void)
{
	if (!input_globals.mouse_device)
	{
		input_initialize_mouse();
	}
}

unsigned long system_milliseconds(void);

void input_activate(void)
{
	input_globals.last_update_time = system_milliseconds();
	input_globals.elapsed_msec = 0;
	input_globals.active = true;

	if (input_globals.mouse_device)
	{
		long result = input_globals.mouse_device->Acquire();

		if (result >= 0)
		{
			DIPROPDWORD header;

			header.diph.dwSize = sizeof(header);
			header.diph.dwHeaderSize = sizeof(header.diph);
			header.diph.dwObj = DIMOFS_Z;
			header.diph.dwHow = DIPH_BYOFFSET;

			if (input_globals.mouse_device->GetProperty(DIPROP_GRANULARITY, &header.diph) >= 0)
			{
				input_globals.mouse_wheel_granularity = header.dwData;
			}
		}
		else
		{
			input_error(result, "Acquire (mouse)");
		}
	}

	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->acquire();
		}
	}
}

#include "rasterizer/rasterizer_globals.h"

extern "C" __declspec(dllimport) int GetCursorPos(POINT *point);
extern "C" __declspec(dllimport) int ScreenToClient(void *window, POINT *point);
extern "C" __declspec(dllimport) int GetWindowRect(void *window, RECT *rect);
extern "C" __declspec(dllimport) int GetClientRect(void *window, RECT *rect);

void input_get_cursor_position(point2d *point)
{
	bool success = false;

	match_assert(THIS_FILE, 2254, point!=NULL);

	if (!input_cursor_is_locked() && g_input_window == GetFocus() && g_input_window == GetForegroundWindow() && !main_time_is_throttled())
	{
		POINT coords = { 0 };

		if (GetCursorPos(&coords))
		{
			if (ScreenToClient(g_input_window, &coords))
			{
				if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
				{
					RECT WindowRect;
					RECT ClientRect;

					GetWindowRect(g_input_window, &WindowRect);
					GetClientRect(g_input_window, &ClientRect);

					long border_width = (WindowRect.right - WindowRect.left) - (ClientRect.right - ClientRect.left);
					long border_height = (WindowRect.bottom - WindowRect.top) - (ClientRect.bottom - ClientRect.top);

					coords.x += (short)border_width;
					coords.y += (short)border_height;
				}

				point->x = (short)PIN(coords.x, 0, rasterizer_globals.width);
				point->y = (short)PIN(coords.y, 0, rasterizer_globals.height);
				input_globals.cursor_position = *point;
				success = true;
			}
			else
			{
				long last_error = GetLastError();

				error(_error_silent, "INPUT: ScreenToClient failed (0x%x) to convert screen coordinates to window coordinates", last_error);
			}
		}
		else
		{
			long last_error = GetLastError();

			error(_error_silent, "INPUT: GetCursorPos failed (0x%x) to get the current screen coordinates of the cursor", last_error);
		}
	}

	if (!success)
	{
		*point = input_globals.cursor_position;
	}
}

void input_error(HRESULT result, char const *format, ...)
{
	static HRESULT last_result = DIERR_GENERIC;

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
		case DIERR_OLDDIRECTINPUTVERSION:
			name = "DIERR_OLDDIRECTINPUTVERSION";
			break;
		case DIERR_BETADIRECTINPUTVERSION:
			name = "DIERR_BETADIRECTINPUTVERSION";
			break;
		case DIERR_BADDRIVERVER:
			name = "DIERR_BADDRIVERVER";
			break;
		case DIERR_DEVICENOTREG:
			name = "DIERR_DEVICENOTREG";
			break;
		case DIERR_OBJECTNOTFOUND:
			name = "DIERR_OBJECTNOTFOUND";
			break;
		case DIERR_INVALIDPARAM:
			name = "DIERR_INVALIDPARAM";
			break;
		case DIERR_NOINTERFACE:
			name = "DIERR_NOINTERFACE";
			break;
		case DIERR_GENERIC:
			name = "DIERR_GENERIC";
			break;
		case DIERR_OUTOFMEMORY:
			name = "DIERR_OUTOFMEMORY";
			break;
		case DIERR_UNSUPPORTED:
			name = "DIERR_UNSUPPORTED";
			break;
		case DIERR_NOTINITIALIZED:
			name = "DIERR_NOTINITIALIZED";
			break;
		case DIERR_ALREADYINITIALIZED:
			name = "DIERR_ALREADYINITIALIZED";
			break;
		case DIERR_NOAGGREGATION:
			name = "DIERR_NOAGGREGATION";
			break;
		case DIERR_OTHERAPPHASPRIO:
			name = "DIERR_OTHERAPPHASPRIO";
			break;
		case DIERR_INPUTLOST:
			name = "DIERR_INPUTLOST";
			break;
		case DIERR_ACQUIRED:
			name = "DIERR_ACQUIRED";
			break;
		case DIERR_NOTACQUIRED:
			name = "DIERR_NOTACQUIRED";
			break;
		case DIERR_INSUFFICIENTPRIVS:
			name = "DIERR_INSUFFICIENTPRIVS";
			break;
		case DIERR_DEVICEFULL:
			name = "DIERR_DEVICEFULL";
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
		case DIERR_REPORTFULL:
			name = "DIERR_REPORTFULL";
			break;
		case DIERR_MAPFILEFAIL:
			name = "DIERR_MAPFILEFAIL";
			break;
		}

		error(_error_silent, "DirectInput: '%s' returned (%s#%d)", errbuf, name, result);
	}
}

bool input_initialize(void)
{
	HRESULT result;
	bool xinput_loaded;

	if (shell_has_external_host())
	{
		input_globals.initialized = true;
		input_globals.last_update_time = system_milliseconds();
		input_globals.elapsed_msec = 0;
		input_globals.active = true;
		input_initialize_keys();

		for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
		{
			all_input_devices[gamepad_index] = new host_input_device(gamepad_index);
		}

		for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
		{
			input_globals.gamepads[gamepad_index].connected = g_input_host->get_input_state(NULL, NULL, NULL, gamepad_index);
		}

		return true;
	}

	match_assert(THIS_FILE, 368, !input_globals.direct_input);
	if (!window_globals.hInstance)
	{
		window_globals.hInstance = GetModuleHandleA(NULL);
	}
	match_assert(THIS_FILE, 373, window_globals.hInstance);

	result = DirectInput8Create(window_globals.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (void **)&input_globals.direct_input, NULL);
	if (SUCCEEDED(result))
	{
		dinput_device::set_dinput(input_globals.direct_input);
		xinput_loaded = xinput_device::load();

		if (!xinput_loaded)
		{
			result = E_FAIL;
		}
	}

	if (SUCCEEDED(result))
	{
		long device_index;

		input_initialize_mouse();
		dinput_enumerator = new dinput_device_enumerator(input_globals.direct_input);

		device_index = 0;

		for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++, device_index++)
		{
			all_input_devices[device_index] = new xinput_device(gamepad_index);
		}

		for (long joystick_index = 0; joystick_index < k_maximum_dinput_devices; joystick_index++, device_index++)
		{
			dinput_device *device = new dinput_device();

			all_input_devices[device_index] = device;
			dinput_enumerator->add_device(device);
		}

		input_globals.current_device_index = 0;
		dinput_enumerator->enumerate();
		input_globals.enumerate_devices = false;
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

	input_initialize_keys();

	return input_globals.initialized;
}

bool user_interface_is_active(void);
extern void **g_input_window_override;

bool input_set_mouse_cooperative_level(bool force)
{
	bool success = false;
	bool shared = user_interface_is_active() || user_interface_guide_get()->is_showing();

	if (input_globals.mouse_device && (input_globals.mouse_shared != shared || force))
	{
		if (shell_application_type() == _shell_application_game)
		{
			input_deactivate();
		}

		unsigned long flags = (shared ? DISCL_NONEXCLUSIVE : DISCL_EXCLUSIVE) | DISCL_FOREGROUND;
		HRESULT result = input_globals.mouse_device->SetCooperativeLevel(g_input_window_override ? *g_input_window_override : g_input_window, flags);

		if (SUCCEEDED(result))
		{
			if (shell_application_type() == _shell_application_game)
			{
				input_activate();
			}

			input_globals.mouse_shared = shared;
			success = true;
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool game_in_progress(void);
bool game_time_get_paused(void);
extern bool g_display_rumble_status_lines;
extern s_status_line g_rumble_status_lines[k_number_of_controllers];
extern input_device_vibration input_vibrations[k_number_of_controllers];

void input_update_rumblers(void)
{
	bool suppress_all = !input_globals.active || input_globals.feedback_suppressed || input_globals.suppressed || console_is_active();

	if (!game_in_progress())
	{
		suppress_all = true;
	}
	else if (game_time_get_paused())
	{
		suppress_all = true;
	}

	for (short gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (g_display_rumble_status_lines)
		{
			g_rumble_status_lines[gamepad_index].text.clear();
		}

		bool suppressed = suppress_all || (shell_has_external_host() && g_host_input_states[gamepad_index].active_input == 1);
		gamepad_input_preferences preferences;
		input_abstraction_get_controller_preferences((e_controller_index)gamepad_index, &preferences);
		if (preferences.active_input != _input_type_gamepad)
		{
			suppressed = true;
		}

		if (input_globals.gamepads[gamepad_index].connected)
		{
			input_vibrations[gamepad_index].left_motor_speed = suppressed ? 0 : input_globals.rumblers[gamepad_index].left_motor_speed;
			input_vibrations[gamepad_index].right_motor_speed = suppressed ? 0 : input_globals.rumblers[gamepad_index].right_motor_speed;
			input_vibrations[gamepad_index].left_trigger = (word)(suppressed ? 0.0f : input_globals.rumblers[gamepad_index].left_trigger);
			input_vibrations[gamepad_index].right_trigger = (word)(suppressed ? 0.0f : input_globals.rumblers[gamepad_index].right_trigger);

			if (g_display_rumble_status_lines)
			{
				real left = ((real)input_vibrations[gamepad_index].left_motor_speed) / 65535.0f;
				real right = ((real)input_vibrations[gamepad_index].right_motor_speed) / 65535.0f;

				g_rumble_status_lines[gamepad_index].text.print("#%d %.2f,%.2f", gamepad_index, left, right);
			}

			if (all_input_devices[gamepad_index])
			{
				all_input_devices[gamepad_index]->set_vibration(&input_vibrations[gamepad_index]);
			}
		}
	}
}

extern "C" __declspec(dllimport) short GetAsyncKeyState(int);
#define VK_SCROLL 0x91

void input_update_keys(long elapsed_msec)
{
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;

	if (shell_has_external_host())
	{
		for (short key_index = 0; key_index < NUMBER_OF_VIRTUAL_CODES; ++key_index)
		{
			byte code = (byte)key_index;
			update_button(&input_globals.key_frames[code], &input_globals.key_msec[code],
				&input_globals.key_consumed[code], g_host_input_states[0].keys[code], elapsed_msec);
		}
	}
	else
	{
		for (long virtual_code = 0; virtual_code < NUMBER_OF_VIRTUAL_CODES; virtual_code++)
		{
			if (virtual_code == VK_SCROLL || virtual_code == 255)
			{
				continue;
			}

			short key_state = GetAsyncKeyState(virtual_code);
			bool down = (key_state & 0x8000) != 0;
			update_button(&input_globals.key_frames[virtual_code], &input_globals.key_msec[virtual_code],
				&input_globals.key_consumed[virtual_code], down, elapsed_msec);
		}
	}
}

static void input_translate_mouse(DIMOUSESTATE2 const *input, mouse_state *mouse, long elapsed_msec)
{
	mouse->dx = input->lX;
	mouse->dy = input->lY;

	if (input_globals.mouse_wheel_granularity)
	{
		mouse->dw = input->lZ / input_globals.mouse_wheel_granularity;
	}
	else
	{
		mouse->dw = input->lZ;
	}

	short const button_table[NUMBER_OF_MOUSE_BUTTONS] = {0, 2, 1, 3, 4, 5, 6, 7};
	short button_index;

	for (button_index = 0; button_index < NUMBER_OF_MOUSE_BUTTONS; button_index++)
	{
		bool down = (input->rgbButtons[button_table[button_index]] & 0x80) != 0;

		update_button(&mouse->button_frames[button_index], &mouse->button_msec[button_index], NULL, down, elapsed_msec);
	}
}
dword g_host_mouse_button_masks[NUMBER_OF_MOUSE_BUTTONS] = { 1, 4, 2, 8, 16, 32, 64, 128 };

static void input_translate_host_mouse(s_host_input_state const *input, mouse_state *mouse, long elapsed_msec)
{
	mouse->dx = input->mouse_dx;
	mouse->dy = input->mouse_dy;
	mouse->dw = input->mouse_dw;

	for (short button_index = 0; button_index < NUMBER_OF_MOUSE_BUTTONS; ++button_index)
	{
		bool down = (input->mouse_buttons & g_host_mouse_button_masks[button_index]) != 0;
		update_button(&mouse->button_frames[button_index], &mouse->button_msec[button_index], NULL, down, elapsed_msec);
	}
}

bool game_in_editor(void);
void input_update_gamepads(long elapsed_msec);

void input_update(void)
{
	bool update_mouse_and_keys = game_in_editor() || shell_has_external_host() ||
		(g_input_window == GetFocus() && g_input_window == GetForegroundWindow() && !main_time_is_throttled());
	bool active = input_globals.active;
	memset(g_host_input_available, 0, sizeof(g_host_input_available));
	if (game_in_editor() && !active)
	{
		active = true;
		update_mouse_and_keys = false;
	}

	if (input_globals.initialized && active)
	{
		if (input_globals.enumerate_devices)
		{
			input_globals.enumerate_devices = false;
			input_enumerate_devices();
		}

		unsigned long time = system_milliseconds();
		long elapsed_msec = PIN((long)(time - input_globals.last_update_time), 0, 100);
		input_globals.elapsed_msec = elapsed_msec;
		input_globals.suppressed = false;
		input_globals.last_update_time = time;

		if (shell_has_external_host())
		{
			for (short i = 0; i < k_number_of_controllers; ++i)
			{
				g_host_input_available[i] = g_input_host->poll_input(i, &g_host_input_states[i]);
				input_globals.gamepads[i].connected = g_host_input_available[i] && g_host_input_states[i].active_input == 0;
			}
		}

		input_poll_devices();
		input_choose_current_device();
		input_update_gamepad_connections();
		input_set_mouse_cooperative_level(false);

		if (update_mouse_and_keys)
		{
			input_update_keys(elapsed_msec);
			if (input_globals.mouse_device || g_host_input_available[0])
			{
				if (shell_has_external_host())
				{
					input_translate_host_mouse(&g_host_input_states[0], &input_globals.mouse, elapsed_msec);
				}
				else
				{
					DIMOUSESTATE2 mouse;
					HRESULT result = input_globals.mouse_device->GetDeviceState(sizeof(mouse), &mouse);

					switch (result)
					{
					case DI_OK:
						input_translate_mouse(&mouse, &input_globals.mouse, elapsed_msec);
						break;
					case DIERR_INPUTLOST:
					case DIERR_NOTACQUIRED:
						input_globals.mouse_device->Acquire();
						break;
					default:
						input_error(result, "GetDeviceState (mouse)");
						break;
					}

					if (FAILED(result))
					{
						memset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
					}
				}
			}
		}
		else
		{
			memset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
		}

		input_update_gamepads(elapsed_msec);
		input_update_rumblers();
	}
	else
	{
		for (long key_code = 0; key_code < NUMBER_OF_KEYS; key_code++)
		{
			input_globals.key_consumed[key_code] = true;
		}

		if (input_globals.initialized)
		{
			input_poll_devices();
			input_choose_current_device();
			input_update_gamepad_connections();
		}

		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			if (all_input_devices[device_index])
			{
				input_device_vibration vibration_stop = {};
				all_input_devices[device_index]->set_vibration(&vibration_stop);
			}
		}
	}
}
