/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\text\\draw_string.cpp"

enum
{
	k_maximum_draw_string_buffer_size = 2048
};

enum e_parse_string_state
{
	_parsed_none = NONE,
	_parsed_end_of_string = 0,
	_parsed_end_of_line,
	_parsed_end_of_column,
	_parsed_justification_change,
	_parsed_character,
	k_parse_string_states_count
};

/* ---------- macros */

#define REAL_ARGB_TO_PIXEL32(alpha, red, green, blue) \
	(((unsigned long)(255.0f * alpha) << 24) | \
	((unsigned long)(255.0f * red) << 16) | \
	((unsigned long)(255.0f * green) << 8) | \
	(unsigned long)(255.0f * blue))

/* ---------- types */

#pragma pack(push, 1)

struct s_parse_string_state
{
	e_font_id font;
	s_font_header const *font_header;
	utf32 const *string;
	short string_index;
	short style;
	short justification;
	utf32 character;
	utf32 previous_character;
	bool can_line_break_before_current_character;
	bool wrap_horizontally;
	e_parse_string_state result;
	e_parse_string_state previous_result;
	unsigned long color;
	unsigned long shadow_color;
};

#pragma pack(pop)

struct s_line_results
{
	real width;
	long length;
};

struct s_text_bounds_globals
{
	rectangle2d bounds;
	short ascending_height;
	short descending_height;
};

/* ---------- prototypes */

static void text_bounds_draw_character(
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
static s_line_results build_one_line_of_text_to_draw(real_point2d const *cursor, real_rectangle2d const *local_bounds, real scale, s_parse_string_state *parse_state);
static e_font_id font_get_style(e_font_id font, short style);
static bool parse_string_new(
	s_parse_string_state *parse_state,
	utf32 const *string,
	unsigned long flags,
	e_font_id font,
	short style,
	short justification,
	real_argb_color const *color,
	bool const *has_shadow_color,
	real_argb_color const *shadow_color);
static e_parse_string_state parse_string(s_parse_string_state *parse_state);
static void draw_utf32_string_partial(
	draw_character_proc draw_character,
	real_point2d *cursor,
	real_rectangle2d const *bounds,
	real_rectangle2d const *clip,
	unsigned long color,
	unsigned long shadow_color,
	utf32 const *string,
	short string_index,
	short string_length,
	real scale);
static bool character_has_no_color(utf32 character);
static bool utf32_character_drawn(utf32 character);
static bool parse_string_state_recache_font_header(s_parse_string_state *parse_state);

/* ---------- globals */

static s_text_bounds_globals text_bounds_globals;
s_font_drawing_globals font_drawing_globals;

/* ---------- code */

void draw_string_initialize(void)
{
}

void draw_string_initialize_for_new_map(void)
{
	draw_string_reset_state();
}

void draw_string_dispose_from_old_map(void)
{
}

void draw_string_dispose(void)
{
}

void draw_string_reset_state(void)
{
	csmemset(&font_drawing_globals, 0, sizeof(font_drawing_globals));
	font_drawing_globals.current_font = _terminal_font;
	font_drawing_globals.tab_stop_count = 0;
	font_drawing_globals.current_flags = 0;
	font_drawing_globals.current_justification = _text_justification_left;
	font_drawing_globals.initial_indent = 0;
	font_drawing_globals.paragraph_indent = 0;
	draw_string_set_color(global_real_argb_white);
}

void draw_wchar_string_compute_bounds(rectangle2d const *bounds, wchar_t const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale)
{
	utf32 utf32_string[k_maximum_draw_string_buffer_size];

	wchar_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	draw_utf32_string_compute_bounds(bounds, utf32_string, text_bounds, cursor_bounds, scale);
}

void draw_utf32_string_compute_bounds(rectangle2d const *bounds, utf32 const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale)
{
	point2d cursor;
	s_font_header const *font_header = font_get_header(font_get_style(font_drawing_globals.current_font, font_drawing_globals.current_style));

	text_bounds_globals.bounds.x0 = text_bounds_globals.bounds.y0 = SHORT_MAX;
	text_bounds_globals.bounds.x1 = text_bounds_globals.bounds.y1 = SHORT_MIN;
	if (font_header)
	{
		text_bounds_globals.ascending_height = font_header->ascending_height;
		text_bounds_globals.descending_height = font_header->descending_height;
	}

	draw_utf32_string(text_bounds_draw_character, bounds, &cursor, NULL, 0, scale, string);

	cursor_bounds->x0 = cursor.x;
	cursor_bounds->x1 = cursor.x + 1;
	cursor_bounds->y0 = cursor.y - text_bounds_globals.ascending_height;
	cursor_bounds->y1 = cursor.y + text_bounds_globals.descending_height;
	*text_bounds = text_bounds_globals.bounds;
}

static void text_bounds_draw_character(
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
	void *permutation_context)
{
	s_font_header const *font_header = font_get_header(font);
	real x1 = screen_x + (scale * bitmap_width) + 1.0f;
	real y1 = screen_y + (scale * bitmap_height) + 1.0f;

	if (screen_x < text_bounds_globals.bounds.x0)
	{
		text_bounds_globals.bounds.x0 = (short)screen_x;
	}
	if (screen_y < text_bounds_globals.bounds.y0)
	{
		text_bounds_globals.bounds.y0 = (short)screen_y;
	}
	if (x1 > text_bounds_globals.bounds.x1)
	{
		text_bounds_globals.bounds.x1 = (short)x1;
	}
	if (y1 > text_bounds_globals.bounds.y1)
	{
		text_bounds_globals.bounds.y1 = (short)y1;
	}
	if (font_header)
	{
		text_bounds_globals.ascending_height = font_header->ascending_height;
		text_bounds_globals.descending_height = font_header->descending_height;
	}
}

void draw_string_set_tab_stops(short const *tab_stops, short count)
{
	match_assert(THIS_FILE, 251, count>=0 && count<k_maximum_number_of_tab_stops);

	font_drawing_globals.tab_stop_count = MIN(count, k_maximum_number_of_tab_stops);
	if (font_drawing_globals.tab_stop_count > 0)
	{
		csmemcpy(font_drawing_globals.tab_stops, tab_stops, font_drawing_globals.tab_stop_count * sizeof(short));
	}
}

void draw_string_set_indents(short initial_indent, short paragraph_indent)
{
	match_assert(THIS_FILE, 267, initial_indent>=0);
	match_assert(THIS_FILE, 268, paragraph_indent>=0);

	font_drawing_globals.initial_indent = initial_indent;
	font_drawing_globals.paragraph_indent = paragraph_indent;
}

void draw_string_set_color_allow_overbright(real_argb_color const *color)
{
	bool valid_color;

	match_assert(THIS_FILE, 279, color);

	valid_color = color->alpha >= 0.0f && color->alpha <= 1.0f
		&& color->red >= 0.0f && color->red <= 1.0f
		&& color->green >= 0.0f && color->green <= 1.0f
		&& color->blue >= 0.0f && color->blue <= 1.0f;
	font_drawing_globals.current_color = *color;

	if (!valid_color)
	{
		match_vwarn(THIS_FILE, 287, valid_color, "draw_string_set_color was given an out of range color");

		font_drawing_globals.current_color.alpha = PIN(font_drawing_globals.current_color.alpha, 0.0f, 1.0f);
		font_drawing_globals.current_color.red = PIN(font_drawing_globals.current_color.red, 0.0f, 1.0f);
		font_drawing_globals.current_color.green = PIN(font_drawing_globals.current_color.green, 0.0f, 1.0f);
		font_drawing_globals.current_color.blue = PIN(font_drawing_globals.current_color.blue, 0.0f, 1.0f);
	}
}

void draw_string_set_color(real_argb_color const *color)
{
	real_argb_color use_color = *color;
	real intensity_threshold = 0.68f;
	bool is_overbright = true;

	is_overbright &= use_color.red > intensity_threshold;
	is_overbright &= use_color.green > intensity_threshold;
	is_overbright &= use_color.blue > intensity_threshold;

	if (is_overbright)
	{
		real white = MIN(use_color.red, MIN(use_color.green, use_color.blue));
		real adjustment;

		white = PIN(white, intensity_threshold, 1.0f);
		adjustment = intensity_threshold / white;
		use_color.red *= adjustment;
		use_color.green *= adjustment;
		use_color.blue *= adjustment;
	}

	draw_string_set_color_allow_overbright(&use_color);
}

void draw_string_set_shadow_color(real_argb_color const *shadow_color)
{
	if (shadow_color)
	{
		match_assert(THIS_FILE, 333, (shadow_color->alpha >= 0.f) && (shadow_color->alpha <= 1.f));
		match_assert(THIS_FILE, 334, (shadow_color->red >= 0.f) && (shadow_color->red <= 1.f));
		match_assert(THIS_FILE, 335, (shadow_color->green >= 0.f) && (shadow_color->green <= 1.f));
		match_assert(THIS_FILE, 336, (shadow_color->blue >= 0.f) && (shadow_color->blue <= 1.f));

		font_drawing_globals.has_shadow_color = true;
		font_drawing_globals.current_shadow_color = *shadow_color;
	}
	else
	{
		font_drawing_globals.has_shadow_color = false;
	}
}

void draw_string_set_permutation_proc(draw_character_permutation_proc permutation_proc, void *permutation_context)
{
	font_drawing_globals.permutation_proc = permutation_proc;
	font_drawing_globals.permutation_context = permutation_context;
}

void draw_string_get_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 362, color);

	*color = font_drawing_globals.current_color;
}

bool draw_string_get_shadow_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 369, color);

	*color = font_drawing_globals.current_shadow_color;

	return font_drawing_globals.has_shadow_color;
}

void draw_string_set_font(e_font_id font)
{
	font_get_header(font);
	font_drawing_globals.current_font = font;
}

void draw_string_set_format(e_text_style style, e_text_justification justification, unsigned long flags)
{
	match_assert(THIS_FILE, 389, VALID_BITS(flags, k_text_flags_count));
	match_assert(THIS_FILE, 390, style==_text_style_plain || (style>=0 && style<k_text_style_count));
	match_assert(THIS_FILE, 391, justification>=0 && justification<k_text_justifications_count);

	font_drawing_globals.current_style = style;
	font_drawing_globals.current_justification = justification;
	font_drawing_globals.current_flags = flags;
}

void draw_string_set_draw_mode(e_font_id font, e_text_style style, e_text_justification justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color)
{
	draw_string_set_font(font);
	draw_string_set_color(color);
	draw_string_set_shadow_color(shadow_color);
	draw_string_set_format(style, justification, flags);
}

bool precache_string_for_font(char const *string, e_font_id font)
{
	utf32 utf32_string[k_maximum_draw_string_buffer_size];
	bool result;

	ascii_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	result = precache_utf32_string_for_font(utf32_string, font);

	return result;
}

bool precache_wchar_string_for_font(wchar_t const *string, e_font_id font)
{
	utf32 utf32_string[k_maximum_draw_string_buffer_size];
	bool result;

	wchar_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	result = precache_utf32_string_for_font(utf32_string, font);

	return result;
}

bool precache_utf32_string_for_font(utf32 const *string, e_font_id font)
{
	bool string_ready = true;
	s_parse_string_state parse_state;

	if (parse_string_new(&parse_state, string, font_drawing_globals.current_flags, font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
		&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
	{
		do
		{
			parse_string(&parse_state);
			if (parse_state.result == _parsed_character)
			{
				bool character_ready = font_character_predict(font, parse_state.character);

				if (!character_ready)
				{
					string_ready = false;
				}
			}
		}
		while (parse_state.result != _parsed_end_of_string);
	}

	return string_ready;
}

bool precache_string(char const *string)
{
	return precache_string_for_font(string, font_drawing_globals.current_font);
}

bool precache_wchar_string(wchar_t const *string)
{
	return precache_wchar_string_for_font(string, font_drawing_globals.current_font);
}

bool precache_utf32_string(utf32 const *string)
{
	return precache_utf32_string_for_font(string, font_drawing_globals.current_font);
}

void draw_utf32_string(
	draw_character_proc draw_character,
	rectangle2d const *bounds,
	point2d *cursor_reference,
	rectangle2d const *clip,
	short height_adjust,
	real scale,
	utf32 const *string)
{
	s_parse_string_state parse_state;
	real_point2d cursor;
	short tab_stop_index = 0;
	short line_count = 0;
	short tab_stop_line_count = 0;
	short maximum_tab_stop_line_count = 0;

	match_assert(THIS_FILE, 614, bounds);
	match_assert(THIS_FILE, 615, string);

	cursor.x = bounds->x0;
	cursor.y = bounds->y0;

	if (parse_string_new(&parse_state, string, font_drawing_globals.current_flags, font_drawing_globals.current_font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
		&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
	{
		do
		{
			s_line_results line_result;
			real_rectangle2d line_bounds;
			long justification = parse_state.justification;
			long start_index = parse_state.string_index;

			line_bounds.x0 = bounds->x0;
			line_bounds.x1 = bounds->x1;
			line_bounds.y0 = bounds->y0;
			line_bounds.y1 = bounds->y1;

			if (font_drawing_globals.tab_stop_count > 0)
			{
				match_assert(THIS_FILE, 647, tab_stop_index>=0 && tab_stop_index<=font_drawing_globals.tab_stop_count);

				if (tab_stop_index)
				{
					line_bounds.x0 = font_drawing_globals.tab_stops[tab_stop_index - 1] * scale;
				}
				else if (line_count)
				{
					line_bounds.x0 += font_drawing_globals.paragraph_indent * scale;
				}
				else
				{
					line_bounds.x0 += font_drawing_globals.initial_indent * scale;
				}

				if (tab_stop_index < font_drawing_globals.tab_stop_count)
				{
					line_bounds.x1 = font_drawing_globals.tab_stops[tab_stop_index] * scale;
				}
			}
			else
			{
				if (line_count)
				{
					line_bounds.x0 += font_drawing_globals.paragraph_indent * scale;
				}
				else
				{
					line_bounds.x0 += font_drawing_globals.initial_indent * scale;
				}
			}

			cursor.x = line_bounds.x0 + (parse_state.font_header->leading_width * scale);
			cursor.y = line_bounds.y0 + ((parse_state.font_header->ascending_height + (line_count + tab_stop_line_count) *
				(parse_state.font_header->ascending_height + parse_state.font_header->descending_height + height_adjust + parse_state.font_header->leading_height)) * scale);

			line_result = build_one_line_of_text_to_draw(&cursor, &line_bounds, scale, &parse_state);

			switch (justification)
			{
			case _text_justification_center:
				cursor.x = line_bounds.x0 + (line_bounds.x1 - line_bounds.x0 - line_result.width) * 0.5f;
				break;

			case _text_justification_right:
				cursor.x = line_bounds.x0 + (line_bounds.x1 - line_bounds.x0) - line_result.width - parse_state.font_header->leading_width;
				break;
			}

			if (cursor.y < line_bounds.y1)
			{
				real_rectangle2d real_clip;
				real_rectangle2d const *clip_reference;

				if (clip)
				{
					real_clip.x0 = clip->x0;
					real_clip.x1 = clip->x1;
					real_clip.y0 = clip->y0;
					real_clip.y1 = clip->y1;
					clip_reference = &real_clip;
				}
				else
				{
					clip_reference = NULL;
				}

				draw_utf32_string_partial(draw_character, &cursor, &line_bounds, clip_reference, parse_state.color, parse_state.shadow_color, string, (short)start_index, (short)line_result.length, scale);
			}
			parse_state.string_index = (short)line_result.length;

			switch (parse_state.result)
			{
			case _parsed_character:
				tab_stop_line_count += 1;
				if (tab_stop_line_count > maximum_tab_stop_line_count)
				{
					maximum_tab_stop_line_count = tab_stop_line_count;
				}
				break;

			case _parsed_end_of_column:
				if (tab_stop_index < font_drawing_globals.tab_stop_count)
				{
					tab_stop_index += 1;
					tab_stop_line_count = 0;
				}
				break;

			case _parsed_justification_change:
				tab_stop_line_count = 0;
				break;

			case _parsed_end_of_line:
				tab_stop_index = 0;
				tab_stop_line_count = 0;
				line_count += maximum_tab_stop_line_count + 1;
				maximum_tab_stop_line_count = 0;
				break;

			case _parsed_end_of_string:
				break;

			default:
				match_halt(THIS_FILE, 762);
			}
		}
		while (parse_state.result != _parsed_end_of_string);
	}

	if (cursor_reference)
	{
		cursor_reference->x = (short)cursor.x;
		cursor_reference->y = (short)cursor.y;
	}
}

static s_line_results build_one_line_of_text_to_draw(real_point2d const *cursor, real_rectangle2d const *local_bounds, real scale, s_parse_string_state *parse_state)
{
	e_parse_string_state last_parse_state_result = _parsed_none;
	long line_length = 0;
	real line_width = 0.0f;
	long word_wrap_length = 0;
	real word_wrap_width;
	long characters_in_span = 0;
	bool done = false;
	s_line_results results;

	while (!done)
	{
		bool wrap = false;

		parse_string(parse_state);
		if (parse_state->result == _parsed_character)
		{
			s_font_character const *character = font_cache_character_load(parse_state->font, parse_state->character);

			if (character)
			{
				real kerning_offset = font_get_kerning_pair_offset(parse_state->font_header, parse_state->previous_character.character, parse_state->character.character) * scale;
				real initial_offset = character->initial_offset * scale;
				real character_width = character->character_width * scale;
				real character_bitmap_width = character->character_width * scale;

				if (parse_state->can_line_break_before_current_character)
				{
					word_wrap_length = line_length;
					word_wrap_width = line_width;
				}

				if (cursor->x + line_width + kerning_offset + initial_offset + character_bitmap_width < local_bounds->x1 || characters_in_span == 0)
				{
					line_width += kerning_offset + initial_offset + character_width;
					characters_in_span++;
				}
				else if (TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_horizontally_bit))
				{
					if (word_wrap_length > 0)
					{
						line_length = word_wrap_length;
						line_width = word_wrap_width;
						wrap = true;
					}
					done = true;
				}
			}
		}
		else
		{
			done = true;
		}

		if (!wrap)
		{
			line_length = parse_state->string_index;
		}
		last_parse_state_result = parse_state->result;
	}

	results.length = line_length;
	results.width = line_width;

	return results;
}

static e_font_id font_get_style(e_font_id font, short style)
{
	match_assert(THIS_FILE, 786, style==_text_style_plain || (style>=0 && style<k_text_style_count));

	/* there are no styled fonts */
	return style == _text_style_plain ? font : font;
}

static bool parse_string_new(
	s_parse_string_state *parse_state,
	utf32 const *string,
	unsigned long flags,
	e_font_id font,
	short style,
	short justification,
	real_argb_color const *color,
	bool const *has_shadow_color,
	real_argb_color const *shadow_color)
{
	match_assert(THIS_FILE, 812, style==_text_style_plain || (style>=0 && style<k_text_style_count));
	match_assert(THIS_FILE, 813, justification>=0 && justification<k_text_justifications_count);

	csmemset(parse_state, 0, sizeof(*parse_state));
	parse_state->font = font;
	parse_state->string = string;
	parse_state->string_index = 0;
	parse_state->style = style;
	parse_state->justification = justification;
	parse_state->can_line_break_before_current_character = false;
	parse_state->wrap_horizontally = TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_horizontally_bit);
	parse_state->color = REAL_ARGB_TO_PIXEL32(color->alpha, color->red, color->green, color->blue);
	if (*has_shadow_color)
	{
		parse_state->shadow_color = REAL_ARGB_TO_PIXEL32(MIN(shadow_color->alpha, color->alpha), shadow_color->red, shadow_color->green, shadow_color->blue);
	}
	else
	{
		parse_state->shadow_color = 0;
	}

	return parse_string_state_recache_font_header(parse_state);
}

static e_parse_string_state parse_string(s_parse_string_state *parse_state)
{
	e_parse_string_state result = _parsed_none;
	utf32 character;

	do
	{
		character = parse_state->string[parse_state->string_index];
		parse_state->string_index++;

		switch (character.character)
		{
		case _unicode_private_use_justification_left:
			parse_state->justification = _text_justification_left;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_right:
			parse_state->justification = _text_justification_right;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_center:
			parse_state->justification = _text_justification_center;
			result = _parsed_justification_change;
			break;

		case _unicode_end_of_line:
			result = _parsed_end_of_line;
			break;

		case _unicode_end_of_column:
			result = _parsed_end_of_column;
			break;

		case _unicode_newline_ignored:
			break;

		case _unicode_end_of_string:
			result = _parsed_end_of_string;
			break;

		default:
			if (parse_state->wrap_horizontally)
			{
				parse_state->can_line_break_before_current_character = utf32_can_line_break(parse_state->character, character);
			}
			else
			{
				parse_state->can_line_break_before_current_character = false;
			}
			result = _parsed_character;
			break;
		}
	}
	while (result == _parsed_none);

	match_assert(THIS_FILE, 901, result!=_parsed_none);

	switch (parse_state->previous_result)
	{
	case _parsed_character:
		parse_state->previous_character = parse_state->character;
		break;

	default:
		parse_state->previous_character.character = _unicode_end_of_string;
		break;
	}

	parse_state->previous_result = parse_state->result;
	parse_state->character = character;
	parse_state->result = result;

	return result;
}

static void draw_utf32_string_partial(
	draw_character_proc draw_character,
	real_point2d *cursor,
	real_rectangle2d const *bounds,
	real_rectangle2d const *clip,
	unsigned long color,
	unsigned long shadow_color,
	utf32 const *string,
	short string_index,
	short string_length,
	real scale)
{
	real clip_left = SHORT_MIN;
	real clip_top = SHORT_MIN;
	real clip_right = SHORT_MAX;
	real clip_bottom = SHORT_MAX;

	if (bounds)
	{
		if (bounds->x0 > clip_left)
		{
			clip_left = bounds->x0;
		}
		if (bounds->x1 < clip_right)
		{
			clip_right = bounds->x1;
		}
		if (bounds->y0 > clip_top)
		{
			clip_top = bounds->y0;
		}
		if (bounds->y1 < clip_bottom)
		{
			clip_bottom = bounds->y1;
		}
	}

	if (clip)
	{
		if (clip->x0 > clip_left)
		{
			clip_left = clip->x0;
		}
		if (clip->x1 < clip_right)
		{
			clip_right = clip->x1;
		}
		if (clip->y0 > clip_top)
		{
			clip_top = clip->y0;
		}
		if (clip->y1 < clip_bottom)
		{
			clip_bottom = clip->y1;
		}
	}

	if (clip_left < clip_right && clip_top < clip_bottom)
	{
		s_parse_string_state parse_state;

		if (parse_string_new(&parse_state, string, font_drawing_globals.current_flags, font_drawing_globals.current_font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
			&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
		{
			parse_state.string_index = string_index;

			while (parse_state.string_index < string_length)
			{
				s_font_character const *character = NULL;

				parse_string(&parse_state);

				if (parse_state.character.character == _unicode_end_of_string)
				{
					match_assert(THIS_FILE, 1071, parse_state.string_index==string_length);
					break;
				}

				if (parse_state.result == _parsed_character && utf32_character_drawn(parse_state.character))
				{
					character = font_cache_character_load(parse_state.font, parse_state.character);
				}

				if (character)
				{
					real source_dx = 0.0f;
					real source_dy = 0.0f;
					real width = character->bitmap_width;
					real height = character->bitmap_height;
					real kerning_offset = font_get_kerning_pair_offset(parse_state.font_header, parse_state.previous_character.character, parse_state.character.character) * scale;
					real initial_offset = character->initial_offset * scale;
					real screen_x = initial_offset + kerning_offset + cursor->x;
					real screen_y = cursor->y - character->bitmap_origin_y * scale;

					if (screen_x + width > clip_right)
					{
						width = clip_right - screen_x;
					}
					if (screen_x < clip_left)
					{
						source_dx = clip_left - screen_x;
						screen_x = clip_left;
						width -= source_dx;
					}

					if (screen_y + height > clip_bottom)
					{
						height = clip_bottom - screen_y;
					}
					if (screen_y < clip_top)
					{
						source_dy = clip_top - screen_y;
						screen_y = clip_top;
						height -= source_dy;
					}

					if (width > 0.0f && height > 0.0f)
					{
						unsigned long text_color = color;

						if (character_has_no_color(parse_state.character))
						{
							text_color |= 0xFFFFFF;
						}

						draw_character(&parse_state, parse_state.font, parse_state.character, text_color, shadow_color, screen_x, screen_y, source_dx, source_dy, width, height, scale,
							font_drawing_globals.permutation_proc, font_drawing_globals.permutation_context);
					}

					cursor->x += character->character_width * scale + initial_offset + kerning_offset;
				}
			}
		}
	}
}

static bool character_has_no_color(utf32 character)
{
	bool result = false;

	if (character.character >= _unicode_private_font_icon_first_weapon && character.character <= _unicode_private_font_icon_last_weapon)
	{
		result = false;
	}
	else if (character.character >= k_first_unicode_private_use_character && character.character <= k_last_unicode_private_sequence_character)
	{
		switch (character.character)
		{
		case _unicode_character_private_use_winking_face:
		case _unicode_character_private_use_open_mouth:
		case _unicode_character_private_use_neutral_face:
		case _unicode_character_private_use_taunt_face:
		case _unicode_character_private_use_lock_icon:
		case _unicode_private_font_icon_left_trigger:
		case _unicode_private_font_icon_right_trigger:
		case _unicode_private_font_icon_dpad_up:
		case _unicode_private_font_icon_dpad_down:
		case _unicode_private_font_icon_dpad_left:
		case _unicode_private_font_icon_dpad_right:
		case _unicode_private_font_icon_start_button:
		case _unicode_private_font_icon_back_button:
		case _unicode_private_font_icon_left_thumb:
		case _unicode_private_font_icon_right_thumb:
		case _unicode_private_font_icon_left_stick:
		case _unicode_private_font_icon_right_stick:
		case _unicode_private_font_icon_animating_left_thumbstick0:
		case _unicode_private_font_icon_animating_left_thumbstick1:
		case _unicode_private_font_icon_animating_left_thumbstick2:
		case _unicode_private_font_icon_animating_right_thumbstick0:
		case _unicode_private_font_icon_animating_right_thumbstick1:
		case _unicode_private_font_icon_animating_right_thumbstick2:
			result = false;
			break;

		default:
			result = true;
			break;
		}
	}

	return result;
}

static bool utf32_character_drawn(utf32 character)
{
	bool drawn = true;

	switch (character.character)
	{
	case _unicode_end_of_string:
	case _unicode_control_character_start_of_heading:
	case _unicode_control_character_start_of_text:
	case _unicode_control_character_end_of_text:
	case _unicode_control_character_end_of_transmission:
	case _unicode_control_character_enquiry:
	case _unicode_control_character_acknowledge:
	case _unicode_control_character_bell:
	case _unicode_control_character_backspace:
	case _unicode_end_of_column:
	case _unicode_newline_ignored:
	case _unicode_control_character_line_tabulation:
	case _unicode_control_character_form_feed:
	case _unicode_end_of_line:
	case _unicode_control_character_shift_out:
	case _unicode_control_character_shift_in:
	case _unicode_control_character_data_link_escape:
	case _unicode_control_character_device_control_one:
	case _unicode_control_character_device_control_two:
	case _unicode_control_character_device_control_three:
	case _unicode_control_character_device_control_four:
	case _unicode_control_character_negative_acknowledge:
	case _unicode_control_character_synchronous_idle:
	case _unicode_control_character_end_of_transmission_block:
	case _unicode_control_character_cancel:
	case _unicode_control_character_end_of_medium:
	case _unicode_control_character_substitute:
	case _unicode_control_character_escape:
	case _unicode_control_character_information_seperator_four:
	case _unicode_control_character_information_seperator_three:
	case _unicode_control_character_information_seperator_two:
	case _unicode_control_character_information_seperator_one:
		drawn = false;
		break;
	}

	return drawn;
}

static bool parse_string_state_recache_font_header(s_parse_string_state *parse_state)
{
	e_font_id styled_font = font_get_style(parse_state->font, parse_state->style);
	s_font_header const *font_header = font_get_header(styled_font);

	parse_state->font_header = font_header;

	return parse_state->font_header != NULL;
}

void draw_string(
	draw_character_proc draw_character,
	rectangle2d const *bounds,
	point2d *cursor_reference,
	rectangle2d const *clip,
	short height_adjust,
	char const *string)
{
	utf32 utf32_string[k_maximum_draw_string_buffer_size];

	ascii_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	draw_utf32_string(draw_character, bounds, cursor_reference, clip, height_adjust, 1.0f, utf32_string);
}
