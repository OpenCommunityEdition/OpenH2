/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_time.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_devices.h"
#include "input/input_dx9_mouse_cursor.h"
#include "input/input_windows.h"
#include "input/input_xbox.h"
#ifndef TAG_BUILD
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_utilities.h"
#endif
#include "main/console.h"
#include "main/main_time.h"
#ifndef TAG_BUILD
/* some header with a type aligned to 16 bytes was here: no parameter is passed in ebx; which one is not known */
#include "rasterizer/dx9/rasterizer_dx9.h"
#endif
#include "rasterizer/rasterizer_globals.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/string_ids.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\input\\input_windows.cpp"

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_REMAPPED_KEYS = 30,
	MAXIMUM_BUFFERED_KEYSTROKES = 64
};

/* what a stick may be off its center without being in use, the values are those of XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ... */
#define LEFT_STICK_DEAD_ZONE 7849
#define RIGHT_STICK_DEAD_ZONE 8689

#define ANALOG_BUTTON_RELEASE_RANGE 32
#define ANALOG_BUTTON_PRESS_RANGE 64

#define MAXIMUM_ELAPSED_MSEC 100
#define SCREEN_SAVER_MSEC 15000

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

struct s_input_globals
{
	bool initialized;
	bool active;
	bool suppressed;
	bool feedback_suppressed;
	unsigned long last_update_time;
	long elapsed_msec;
	LPDIRECTINPUT8 direct_input;
	byte key_frames[NUMBER_OF_KEYS];
	word key_msec[NUMBER_OF_KEYS];
	bool key_consumed[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
	LPDIRECTINPUTDEVICE8 mouse_device;
	bool mouse_shared;
	long mouse_wheel_granularity;
	mouse_state mouse;
	mouse_state suppressed_mouse;
	bool cursor_locked;
	point2d cursor_position;
	long cursor_state;
	c_dx9_mouse_cursor *mouse_cursor;
	s_gamepad gamepads[k_number_of_controllers];
	gamepad_state suppressed_gamepad_state;
	input_device_vibration rumblers[k_number_of_controllers];
	long current_device_index;
	bool enumerate_devices;
};

#ifndef TAG_BUILD
#endif

/* ---------- prototypes */

bool input_device_in_use(long index);
static void input_choose_current_device(void);
static void input_stop_vibration(long device_index);
#ifndef TAG_BUILD
static void input_stop_all_vibrations(void);
#endif
static long input_get_simulated_gamepad_index(void);
static void input_initialize_keys(void);
static byte key_code_to_virtual_code(short key_code);
static short virtual_code_to_key_code(byte virtual_code);
static bool input_initialize_mouse(void);
static void input_dispose_mouse(void);
static void input_translate_mouse(DIMOUSESTATE2 const *input, mouse_state *mouse, long elapsed_msec);
static void input_poll_devices(void);
static bool input_set_mouse_cooperative_level(bool force);
static void input_update_gamepad_connections(void);
static void input_update_gamepads(long elapsed_msec);
static short remove_dead_zone(short value, short dead_range);
static void update_analog_button_threshold(byte *threshold, bool down, byte value);
static void input_update_rumblers(void);
static void input_error(HRESULT result, char const *format, ...);

/* ---------- globals */

static input_device_vibration input_vibrations[k_number_of_controllers];
static dinput_device_enumerator *dinput_enumerator;

/* the controllers of xinput, behind them those that only DirectInput knows */
static input_device *all_input_devices[k_number_of_controllers + k_maximum_dinput_devices];

static s_input_globals input_globals;

bool g_display_rumble_status_lines;
long g_simulated_controller_index;
s_status_line g_rumble_status_lines[k_number_of_controllers];

/* The keys whose place depends on the layout of the keyboard, with their character. */
static s_key_remap g_key_remap[NUMBER_OF_REMAPPED_KEYS] =
{
	{ _key_backquote, '`', NONE },
	{ _key_dash, '-', NONE },
	{ _key_left_bracket, '[', NONE },
	{ _key_right_bracket, ']', NONE },
	{ _key_backslash, '\\', NONE },
	{ _key_semicolon, ';', NONE },
	{ _key_apostrophe, '\'', NONE },
	{ _key_comma, ',', NONE },
	{ _key_period, '.', NONE },
	{ _key_forwardslash, '/', NONE },
	{ _key_equal, '=', NONE },
	{ _key_plus, '+', NONE },
	{ _key_caret, '^', NONE },
	{ _key_dollar, '$', NONE },
	{ _key_asterisk, '*', NONE },
	{ _key_colon, ':', NONE },
	{ _key_exclamation, '!', NONE },
	{ _key_ampersand, '&', NONE },
	{ _key_quote, '"', NONE },
	{ _key_u_umlaut, 0xfc, NONE },
	{ _key_o_umlaut, 0xf6, NONE },
	{ _key_a_umlaut, 0xe4, NONE },
	{ _key_sharp_s, 0xdf, NONE },
	{ _key_u_grave, 0xf9, NONE },
	{ _key_n_tilde, 0xf1, NONE },
	{ _key_acute, 0xb4, NONE },
	{ _key_e_grave, 0xe8, NONE },
	{ _key_o_grave, 0xf2, NONE },
	{ _key_a_grave, 0xe0, NONE },
	{ _key_c_cedilla, 0xe7, NONE }
};

/* What the virtual key codes mean. input_initialize_keys fills in what depends on the layout of the keyboard. */
static s_virtual_code virtual_code_table[NUMBER_OF_VIRTUAL_CODES] =
{
	/* 0x00 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x01 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x02 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x03 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x04 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x05 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x06 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x07 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x08 */ { _key_backspace, true, _string_id_key_backspace, 0 },
	/* 0x09 */ { _key_tab, true, _string_id_key_tab, 0 },
	/* 0x0a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x0b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x0c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x0d */ { _key_return, true, _string_id_key_return, 0 },
	/* 0x0e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x0f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x10 */ { _key_shift, true, _string_id_key_left_shift, 0 },
	/* 0x11 */ { _key_control, true, _string_id_key_left_control, 0 },
	/* 0x12 */ { _key_left_alt, true, _string_id_key_left_alt, 0 },
	/* 0x13 */ { _key_pause, true, _string_id_key_pause, 0 },
	/* 0x14 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x15 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x16 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x17 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x18 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x19 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x1a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x1b */ { _key_escape, true, _string_id_key_escape, 0 },
	/* 0x1c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x1d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x1e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x1f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x20 */ { _key_space, true, _string_id_key_space, 0 },
	/* 0x21 */ { _key_page_up, true, _string_id_key_page_up, 0 },
	/* 0x22 */ { _key_page_down, true, _string_id_key_page_down, 0 },
	/* 0x23 */ { _key_end, true, _string_id_key_end, 0 },
	/* 0x24 */ { _key_home, true, _string_id_key_home, 0 },
	/* 0x25 */ { _key_left_arrow, true, _string_id_key_left_arrow, 0 },
	/* 0x26 */ { _key_up_arrow, true, _string_id_key_up_arrow, 0 },
	/* 0x27 */ { _key_right_arrow, true, _string_id_key_right_arrow, 0 },
	/* 0x28 */ { _key_down_arrow, true, _string_id_key_down_arrow, 0 },
	/* 0x29 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x2a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x2b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x2c */ { _key_print_screen, true, _string_id_key_print_screen, 0 },
	/* 0x2d */ { _key_insert, true, _string_id_key_insert, 0 },
	/* 0x2e */ { _key_delete, true, _string_id_key_delete, 0 },
	/* 0x2f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x30 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x31 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x32 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x33 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x34 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x35 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x36 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x37 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x38 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x39 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x3f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x40 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x41 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x42 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x43 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x44 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x45 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x46 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x47 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x48 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x49 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x4f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x50 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x51 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x52 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x53 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x54 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x55 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x56 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x57 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x58 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x59 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x5a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x5b */ { _key_left_windows, true, _string_id_key_left_windows, 0 },
	/* 0x5c */ { _key_right_windows, true, _string_id_key_right_windows, 0 },
	/* 0x5d */ { _key_menu, true, _string_id_key_menu, 0 },
	/* 0x5e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x5f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x60 */ { _keypad_0, true, _string_id_keypad_0, 0 },
	/* 0x61 */ { _keypad_1, true, _string_id_keypad_1, 0 },
	/* 0x62 */ { _keypad_2, true, _string_id_keypad_2, 0 },
	/* 0x63 */ { _keypad_3, true, _string_id_keypad_3, 0 },
	/* 0x64 */ { _keypad_4, true, _string_id_keypad_4, 0 },
	/* 0x65 */ { _keypad_5, true, _string_id_keypad_5, 0 },
	/* 0x66 */ { _keypad_6, true, _string_id_keypad_6, 0 },
	/* 0x67 */ { _keypad_7, true, _string_id_keypad_7, 0 },
	/* 0x68 */ { _keypad_8, true, _string_id_keypad_8, 0 },
	/* 0x69 */ { _keypad_9, true, _string_id_keypad_9, 0 },
	/* 0x6a */ { _keypad_multiply, true, _string_id_keypad_multiply, 0 },
	/* 0x6b */ { _keypad_add, true, _string_id_keypad_add, 0 },
	/* 0x6c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x6d */ { _keypad_subtract, true, _string_id_keypad_subtract, 0 },
	/* 0x6e */ { _keypad_decimal, true, _string_id_keypad_decimal, 0 },
	/* 0x6f */ { _keypad_divide, true, _string_id_keypad_divide, 0 },
	/* 0x70 */ { _key_f1, true, _string_id_key_f1, 0 },
	/* 0x71 */ { _key_f2, true, _string_id_key_f2, 0 },
	/* 0x72 */ { _key_f3, true, _string_id_key_f3, 0 },
	/* 0x73 */ { _key_f4, true, _string_id_key_f4, 0 },
	/* 0x74 */ { _key_f5, true, _string_id_key_f5, 0 },
	/* 0x75 */ { _key_f6, true, _string_id_key_f6, 0 },
	/* 0x76 */ { _key_f7, true, _string_id_key_f7, 0 },
	/* 0x77 */ { _key_f8, true, _string_id_key_f8, 0 },
	/* 0x78 */ { _key_f9, true, _string_id_key_f9, 0 },
	/* 0x79 */ { _key_f10, true, _string_id_key_f10, 0 },
	/* 0x7a */ { _key_f11, true, _string_id_key_f11, 0 },
	/* 0x7b */ { _key_f12, true, _string_id_key_f12, 0 },
	/* 0x7c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x7d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x7e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x7f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x80 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x81 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x82 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x83 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x84 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x85 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x86 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x87 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x88 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x89 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x8f */ { NONE, false, _string_id_invalid, 0 },
	/* 0x90 */ { _keypad_num_lock, true, _string_id_keypad_num_lock, 0 },
	/* 0x91 */ { _key_scroll_lock, true, _string_id_key_scroll_lock, 0 },
	/* 0x92 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x93 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x94 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x95 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x96 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x97 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x98 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x99 */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9a */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9b */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9c */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9d */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9e */ { NONE, false, _string_id_invalid, 0 },
	/* 0x9f */ { NONE, false, _string_id_invalid, 0 },
	/* 0xa0 */ { _key_left_shift, true, _string_id_key_left_shift, 0 },
	/* 0xa1 */ { _key_right_shift, true, _string_id_key_right_shift, 0 },
	/* 0xa2 */ { _key_left_control, true, _string_id_key_left_control, 0 },
	/* 0xa3 */ { _key_right_control, true, _string_id_key_right_control, 0 },
	/* 0xa4 */ { _key_left_alt, true, _string_id_key_left_alt, 0 },
	/* 0xa5 */ { _key_right_alt, true, _string_id_key_right_alt, 0 },
	/* 0xa6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xa7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xa8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xa9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xaa */ { NONE, false, _string_id_invalid, 0 },
	/* 0xab */ { NONE, false, _string_id_invalid, 0 },
	/* 0xac */ { NONE, false, _string_id_invalid, 0 },
	/* 0xad */ { NONE, false, _string_id_invalid, 0 },
	/* 0xae */ { NONE, false, _string_id_invalid, 0 },
	/* 0xaf */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb0 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb1 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb2 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb3 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb4 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb5 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xb9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xba */ { NONE, false, _string_id_invalid, 0 },
	/* 0xbb */ { NONE, false, _string_id_invalid, 0 },
	/* 0xbc */ { NONE, false, _string_id_invalid, 0 },
	/* 0xbd */ { NONE, false, _string_id_invalid, 0 },
	/* 0xbe */ { NONE, false, _string_id_invalid, 0 },
	/* 0xbf */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc0 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc1 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc2 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc3 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc4 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc5 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xc9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xca */ { NONE, false, _string_id_invalid, 0 },
	/* 0xcb */ { NONE, false, _string_id_invalid, 0 },
	/* 0xcc */ { NONE, false, _string_id_invalid, 0 },
	/* 0xcd */ { NONE, false, _string_id_invalid, 0 },
	/* 0xce */ { NONE, false, _string_id_invalid, 0 },
	/* 0xcf */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd0 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd1 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd2 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd3 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd4 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd5 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xd9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xda */ { NONE, false, _string_id_invalid, 0 },
	/* 0xdb */ { NONE, false, _string_id_invalid, 0 },
	/* 0xdc */ { NONE, false, _string_id_invalid, 0 },
	/* 0xdd */ { NONE, false, _string_id_invalid, 0 },
	/* 0xde */ { NONE, false, _string_id_invalid, 0 },
	/* 0xdf */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe0 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe1 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe2 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe3 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe4 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe5 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xe9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xea */ { NONE, false, _string_id_invalid, 0 },
	/* 0xeb */ { NONE, false, _string_id_invalid, 0 },
	/* 0xec */ { NONE, false, _string_id_invalid, 0 },
	/* 0xed */ { NONE, false, _string_id_invalid, 0 },
	/* 0xee */ { NONE, false, _string_id_invalid, 0 },
	/* 0xef */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf0 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf1 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf2 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf3 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf4 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf5 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf6 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf7 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf8 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xf9 */ { NONE, false, _string_id_invalid, 0 },
	/* 0xfa */ { NONE, false, _string_id_invalid, 0 },
	/* 0xfb */ { NONE, false, _string_id_invalid, 0 },
	/* 0xfc */ { NONE, false, _string_id_invalid, 0 },
	/* 0xfd */ { NONE, false, _string_id_invalid, 0 },
	/* 0xfe */ { NONE, false, _string_id_invalid, 0 },
	/* 0xff */ { NONE, false, _string_id_invalid, 0 }
};

/* the buttons in the order of e_gamepad_button, behind the two triggers */
static long const gamepad_button_flags[NUMBER_OF_GAMEPAD_BINARY_BUTTONS] =
{
	0x0001,
	0x0002,
	0x0004,
	0x0008,
	0x0010,
	0x0020,
	0x0040,
	0x0080,
	0x0100,
	0x0200,
	0x1000,
	0x2000,
	0x4000,
	0x8000
};

/* ---------- public code */

void input_show_cursor(bool visible)
{
	input_globals.mouse_cursor->show(visible);
}

/* the buttons as the messages of the window say */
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

long input_get_elapsed_msec(void)
{
	return input_globals.elapsed_msec;
}

bool input_gamepad_is_connected(long gamepad_index)
{
	return input_globals.gamepads[gamepad_index].connected;
}

bool input_initialize(void)
{
	HRESULT result;
	bool xinput_loaded;

	match_assert(THIS_FILE, 285, !input_globals.direct_input);
	match_assert(THIS_FILE, 286, window_globals.hInstance);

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

void input_dispose(void)
{
	long device_index;
	short gamepad_index;

	delete dinput_enumerator;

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

	input_dispose_mouse();

	if (input_globals.direct_input)
	{
		dinput_device::set_dinput(NULL);
		input_globals.direct_input->Release();
		input_globals.direct_input = NULL;
	}

	xinput_device::unload();
}

void input_activate(void)
{
	input_globals.last_update_time = system_milliseconds();
	input_globals.elapsed_msec = 0;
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

	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->acquire();
		}
	}
}

void input_deactivate(void)
{
	if (input_globals.mouse_device)
	{
		HRESULT result = input_globals.mouse_device->Unacquire();

		if (FAILED(result))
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

bool input_is_active(void)
{
	return input_globals.active;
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

bool input_device_in_use(long index)
{
	bool in_use = false;

	match_assert(THIS_FILE, 481, index < NUMBEROF(all_input_devices));

	if (all_input_devices[index])
	{
		input_device_state state;
		unsigned long result = all_input_devices[index]->get_state(&state);

		if (result == ERROR_SUCCESS)
		{
			if (state.left_trigger ||
				state.right_trigger ||
				ABS(state.thumb_left_x) > LEFT_STICK_DEAD_ZONE ||
				ABS(state.thumb_left_y) > LEFT_STICK_DEAD_ZONE ||
				ABS(state.thumb_right_x) > RIGHT_STICK_DEAD_ZONE ||
				ABS(state.thumb_right_y) > RIGHT_STICK_DEAD_ZONE ||
				state.buttons)
			{
				in_use = true;
			}
		}
	}

	return in_use;
}

/* another device takes over as soon as somebody uses it and nobody the current one */
static void input_choose_current_device(void)
{
	if (!input_device_in_use(input_globals.current_device_index))
	{
		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			if (device_index != input_globals.current_device_index && input_device_in_use(device_index))
			{
				input_stop_vibration(device_index);
				input_globals.current_device_index = device_index;
				break;
			}
		}
	}
}

static void input_stop_vibration(long device_index)
{
	input_device_vibration vibration_stop;

	vibration_stop.left_motor_speed = 0;
	vibration_stop.right_motor_speed = 0;

	match_assert(THIS_FILE, 509, all_input_devices[device_index]);

	all_input_devices[device_index]->set_vibration(&vibration_stop);
}

#ifndef TAG_BUILD
static void input_stop_all_vibrations(void)
{
	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			input_stop_vibration(device_index);
		}
	}
}
#endif

void input_enumerate_devices(void)
{
	if (input_globals.initialized)
	{
		match_assert(THIS_FILE, 552, dinput_enumerator!=NULL);

		dinput_enumerator->enumerate();

		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			all_input_devices[device_index]->refresh();
		}
	}
}

void input_request_device_enumeration(void)
{
	if (input_globals.initialized)
	{
		input_globals.enumerate_devices = true;
	}
}

void input_update(void)
{
	if (input_globals.initialized && input_globals.active &&
		(game_in_editor() || (window_globals.hWnd == GetFocus() && window_globals.hWnd == GetForegroundWindow() && !main_time_is_throttled())))
	{
		if (input_globals.enumerate_devices)
		{
			input_globals.enumerate_devices = false;
			input_enumerate_devices();
		}

		unsigned long time = system_milliseconds();
		long elapsed_msec = PIN((long)(time - input_globals.last_update_time), 0, MAXIMUM_ELAPSED_MSEC);

		input_globals.elapsed_msec = elapsed_msec;
		input_globals.suppressed = false;
		input_globals.last_update_time = time;
		input_poll_devices();
		input_choose_current_device();
		input_update_gamepad_connections();
		input_globals.buffered_key_read_index = 0;
		input_globals.buffered_key_write_index = 0;

		for (long virtual_code = 0; virtual_code < NUMBER_OF_VIRTUAL_CODES; virtual_code++)
		{
			if (virtual_code == VK_SCROLL)
			{
				continue;
			}

			short key_state = GetAsyncKeyState(virtual_code);
			bool down = (key_state & 0x8000) != 0;

			update_button(&input_globals.key_frames[virtual_code], &input_globals.key_msec[virtual_code], &input_globals.key_consumed[virtual_code], down, elapsed_msec);
		}

		input_set_mouse_cooperative_level(false);

		if (input_globals.mouse_device)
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
				csmemset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
			}
		}

		input_update_gamepads(elapsed_msec);
		input_update_rumblers();
	}
#ifdef TAG_BUILD
	else if (input_globals.initialized &&
		(game_in_editor() || (window_globals.hWnd == GetFocus() && window_globals.hWnd == GetForegroundWindow() && !main_time_is_throttled())))
	{
		unsigned long time = system_milliseconds();
		long elapsed_msec = PIN((long)(time - input_globals.last_update_time), 0, MAXIMUM_ELAPSED_MSEC);

		input_globals.elapsed_msec = elapsed_msec;
		input_globals.suppressed = false;
		input_globals.last_update_time = time;
		input_poll_devices();
		input_choose_current_device();
		input_update_gamepad_connections();
		input_update_gamepads(elapsed_msec);
		input_update_rumblers();
	}
#else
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

		input_stop_all_vibrations();
	}
#endif
}

void input_flush(void)
{
	csmemset(input_globals.key_frames, 0, sizeof(input_globals.key_frames));
	csmemset(input_globals.key_msec, 0, sizeof(input_globals.key_msec));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	csmemset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
	csmemset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
	csmemset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
}

void input_suppress(void)
{
	input_globals.suppressed = true;
}

#ifndef TAG_BUILD
bool input_is_suspended(void)
{
	return user_interface_guide_get()->is_showing() ||
		window_globals.hWnd != GetFocus() ||
		window_globals.hWnd != GetForegroundWindow() ||
		main_time_is_throttled();
}
#endif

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

			if (key_code != NONE)
			{
				match_assert(THIS_FILE, 762, key_code>=0 && key_code<NUMBER_OF_VIRTUAL_CODES);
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

			if (key_code != NONE)
			{
				match_assert(THIS_FILE, 793, key_code>=0 && key_code<NUMBER_OF_VIRTUAL_CODES);
				down = input_globals.key_msec[key_code];
			}
			break;
		}
	}

	return down;
}

void input_add_key(unsigned int message, unsigned int wParam, long lParam, unsigned long flags)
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
			match_assert(THIS_FILE, 823, wParam>=0 && wParam<NUMBER_OF_VIRTUAL_CODES);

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

			key.key_code = virtual_code_to_key_code(virtual_code);
		}
		else if (message == WM_CHAR || message == WM_SYSCHAR)
		{
			virtual_code = VkKeyScanW((wchar_t)wParam) & 0xff;
			extended_character = (wParam & 0xff00) != 0;

			if (extended_character || wParam >= ' ')
			{
				key.ascii_code = extended_character ? NONE : wParam;
				key.character = (wchar_t)wParam;
				key.key_code = virtual_code_to_key_code(virtual_code);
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

bool input_peek_key(key_stroke *key)
{
	bool success = false;

	if (input_globals.buffered_key_read_index < input_globals.buffered_key_write_index)
	{
		match_assert(THIS_FILE, 942, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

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
		match_assert(THIS_FILE, 958, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);
		input_globals.buffered_key_read_index += 1;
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

#ifdef TAG_BUILD
	short middle_button_state = GetAsyncKeyState(VK_MBUTTON);

	if (middle_button_state == 0)
	{
		input_mouse_button_message(WM_MBUTTONUP);
	}
	else
	{
		input_mouse_button_message(WM_MBUTTONDOWN);
	}
#endif

	return mouse;
}

byte input_mouse_button_ticks_down(short button_index)
{
	byte down = 0;

	match_assert(THIS_FILE, 1005, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.mouse_device && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_frames[button_index];
	}

	return down;
}

word input_mouse_button_msec_down(short button_index)
{
	word down = 0;

	match_assert(THIS_FILE, 1021, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.mouse_device && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_msec[button_index];
	}

	return down;
}

bool input_has_gamepad(short gamepad_index, bool *emulated)
{
	bool has_gamepad;

	match_assert(THIS_FILE, 1036, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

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

	match_assert(THIS_FILE, 1063, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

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
	match_assert(THIS_FILE, 1090, drive_letter!=NULL);

	*drive_letter = memory_unit == _memory_unit_hard_drive ? 'C' : '\0';

	return memory_unit == _memory_unit_hard_drive;
}

void input_clear_all_rumblers(void)
{
	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_has_gamepad((short)gamepad_index, NULL))
		{
			input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0);
		}
	}
}

/* the tools leave the speeds away */
void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed)
{
	match_assert(THIS_FILE, 1116, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

#ifndef TAG_BUILD
	if (user_interface_controller_get_rumble_enabled((e_controller_index)gamepad_index))
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = left_speed;
		input_globals.rumblers[gamepad_index].right_motor_speed = right_speed;
	}
	else
#endif
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = 0;
		input_globals.rumblers[gamepad_index].right_motor_speed = 0;
	}
}

void input_vertical_blank_interrupt(void)
{
}

long input_get_memory_units_last_change_time(void)
{
	return 0;
}

#ifndef TAG_BUILD
/* what stands on a key, some of them by the keyboard of the language; the name is ours */
void input_get_key_name(short key_code, c_static_wchar_string<512> *name)
{
	c_static_wchar_string<512> key_string;
	s_virtual_code const *entry = &virtual_code_table[key_code_to_virtual_code(key_code)];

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
		}
		if (get_current_language() == _language_french)
		{
			user_interface_global_string_get(_string_id_key_grave_u, &key_string);
			name->set(key_string);
		}
		break;
	default:
		if (entry->valid)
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
	}
}
#endif

/* ---------- private code */

/* without a gamepad the keyboard and the mouse stand for one */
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

static void input_initialize_keys(void)
{
	long i;

	for (i = 0; i < NUMBER_OF_VIRTUAL_CODES; i++)
	{
		if (!virtual_code_table[i].valid)
		{
#ifdef TAG_BUILD
			word character = (word)MapVirtualKeyW(i, 2);
#else
			word character = (word)MapVirtualKeyA(i, 2);
#endif

			if (character)
			{
				virtual_code_table[i].valid = true;
				virtual_code_table[i].character = character;
			}
		}
	}

	for (i = 0; i < NUMBEROF(g_key_remap); i++)
	{
		match_assert(THIS_FILE, 1404, g_key_remap[i].key == i + FIRST_REMAPPED_KEY);

		g_key_remap[i].virtual_code = VkKeyScanW(g_key_remap[i].character) & 0xff;
		virtual_code_table[g_key_remap[i].virtual_code].key = g_key_remap[i].key;
	}
}

static byte key_code_to_virtual_code(short key_code)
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
			match_vassert(THIS_FILE, 1440, false, "false");
			break;
		}
	}
	else if (key_code >= FIRST_REMAPPED_KEY && key_code < FIRST_REMAPPED_KEY + NUMBER_OF_REMAPPED_KEYS)
	{
		match_vassert(THIS_FILE, 1446, (key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < NUMBEROF(g_key_remap),
			"(key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < _countof( g_key_remap )");
		virtual_code = (byte)g_key_remap[key_code - FIRST_REMAPPED_KEY].virtual_code;
	}

	return virtual_code;
}

static short virtual_code_to_key_code(byte virtual_code)
{
	short key_code = virtual_code;

	if (virtual_code_table[virtual_code].key != NONE)
	{
		key_code = virtual_code_table[virtual_code].key;
	}

	return key_code;
}

static bool input_initialize_mouse(void)
{
	HRESULT result;

	match_assert(THIS_FILE, 1470, window_globals.hWnd);

	input_globals.cursor_state = 0;
	input_globals.mouse_cursor = new c_dx9_mouse_cursor();

	result = input_globals.direct_input->CreateDevice(GUID_SysMouse, &input_globals.mouse_device, NULL);
	if (SUCCEEDED(result))
	{
		result = input_globals.mouse_device->SetDataFormat(&c_dfDIMouse2);
		if (SUCCEEDED(result))
		{
			result = input_set_mouse_cooperative_level(true) ? S_OK : E_FAIL;
			if (SUCCEEDED(result))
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

	if (input_globals.mouse_cursor)
	{
		delete input_globals.mouse_cursor;
		input_globals.mouse_cursor = NULL;
	}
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

static void input_translate_mouse(DIMOUSESTATE2 const *input, mouse_state *mouse, long elapsed_msec)
{
	mouse->dx = input->lX;
	mouse->dy = input->lY;

	if (input_globals.mouse_wheel_granularity)
	{
		mouse->dw = input->lZ / input_globals.mouse_wheel_granularity;
	}

	short const button_table[NUMBER_OF_MOUSE_BUTTONS] = {0, 2, 1, 3, 4, 5, 6, 7};
	short button_index;

	for (button_index = 0; button_index < NUMBER_OF_MOUSE_BUTTONS; button_index++)
	{
		bool down = (input->rgbButtons[button_table[button_index]] & 0x80) != 0;

		update_button(&mouse->button_frames[button_index], &mouse->button_msec[button_index], NULL, down, elapsed_msec);
	}
}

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

static bool input_set_mouse_cooperative_level(bool force)
{
	bool success = false;
#ifdef TAG_BUILD
	bool shared = false;
#else
	bool shared = user_interface_is_active() || user_interface_guide_get()->is_showing();
#endif

	if (input_globals.mouse_device && (input_globals.mouse_shared != shared || force))
	{
		if (shell_application_type() == _shell_application_game)
		{
			input_deactivate();
		}

		unsigned long flags = (shared ? DISCL_NONEXCLUSIVE : DISCL_EXCLUSIVE) | DISCL_FOREGROUND;
		HRESULT result = input_globals.mouse_device->SetCooperativeLevel(window_globals.hWnd, flags);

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

static void input_update_gamepad_connections(void)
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

static void input_update_gamepads(long elapsed_msec)
{
	bool in_use = false;
	short gamepad_index = 0;

	if (input_globals.gamepads[gamepad_index].connected)
	{
		input_device_state state;
		unsigned long result = ERROR_DEVICE_NOT_CONNECTED;

		if (all_input_devices[input_globals.current_device_index])
		{
			result = all_input_devices[input_globals.current_device_index]->get_state(&state);
		}

		if (result == ERROR_SUCCESS)
		{
			gamepad_state *gamepad = &input_globals.gamepads[gamepad_index].state;

			for (short analog_button_index = 0; analog_button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; analog_button_index++)
			{
				bool down;
				byte button_value;

				if (analog_button_index == _gamepad_analog_button_left_trigger)
				{
					button_value = state.left_trigger;
				}
				else if (analog_button_index == _gamepad_analog_button_right_trigger)
				{
					button_value = state.right_trigger;
				}
				else
				{
					match_vassert(THIS_FILE, 1713, false, "only supported analog buttons are left and right trigger and they're special cased");
				}

				gamepad->analog_buttons[analog_button_index] = button_value;
				down = button_value > gamepad->analog_button_thresholds[analog_button_index];
				update_button(&gamepad->button_frames[analog_button_index], &gamepad->button_msec[analog_button_index], NULL, down, elapsed_msec);

				if (down)
				{
					in_use = true;
				}

				update_analog_button_threshold(&gamepad->analog_button_thresholds[analog_button_index], down, gamepad->analog_buttons[analog_button_index]);
			}

			for (short button_index = 0; button_index < NUMBER_OF_GAMEPAD_BINARY_BUTTONS; button_index++)
			{
				update_button(
					&gamepad->button_frames[FIRST_GAMEPAD_BINARY_BUTTON + button_index],
					&gamepad->button_msec[FIRST_GAMEPAD_BINARY_BUTTON + button_index],
					NULL,
					(state.buttons & gamepad_button_flags[button_index]) > 0,
					elapsed_msec);

				if ((state.buttons & gamepad_button_flags[button_index]) > 0)
				{
					in_use = true;
				}
			}

			s_input_preferences preferences;

			input_abstraction_get_controller_preferences(_controller0, &preferences);
			gamepad->sticks[_gamepad_stick_left].x = remove_dead_zone(state.thumb_left_x, preferences.unknown1678);
			gamepad->sticks[_gamepad_stick_left].y = remove_dead_zone(state.thumb_left_y, preferences.unknown167A);
			gamepad->sticks[_gamepad_stick_right].x = remove_dead_zone(state.thumb_right_x, preferences.unknown167C);
			gamepad->sticks[_gamepad_stick_right].y = remove_dead_zone(state.thumb_right_y, preferences.unknown167E);

			if (gamepad->sticks[_gamepad_stick_left].x > 0 ||
				gamepad->sticks[_gamepad_stick_left].y > 0 ||
				gamepad->sticks[_gamepad_stick_right].x > 0 ||
				gamepad->sticks[_gamepad_stick_right].y > 0)
			{
				in_use = true;
			}
		}
		else
		{
			error(_error_silent, "XGetState (gamepad) failed (#%d) during input_update()", result);
		}
	}

	/* a gamepad does not keep the screen saver away, a key that is on no keyboard does */
	if (in_use && window_globals.hWnd == GetFocus() && window_globals.hWnd == GetForegroundWindow() && !main_time_is_throttled())
	{
		static unsigned long last_dummy_input_time = system_milliseconds();
		unsigned long time = system_milliseconds();

		if ((long)(time - last_dummy_input_time) > SCREEN_SAVER_MSEC || (long)(time - last_dummy_input_time) < 0)
		{
			INPUT dummy_input;

			last_dummy_input_time = time;
			dummy_input.type = INPUT_KEYBOARD;
			dummy_input.ki.wVk = 0;
			dummy_input.ki.wScan = 0;
			dummy_input.ki.dwFlags = KEYEVENTF_KEYUP;
			dummy_input.ki.time = 0;
			dummy_input.ki.dwExtraInfo = 0;
			SendInput(1, &dummy_input, sizeof(dummy_input));
		}
	}
}

static short remove_dead_zone(short value, short dead_range)
{
	short result = 0;

	if (value > dead_range)
	{
		result = (value - dead_range) * SHORT_MAX / (SHORT_MAX - dead_range);
	}

	if (value < -dead_range)
	{
		result = (value + dead_range) * SHORT_MIN / (SHORT_MIN + dead_range);
	}

	return result;
}

/* the point where a trigger counts as pulled follows the finger, so that a small move is enough */
static void update_analog_button_threshold(byte *threshold, bool down, byte value)
{
	if (down)
	{
		byte new_threshold = value < ANALOG_BUTTON_RELEASE_RANGE ? 0 : value - ANALOG_BUTTON_RELEASE_RANGE;

		if (new_threshold > *threshold)
		{
			*threshold = new_threshold;
		}
	}
	else
	{
		byte new_threshold = value > UNSIGNED_CHAR_MAX - ANALOG_BUTTON_PRESS_RANGE ? UNSIGNED_CHAR_MAX : value + ANALOG_BUTTON_PRESS_RANGE;

		if (new_threshold < *threshold)
		{
			*threshold = new_threshold;
		}
	}
}

static void input_update_rumblers(void)
{
	short gamepad_index;
	bool suppressed = input_globals.feedback_suppressed || input_globals.suppressed || console_is_active();
	s_input_preferences preferences;

	if (!game_in_progress())
	{
		suppressed = true;
	}
	else if (game_time_get_paused())
	{
		suppressed = true;
	}

	input_abstraction_get_controller_preferences(_controller0, &preferences);

	if (preferences.unknown1658 != 1)
	{
		suppressed = true;
	}

	gamepad_index = 0;

	if (g_display_rumble_status_lines)
	{
		g_rumble_status_lines[gamepad_index].text.clear();
	}

	if (input_globals.gamepads[gamepad_index].connected)
	{
		input_vibrations[gamepad_index].left_motor_speed = suppressed ? 0 : input_globals.rumblers[gamepad_index].left_motor_speed;
		input_vibrations[gamepad_index].right_motor_speed = suppressed ? 0 : input_globals.rumblers[gamepad_index].right_motor_speed;

		if (g_display_rumble_status_lines)
		{
			real left = ((real)input_vibrations[gamepad_index].left_motor_speed) / UNSIGNED_SHORT_MAX;
			real right = ((real)input_vibrations[gamepad_index].right_motor_speed) / UNSIGNED_SHORT_MAX;

			g_rumble_status_lines[gamepad_index].text.print("#%d %.2f,%.2f", gamepad_index, left, right);
		}

		if (all_input_devices[input_globals.current_device_index])
		{
			all_input_devices[input_globals.current_device_index]->set_vibration(&input_vibrations[gamepad_index]);
		}
	}
}

void input_set_key_consumed(short key_code, bool consumed)
{
	match_assert(THIS_FILE, 1905, key_code>=0 && key_code<NUMBER_OF_KEYS);

	input_globals.key_consumed[key_code] = consumed;
}

bool input_key_is_consumed(short key_code)
{
	match_assert(THIS_FILE, 1912, key_code>=0 && key_code<NUMBER_OF_KEYS);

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

void input_get_cursor_position(point2d *point)
{
	bool success = false;

	match_assert(THIS_FILE, 1933, point!=NULL);

	if (!input_cursor_is_locked() && window_globals.hWnd == GetFocus() && window_globals.hWnd == GetForegroundWindow() && !main_time_is_throttled())
	{
		POINT coords = { 0 };

		if (GetCursorPos(&coords))
		{
			if (ScreenToClient(window_globals.hWnd, &coords))
			{
				if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
				{
					RECT WindowRect;
					RECT ClientRect;

					GetWindowRect(window_globals.hWnd, &WindowRect);
					GetClientRect(window_globals.hWnd, &ClientRect);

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
	match_vassert(THIS_FILE, 2014, state < k_maximum_cursor_bitmaps, "state < k_maximum_cursor_bitmaps");

	input_globals.cursor_state = state;
	input_refresh_cursor();
}

void input_get_raw_data_string(char *buffer, short size)
{
}

static void input_error(HRESULT result, char const *format, ...)
{
	static HRESULT last_result = E_FAIL;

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
