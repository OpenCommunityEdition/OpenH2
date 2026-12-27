#ifndef __INPUT_XBOX_H__
#define __INPUT_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_memory_unit;
struct gamepad_state;
struct key_stroke;
struct mouse_state;
struct status_line;

/* ---------- macros */

#define input_key_is_down(key_code) (input_key_ticks_down(key_code) > 0)

/* ---------- prototypes */

bool input_initialize(void);
void input_dispose(void);
void input_activate(void);
void input_deactivate(void);
void input_update(void);
void input_flush(void);
bool input_peek_key(key_stroke *key);
bool input_get_key(key_stroke *key);
mouse_state const *input_get_mouse_state(void);
void input_suppress(void);
void input_feedback_suppress(bool suppress);
byte input_key_ticks_down(short key_code);
byte input_mouse_button_ticks_down(short button_index);
bool input_has_gamepad(short gamepad_index);
gamepad_state const *input_get_gamepad_state(short gamepad_index);
bool input_gamepad_has_memory_unit(e_memory_unit memory_unit, char *drive_letter);
void input_clear_all_rumblers(void);
void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed);
void input_vertical_blank_interrupt(void);
void input_get_raw_data_string(char *buffer, short size);

/* ---------- globals */

extern bool g_display_rumble_status_lines;
#ifndef _XBOX
extern long g_simulated_controller_index;
#endif
extern status_line g_rumble_status_lines[];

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

inline void update_ticks(byte *ticks, bool down)
{
	*ticks = down ? MIN(*ticks + 1, UNSIGNED_CHAR_MAX) : 0;
}

#endif // __INPUT_XBOX_H__
