#ifndef __TERMINAL_H__
#define __TERMINAL_H__
#pragma once

/* ---------- headers */

#include "dialogs/edit_text.h"
#include "input/input.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	k_terminal_gets_maximum_keys = 32,
	k_terminal_gets_prompt_size = 32,
	k_terminal_gets_result_size = 256
};

/* ---------- types */

struct terminal_gets_state
{
	short key_count;
	key_stroke keys[k_terminal_gets_maximum_keys];
	real_argb_color color;
	char prompt[k_terminal_gets_prompt_size];
	char result[k_terminal_gets_result_size];
	short horizontal_scroll_amount;
	edit_text edit;
};

/* ---------- prototypes */

bool terminal_gets_active(void);
bool terminal_gets_begin(terminal_gets_state *state);
void terminal_printf(real_argb_color const *color, char const *format, ...);
void terminal_printf(real_argb_color const *color, wchar_t const *format, ...);
void terminal_initialize(void);
void terminal_dispose(void);
void terminal_output_to_console(bool console_output);
void terminal_clear(void);
void terminal_gets_end(terminal_gets_state *state);
bool terminal_update(real dt);
void terminal_suppress_output(bool suppress_output);
void terminal_draw(void);

/* ---------- globals */

extern bool g_terminal_render_enable;

#endif // __TERMINAL_H__
