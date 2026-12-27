#ifndef __DRAW_STRING_H__
#define __DRAW_STRING_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

enum e_text_style
{
	_text_style_plain = NONE,
	_text_style_bold = 0,
	_text_style_italic,
	_text_style_condense,
	_text_style_underline,
	k_text_style_count
};

enum e_text_justification
{
	_text_justification_left = 0,
	_text_justification_right,
	_text_justification_center,
	_text_justification_custom_text_entry, // as left, but a line that is too long shows its end
	k_text_justifications_count
};

enum e_text_flags
{
	_draw_text_wrap_horizontally_bit = 0,
	_draw_text_wrap_vertically_bit,
	k_text_flags_count
};

enum
{
	k_maximum_number_of_tab_stops = 16
};

/* ---------- forward declarations */

struct dynamic_screen_vertex;
union point2d;
union real_argb_color;
union rectangle2d;
struct s_parse_string_state;
struct utf32;

/* ---------- types */

typedef bool (*draw_character_permutation_proc)(dynamic_screen_vertex *vertex, void *context);

typedef void (*draw_character_proc)(
	s_parse_string_state *parse_state,
	e_font_id font,
	utf32 character,
	unsigned long color,
	unsigned long shadow_color,
	real screen_x,
	real screen_y,
	real bitmap_xoffset,
	real bitmap_yoffset,
	real bitmap_width,
	real bitmap_height,
	real scale,
	draw_character_permutation_proc permutation_proc,
	void *permutation_context);

struct s_font_drawing_globals
{
	e_font_id current_font;
	unsigned long current_flags;
	e_text_style current_style;
	e_text_justification current_justification;
	real_argb_color current_color;
	bool has_shadow_color;
	real_argb_color current_shadow_color;
	draw_character_permutation_proc permutation_proc;
	void *permutation_context;
	short tab_stop_count;
	short tab_stops[k_maximum_number_of_tab_stops];
	bool truncate_text; // name ours: ends the text where the line is full
	short initial_indent;
	short paragraph_indent;
};

/* ---------- prototypes */

void draw_string_initialize(void);
void draw_string_initialize_for_new_map(void);
void draw_string_dispose_from_old_map(void);
void draw_string_dispose(void);
void draw_wchar_string_compute_bounds(rectangle2d const *bounds, wchar_t const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale);
void draw_utf32_string_compute_bounds(rectangle2d const *bounds, utf32 const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale);
void draw_string_set_indents(short initial_indent, short paragraph_indent);
void draw_string_set_color_allow_overbright(real_argb_color const *color);
void draw_string_set_shadow_color(real_argb_color const *shadow_color);
void draw_string_set_permutation_proc(draw_character_permutation_proc permutation_proc, void *permutation_context);
void draw_string_get_color(real_argb_color *color);
bool draw_string_get_shadow_color(real_argb_color *color);
void draw_string_set_format(e_text_style style, e_text_justification justification, unsigned long flags, bool truncate_text = false);
bool precache_string_for_font(char const *string, e_font_id font);
bool precache_wchar_string_for_font(wchar_t const *string, e_font_id font);
bool precache_utf32_string_for_font(utf32 const *string, e_font_id font);
bool precache_string(char const *string);
bool precache_wchar_string(wchar_t const *string);
bool precache_utf32_string(utf32 const *string);
void draw_utf32_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, real scale, utf32 const *string);
void draw_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, char const *string);
void draw_string_reset_state(void);
void draw_string_set_tab_stops(short const *tab_stops, short count);
void draw_string_set_color(real_argb_color const *color);
void draw_string_set_font(e_font_id font);
void draw_string_set_draw_mode(e_font_id font, e_text_style style, e_text_justification justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color, bool truncate_text = false);
#ifndef TAG_BUILD
void color_reduce_overbright(real_argb_color *color);
#endif

/* ---------- globals */

extern s_font_drawing_globals font_drawing_globals;

#endif // __DRAW_STRING_H__
