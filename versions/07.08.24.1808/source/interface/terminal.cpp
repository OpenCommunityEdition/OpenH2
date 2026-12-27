/*
TERMINAL.CPP
*/

/* ---------- headers */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/threads.h"
#include "dialogs/edit_text.h"
#include "input/input.h"
#include "input/input_xbox.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <new>

/* ---------- constants */

// the three finished tools were built from an older copy of this file, in another folder, whose lines are 6 or 7 less than those of the game
#ifdef TAG_BUILD
#define THIS_FILE "..\\terminal\\terminal.cpp"
#define TERMINAL_LINE(tools, game) tools
#else
#define THIS_FILE "..\\interface\\terminal.cpp"
#define TERMINAL_LINE(tools, game) game
#endif

enum
{
	k_output_maximum_lines = 32,
	k_terminal_printf_maximum_line_length = 255,
	k_scroll_minimum_characters = 20,
	k_scroll_maximum_characters = 60
};

/* ---------- macros */

#define output_line_get(index) (DATUM_GET(terminal_globals.output_lines, (index), output_line_datum))

/* ---------- types */

struct output_line_datum
{
	short identifier;
	long newer_line_index;
	long older_line_index;
	bool tabstop;
	char buffer[k_terminal_printf_maximum_line_length + 1];
	real_argb_color color;
	real timer;
};

struct s_terminal_globals
{
	bool initialized;
	bool console_output;
	bool suppress_output;
	s_data_array *output_lines;
	long newest_output_line_index;
	long oldest_output_line_index;
	terminal_gets_state *input_state;
	bool insertion_point_visible;
	real insertion_point_toggle_timer;
};

/* ---------- prototypes */

static bool terminal_update_input(real dt);
static void terminal_update_output(real dt);
static void terminal_remove_line(long line_index);
static long terminal_new_line(void);

/* ---------- globals */

bool g_terminal_render_enable = true;

static real const k_output_linger_seconds = 4.0f;
static real const k_output_fade_seconds = 1.0f;
static real const k_output_total_seconds = k_output_linger_seconds + k_output_fade_seconds;
static real const k_insertion_point_flash_seconds = 1.0f;
static short const terminal_tab_stops[3] = { 160, 320, 470 };

static s_terminal_globals terminal_globals;

/* ---------- code */

void terminal_initialize(void)
{
	if (!terminal_globals.initialized)
	{
		terminal_globals.output_lines = data_new("terminal output", k_output_maximum_lines, sizeof(output_line_datum), 0, THIS_FILE, TERMINAL_LINE(86, 92), g_normal_allocation);
		data_make_valid(terminal_globals.output_lines);

		terminal_globals.console_output = false;
		terminal_globals.input_state = NULL;
		terminal_globals.newest_output_line_index = NONE;
		terminal_globals.oldest_output_line_index = NONE;
		terminal_globals.initialized = true;
	}
}

void terminal_dispose(void)
{
	if (terminal_globals.initialized)
	{
		if (terminal_globals.output_lines)
		{
			if (terminal_globals.output_lines->valid)
			{
				data_make_invalid(terminal_globals.output_lines);
			}
			data_dispose(terminal_globals.output_lines, THIS_FILE, TERMINAL_LINE(112, 119));
			terminal_globals.output_lines = NULL;
		}
		terminal_globals.initialized = false;
	}
}

void terminal_output_to_console(bool console_output)
{
	terminal_globals.console_output = console_output;
}

void terminal_clear(void)
{
	if (terminal_globals.initialized && is_main_thread())
	{
		terminal_globals.newest_output_line_index = NONE;
		terminal_globals.oldest_output_line_index = NONE;
		data_delete_all(terminal_globals.output_lines);
	}
}

bool terminal_gets_active(void)
{
	return terminal_globals.input_state != NULL;
}

bool terminal_gets_begin(terminal_gets_state *state)
{
	bool success = false;

	match_assert(THIS_FILE, TERMINAL_LINE(214, 221), state);

	if (!terminal_gets_active())
	{
		terminal_globals.input_state = state;
		terminal_globals.input_state->edit.buffer = terminal_globals.input_state->result;
		terminal_globals.input_state->edit.maximum_length = NUMBEROF(state->result) - 1;
		terminal_globals.input_state->horizontal_scroll_amount = 0;
		edit_text_new(&terminal_globals.input_state->edit);
		state->key_count = 0;
		success = true;
	}

	return success;
}

void terminal_gets_end(terminal_gets_state *state)
{
	if (state == terminal_globals.input_state)
	{
		terminal_globals.input_state = NULL;
	}
}

bool terminal_update(real dt)
{
	bool handled = false;

	if (terminal_globals.initialized)
	{
		handled = terminal_update_input(dt);
		if (!console_is_active())
		{
			terminal_update_output(dt);
		}
	}

	return handled;
}

void terminal_suppress_output(bool suppress_output)
{
	terminal_globals.suppress_output = suppress_output;
}

static bool terminal_update_input(real dt)
{
	bool handled = false;

	if (terminal_gets_active())
	{
		key_stroke key;
		long insertion_point_index;

		terminal_globals.input_state->key_count = 0;

		while (input_get_key(&key))
		{
			if (terminal_globals.input_state->key_count < k_terminal_gets_maximum_keys)
			{
				terminal_globals.input_state->keys[terminal_globals.input_state->key_count] = key;
				terminal_globals.input_state->key_count++;
			}

			edit_text_handle_key(&terminal_globals.input_state->edit, &key);
			terminal_globals.insertion_point_visible = true;
			terminal_globals.insertion_point_toggle_timer = 0.0f;
		}

		input_suppress();

		terminal_globals.insertion_point_toggle_timer += dt;

		if (terminal_globals.insertion_point_toggle_timer > k_insertion_point_flash_seconds)
		{
			terminal_globals.insertion_point_visible = !terminal_globals.insertion_point_visible;
			terminal_globals.insertion_point_toggle_timer = 0.0f;
		}

		insertion_point_index = strlen(terminal_globals.input_state->prompt) + terminal_globals.input_state->edit.insertion_point_index;
		long scroll_amount = terminal_globals.input_state->horizontal_scroll_amount;

		if (insertion_point_index > scroll_amount + k_scroll_maximum_characters - 1)
		{
			scroll_amount = insertion_point_index - (k_scroll_maximum_characters - 1);
		}

		if (insertion_point_index < scroll_amount + k_scroll_minimum_characters)
		{
			scroll_amount = MAX(0, insertion_point_index - k_scroll_minimum_characters);
		}

		match_assert(THIS_FILE, TERMINAL_LINE(314, 321), scroll_amount>=0);

		terminal_globals.input_state->horizontal_scroll_amount = (short)scroll_amount;
		handled = true;
	}

	return handled;
}

static void terminal_update_output(real dt)
{
	if (!terminal_globals.suppress_output)
	{
		long line_index = terminal_globals.newest_output_line_index;

		while (line_index != NONE)
		{
			output_line_datum *line = output_line_get(line_index);
			long older_line_index = line->older_line_index;

			line->timer += dt;

			if (line->timer > k_output_total_seconds)
			{
				terminal_remove_line(line_index);
			}

			line_index = older_line_index;
		}
	}
}

static void terminal_remove_line(long line_index)
{
	output_line_datum *line = output_line_get(line_index);

	if (line->older_line_index != NONE)
	{
		output_line_get(line->older_line_index)->newer_line_index = line->newer_line_index;
	}
	else
	{
		terminal_globals.oldest_output_line_index = line->newer_line_index;
	}

	if (line->newer_line_index != NONE)
	{
		output_line_get(line->newer_line_index)->older_line_index = line->older_line_index;
	}
	else
	{
		terminal_globals.newest_output_line_index = line->older_line_index;
	}

	datum_delete(terminal_globals.output_lines, line_index);
}

void terminal_draw(void)
{
	long line_index;
	short y;

	if (terminal_globals.initialized)
	{
#ifdef TAG_BUILD
		short line_height = (short)font_get_line_height(_terminal_font);
#else
		short line_height = (short)((real)font_get_line_height(_terminal_font) * new_hud_screen_scale);
#endif

		if (terminal_gets_active())
		{
			char buffer[k_terminal_gets_prompt_size + k_terminal_gets_result_size];
			rectangle2d bounds;
			short output_index;
			short start_character_index;

			buffer[0] = '\0';
			terminal_globals.input_state->prompt[NUMBEROF(terminal_globals.input_state->prompt) - 1] = '\0';
			csstrnzcat(buffer, terminal_globals.input_state->prompt, NUMBEROF(buffer));
			terminal_globals.input_state->result[NUMBEROF(terminal_globals.input_state->result) - 1] = '\0';
			output_index = (short)strlen(buffer);
			csstrnzcat(buffer, terminal_globals.input_state->result, NUMBEROF(buffer));

			bounds.x0 = render.camera.window_bounds.x0;
			bounds.x1 = render.camera.window_bounds.x1;
#ifdef TAG_BUILD
			bounds.y0 = render.camera.window_bounds.y1 - line_height;
#else
			bounds.y0 = (short)((real)render.camera.window_bounds.y1 - (real)line_height);
#endif
			bounds.y1 = render.camera.window_bounds.y1;

			offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			draw_string_set_tab_stops(NULL, 0);
			draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, &terminal_globals.input_state->color, global_real_argb_black);

			if (terminal_globals.insertion_point_visible)
			{
				short insertion_point_index = terminal_globals.input_state->edit.insertion_point_index + output_index;

				if (buffer[insertion_point_index] == '\0')
				{
					buffer[insertion_point_index + 1] = '\0';
				}
				buffer[insertion_point_index] = '_';
			}

#ifdef TAG_BUILD
			start_character_index = (short)PIN(terminal_globals.input_state->horizontal_scroll_amount, 0, strlen(buffer));
			rasterizer_draw_utf8_string(&bounds, NULL, NULL, 0, &buffer[start_character_index], NULL);
#else
			start_character_index = (short)_tmpl_PIN<long>(terminal_globals.input_state->horizontal_scroll_amount, 0, strlen(buffer));
			rasterizer_draw_string(&bounds, NULL, NULL, 0, &buffer[start_character_index]);
#endif
		}

		if (g_terminal_render_enable)
		{
			real_argb_color shadow_color = *global_real_argb_black;
			y = render.camera.window_bounds.y1 - line_height;
			line_index = terminal_globals.newest_output_line_index;

			while (line_index != NONE && y - line_height > 0)
			{
				output_line_datum *line = output_line_get(line_index);
				real_argb_color color;
				real fade = (k_output_linger_seconds - line->timer) / k_output_fade_seconds;
				color = line->color;
				rectangle2d bounds;

				color.alpha *= PIN(fade, 0.0f, 1.0f);
				shadow_color.alpha = color.alpha;

				bounds.x0 = render.camera.window_bounds.x0;
				bounds.x1 = render.camera.window_bounds.x1;
				bounds.y1 = y;
				y -= line_height;
				bounds.y0 = y;

				offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

				if (line->tabstop)
				{
					draw_string_set_tab_stops(terminal_tab_stops, NUMBEROF(terminal_tab_stops));
				}

				draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, &color, &shadow_color);
#ifdef TAG_BUILD
				rasterizer_draw_utf8_string(&bounds, NULL, NULL, 0, line->buffer, NULL);
#else
				rasterizer_draw_string(&bounds, NULL, NULL, 0, line->buffer);
#endif
				draw_string_set_tab_stops(terminal_tab_stops, 0);

				line_index = line->older_line_index;
			}
		}
	}
}

void terminal_printf(real_argb_color const *color, char const *format, ...)
{
	real_argb_color default_terminal_printf_color;

	default_terminal_printf_color.alpha = 1.0f;
	default_terminal_printf_color.red = 0.7f;
	default_terminal_printf_color.green = 0.7f;
	default_terminal_printf_color.blue = 0.7f;

	if (is_main_thread() && terminal_globals.initialized && !terminal_globals.suppress_output)
	{
		long line_index = terminal_new_line();

		match_assert(THIS_FILE, TERMINAL_LINE(447, 454), format);

		if (line_index != NONE)
		{
			output_line_datum *line = output_line_get(line_index);
			va_list arglist;

			line->timer = 0.0f;
			line->color = color ? *color : default_terminal_printf_color;

			va_start(arglist, format);
#ifdef TAG_BUILD
			cvsnzprintf(line->buffer, NUMBEROF(line->buffer), NUMBEROF(line->buffer), format, arglist);
#else
			cvsnzprintf(line->buffer, NUMBEROF(line->buffer), format, arglist);
#endif
			va_end(arglist);

			line->tabstop = strstr(line->buffer, "|t") != NULL;

			if (terminal_globals.console_output)
			{
				fprintf(stdout, "%s\n", line->buffer);
			}
		}
	}
}

static long terminal_new_line(void)
{
	long new_line_index;
	output_line_datum *output_line;

	if (terminal_globals.output_lines->count == k_output_maximum_lines)
	{
		terminal_remove_line(terminal_globals.oldest_output_line_index);
	}

	new_line_index = datum_new(terminal_globals.output_lines);
	match_assert(THIS_FILE, TERMINAL_LINE(141, 148), new_line_index!=NONE);

	output_line = output_line_get(new_line_index);
	output_line->newer_line_index = NONE;
	output_line->older_line_index = terminal_globals.newest_output_line_index;
	terminal_globals.newest_output_line_index = new_line_index;

	if (output_line->older_line_index != NONE)
	{
		output_line_get(output_line->older_line_index)->newer_line_index = new_line_index;
	}
	else
	{
		terminal_globals.oldest_output_line_index = new_line_index;
	}

	return new_line_index;
}

void terminal_printf(real_argb_color const *color, wchar_t const *format, ...)
{
	real_argb_color default_terminal_printf_color;

	default_terminal_printf_color.alpha = 1.0f;
	default_terminal_printf_color.red = 0.7f;
	default_terminal_printf_color.green = 0.7f;
	default_terminal_printf_color.blue = 0.7f;

	if (is_main_thread() && terminal_globals.initialized && !terminal_globals.suppress_output)
	{
		wchar_t *wide_buffer = new wchar_t[k_terminal_printf_maximum_line_length + 1];
		match_assert(THIS_FILE, 484, wide_buffer);
		long line_index = terminal_new_line();

		match_assert(THIS_FILE, 487, format);

		if (line_index != NONE)
		{
			output_line_datum *line = output_line_get(line_index);
			va_list arglist;

			line->timer = 0.0f;
			line->color = color ? *color : default_terminal_printf_color;

			va_start(arglist, format);
			cvsnzprintf(wide_buffer, k_terminal_printf_maximum_line_length, format, arglist);
			va_end(arglist);

			wchar_string_to_utf8_string(wide_buffer, (utf8 *)line->buffer, NUMBEROF(line->buffer));
			line->tabstop = strstr(line->buffer, "|t") != NULL;

			if (terminal_globals.console_output)
			{
				fwprintf(stdout, L"%s\n", wide_buffer);
			}
		}

		delete[] wide_buffer;
	}
}
