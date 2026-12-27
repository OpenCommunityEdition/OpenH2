#ifndef __INPUT_XBOX_H__
#define __INPUT_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_gamepad_type;
enum e_memory_unit;
struct gamepad_state;
struct key_stroke;
struct mouse_state;
struct s_status_line;
union point2d;
#ifndef TAG_BUILD
template<long k_maximum_count> class c_static_wchar_string;
#endif

/* ---------- prototypes */

bool input_initialize(void);
void input_dispose(void);
void input_activate(void);
void input_deactivate(void);
bool input_is_active(void);
void input_kick(void);
void input_update(void);
void input_flush(void);
byte input_key_frames_down(short key_code);
word input_key_msec_down(short key_code);
bool input_peek_key(key_stroke *key);
bool input_get_key(key_stroke *key);
mouse_state const *input_get_mouse_state(void);
void input_suppress(void);
#ifndef TAG_BUILD
// true while the guide is open, another window has the focus or the main loop is throttled; the name is ours
bool input_is_suspended(void);
void input_get_key_name(short key_code, c_static_wchar_string<512> *name);
#endif
#ifndef _XBOX
void input_acquire_mouse(void);
void input_unacquire_mouse(void);
#endif
void input_feedback_suppress(bool suppress);
byte input_mouse_button_ticks_down(short button_index);
word input_mouse_button_msec_down(short button_index);
bool input_has_gamepad(short gamepad_index, bool *emulated = NULL);
gamepad_state const *input_get_gamepad_state(short gamepad_index);
e_gamepad_type input_get_gamepad_type(short gamepad_index);
bool input_gamepad_has_memory_unit(e_memory_unit memory_unit, char *drive_letter);
void input_clear_all_rumblers(void);
void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed);
void input_vertical_blank_interrupt(void);
long input_get_memory_units_last_change_time(void);
void input_get_raw_data_string(char *buffer, short size);
#ifndef _XBOX
/* new in 2007, all names but those of the assertions are ours */
void input_enumerate_devices(void);
void input_request_device_enumeration(void);
void input_update_devices(void);
long input_get_elapsed_msec(void);
void update_button(byte *frames, word *msec, bool *consumed, bool down, long elapsed_msec);
bool input_gamepad_is_connected(long gamepad_index);
void input_mouse_button_message(unsigned int message);
void input_set_key_consumed(short key_code, bool consumed);
bool input_key_is_consumed(short key_code);
void input_set_cursor_locked(bool locked);
bool input_cursor_is_locked(void);
void input_get_cursor_position(point2d *point);
void input_show_cursor(bool visible);
void input_set_cursor_definition(struct mouse_cursor_definition *cursor_definition);
void input_refresh_cursor(void);
void input_set_cursor_state(long state);
#endif

/* ---------- globals */

extern bool g_display_rumble_status_lines;
#ifndef _XBOX
extern long g_simulated_controller_index;
#endif
extern s_status_line g_rumble_status_lines[];

/* ---------- public code */

inline short fix_dead_zone(short value, short dead_range)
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

inline void update_button(byte *frames, word *msec, bool down, long elapsed_msec)
{
	*frames = down ? MIN(*frames + 1, UNSIGNED_CHAR_MAX) : 0;
	*msec = down ? MIN(*msec + elapsed_msec, UNSIGNED_SHORT_MAX) : 0;
}

#endif // __INPUT_XBOX_H__
