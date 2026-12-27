#ifndef __CONSOLE_H__
#define __CONSOLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	_status_line_blink_bit = 0,
	_status_line_inhibit_drawing_bit,
	_status_line_left_justify_bit,
	NUMBER_OF_STATUS_LINE_FLAGS
};

/* ---------- types */

struct status_line
{
	char text[256];
	real_rgb_color color;
	unsigned long flags;
	bool *in_use;
	status_line *prev;
	status_line *next;
};

/* ---------- prototypes */

void console_initialize(void);
void console_execute_initial_commands(void);
void console_dispose(void);
void console_initialize_for_new_map(void);
void console_open(void);
void console_close(void);
bool console_is_empty(void);
void console_update(real dt);
void console_clear(void);
void status_line_draw(void);
void console_printf(char const *format, ...);
void console_warning(char const *format, ...);
void status_line_initialize(status_line *lines, bool *flag, long count);
bool console_is_active(void);

/* ---------- globals */

extern unsigned char console_dump_to_file;
extern status_line *g_status_line_head;
extern status_line *g_status_line_tail;

#endif // __CONSOLE_H__
