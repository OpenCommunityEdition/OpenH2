#ifndef __CONSOLE_H__
#define __CONSOLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_status_line_flags
{
	_status_line_blink_bit = 0,
	_status_line_inhibit_drawing_bit,
	_status_line_left_justify_bit,
	_status_line_draw_once_bit,
	k_status_line_flags_count
};

/* ---------- types */

struct s_status_line
{
	c_static_string<256> text;
	real_rgb_color color;
	real alpha;
	c_flags<e_status_line_flags, unsigned long, k_status_line_flags_count> flags;
	bool *in_use;
	s_status_line *prev;
	s_status_line *next;
};

/* ---------- prototypes */

void console_initialize(void);
void console_execute_initial_commands(void);
void console_dispose(void);
void console_initialize_for_new_map(void);
void console_open(bool open_debug_menu);
void console_close(void);
bool console_is_empty(void);
void console_update(real dt);
void console_clear(void);
void status_strings(char const *unique_string, char const *string);
void status_line_draw(void);
void console_printf(wchar_t const *format, ...);
void console_printf(char const *format, ...);
void console_warning(wchar_t const *format, ...);
void console_warning(char const *format, ...);
void status_printf(char const *format, ...);
void status_lines_initialize(s_status_line *status_line, bool *flag, long count);
void status_lines_clear_text(s_status_line *in_status_lines, long count);
void status_lines_set_flags(s_status_line *in_status_line, e_status_line_flags flag, bool value, long count);
bool console_is_active(void);
bool console_get_command_slow(char const *command, c_static_string<256> *buffer);

/* ---------- globals */

extern bool *console_status_render;
extern bool console_dump_to_file;
extern bool console_dump_to_debug_display;
extern s_status_line *g_status_line_head;
extern s_status_line *g_status_line_tail;

#endif // __CONSOLE_H__
