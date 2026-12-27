#ifndef __DRAW_STRING_H__
#define __DRAW_STRING_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	_text_style_plain = NONE,
	_text_style_bold = 0,
	_text_style_italic,
	_text_style_condense,
	_text_style_underline,
	NUMBER_OF_TEXT_STYLES
};

enum
{
	_text_justification_left = 0,
	_text_justification_right,
	_text_justification_center,
	NUMBER_OF_TEXT_JUSTIFICATIONS
};

enum
{
	_draw_text_wrap_horizontally_bit = 0,
	_draw_text_wrap_vertically_bit,
	NUMBER_OF_TEXT_FLAGS
};

enum
{
	MAXIMUM_NUMBER_OF_TAB_STOPS = 16
};

/* ---------- types */

struct parse_string_state
{
	font_id font;
	font_header *font_header;
	wchar_t const *string;
	short string_index;
	short style;
	short justification;
	utf32 character;
	utf32 previous_character;
	short result;
	short previous_result;

	/* The buttons of the controller have their own colors, 0 for other characters. */
	unsigned long character_color;
	unsigned long color;
	unsigned long shadow_color;
};

typedef void (*draw_character_proc)(parse_string_state *parse_state, font_header *font_header, font_character *character, unsigned long color, unsigned long shadow_color, short x0, short y0, short x, short y, short dx, short dy, real scale);

struct s_font_drawing_globals
{
	font_id current_font;
	unsigned long current_flags;
	short current_style;
	short current_justification;
	real_argb_color current_color;
	bool has_shadow_color;
	real_argb_color current_shadow_color;
	short tab_stop_count;
	short tab_stops[MAXIMUM_NUMBER_OF_TAB_STOPS];
	short initial_indent;
	short paragraph_indent;
};

/* ---------- prototypes */

void draw_string_initialize(void);
void draw_string_initialize_for_new_map(void);
void draw_string_dispose_from_old_map(void);
void draw_string_dispose(void);
void draw_string_reset_state(void);
void draw_unicode_string_compute_bounds(rectangle2d const *bounds, wchar_t const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale);
void draw_string_set_tab_stops(short const *tab_stops, short count);
void draw_string_set_indents(short initial_indent, short paragraph_indent);
void draw_string_set_color(real_argb_color const *color);
void draw_string_set_shadow_color(real_argb_color const *shadow_color);
void draw_string_get_color(real_argb_color *color);
bool draw_string_get_shadow_color(real_argb_color *color);
void draw_string_set_font(font_id font);
void draw_string_set_format(short style, short justification, unsigned long flags);
void draw_string_set_draw_mode(font_id font, short style, short justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color);
void draw_unicode_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, real scale, wchar_t const *string);
void string_to_unicode_string(char const *string, wchar_t *buffer, long buffer_size);
void draw_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, char const *string);

/* ---------- globals */

extern s_font_drawing_globals font_drawing_globals;

#endif // __DRAW_STRING_H__
