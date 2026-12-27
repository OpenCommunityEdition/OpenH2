/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\text\\draw_string.cpp"

enum
{
	MAXIMUM_DRAW_STRING_LENGTH = 2048
};

enum
{
	_parsed_end_of_string = 0,
	_parsed_end_of_line,
	_parsed_end_of_word,
	_parsed_end_of_column,
	_parsed_justification_change,
	_parsed_character
};

/* ---------- macros */

#define REAL_ARGB_COLOR_TO_PIXEL32(color) \
	(((unsigned long)(255.0f * (color)->alpha) << 24) | \
	((unsigned long)(255.0f * (color)->red) << 16) | \
	((unsigned long)(255.0f * (color)->green) << 8) | \
	(unsigned long)(255.0f * (color)->blue))

/* ---------- types */

struct s_text_bounds_globals
{
	rectangle2d bounds;
	short ascending_height;
	short descending_height;
};

/* ---------- prototypes */

static void text_bounds_draw_character(parse_string_state *parse_state, font_header *font_header, font_character *character, unsigned long color, unsigned long shadow_color, short x0, short y0, short x, short y, short dx, short dy, real scale);
static font_id font_get_style(font_id font, short style);
static bool parse_string_new(parse_string_state *state, wchar_t const *string, font_id font, short style, short justification, real_argb_color const *color, bool const *has_shadow_color, real_argb_color const *shadow_color);
static short parse_string(parse_string_state *state);
static void draw_unicode_string_partial(draw_character_proc draw_character, point2d *cursor, rectangle2d const *bounds, rectangle2d const *clip, unsigned long color, unsigned long shadow_color, wchar_t const *string, short string_index, short string_length, real scale);
static bool parse_string_state_recache_font_header(parse_string_state *parse_state);
static bool character_can_end_words(wchar_t character);
static bool character_can_begin_words(wchar_t character);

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
	font_drawing_globals.current_font = _invalid_font;
	font_drawing_globals.tab_stop_count = 0;
	font_drawing_globals.current_flags = 0;
	font_drawing_globals.current_justification = _text_justification_left;
	font_drawing_globals.initial_indent = 0;
	font_drawing_globals.paragraph_indent = 0;
}

void draw_unicode_string_compute_bounds(rectangle2d const *bounds, wchar_t const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds, real scale)
{
	point2d cursor;
	font_header *font_header = font_get_header(font_get_style(font_drawing_globals.current_font, font_drawing_globals.current_style));

	text_bounds_globals.bounds.x0 = text_bounds_globals.bounds.y0 = SHORT_MAX;
	text_bounds_globals.bounds.x1 = text_bounds_globals.bounds.y1 = SHORT_MIN;
	if (font_header)
	{
		text_bounds_globals.ascending_height = font_header->ascending_height;
		text_bounds_globals.descending_height = font_header->descending_height;
	}

	draw_unicode_string(text_bounds_draw_character, bounds, &cursor, NULL, 0, scale, string);

	cursor_bounds->x0 = cursor.x;
	cursor_bounds->x1 = cursor.x + 1;
	cursor_bounds->y0 = cursor.y - text_bounds_globals.ascending_height;
	cursor_bounds->y1 = cursor.y + text_bounds_globals.descending_height;

	text_bounds->x0 = text_bounds_globals.bounds.x0;
	text_bounds->y0 = bounds->y0;
	text_bounds->x1 = text_bounds_globals.bounds.x1;
	text_bounds->y1 = cursor_bounds->y1;
}

static void text_bounds_draw_character(parse_string_state *parse_state, font_header *font_header, font_character *character, unsigned long color, unsigned long shadow_color, short x0, short y0, short x, short y, short dx, short dy, real scale)
{
	short x1 = x0 + (short)(dx * scale);
	short y1 = y0 + (short)(dy * scale);

	if (x0 < text_bounds_globals.bounds.x0)
	{
		text_bounds_globals.bounds.x0 = x0;
	}
	if (y0 < text_bounds_globals.bounds.y0)
	{
		text_bounds_globals.bounds.y0 = y0;
	}
	if (x1 > text_bounds_globals.bounds.x1)
	{
		text_bounds_globals.bounds.x1 = x1;
	}
	if (y1 > text_bounds_globals.bounds.y1)
	{
		text_bounds_globals.bounds.y1 = y1;
	}
	if (font_header)
	{
		text_bounds_globals.ascending_height = font_header->ascending_height;
		text_bounds_globals.descending_height = font_header->descending_height;
	}
}

void draw_string_set_tab_stops(short const *tab_stops, short count)
{
	match_assert(THIS_FILE, 227, count>=0 && count<MAXIMUM_NUMBER_OF_TAB_STOPS);

	font_drawing_globals.tab_stop_count = MIN(count, MAXIMUM_NUMBER_OF_TAB_STOPS);
	if (font_drawing_globals.tab_stop_count > 0)
	{
		csmemcpy(font_drawing_globals.tab_stops, tab_stops, font_drawing_globals.tab_stop_count * sizeof(short));
	}
}

void draw_string_set_indents(short initial_indent, short paragraph_indent)
{
	match_assert(THIS_FILE, 243, initial_indent>=0);
	match_assert(THIS_FILE, 244, paragraph_indent>=0);

	font_drawing_globals.initial_indent = initial_indent;
	font_drawing_globals.paragraph_indent = paragraph_indent;
}

void draw_string_set_color(real_argb_color const *color)
{
	match_assert(THIS_FILE, 255, color);
	match_assert(THIS_FILE, 256, (color->alpha >= 0.f) && (color->alpha <= 1.f));
	match_assert(THIS_FILE, 257, (color->red >= 0.f) && (color->red <= 1.f));
	match_assert(THIS_FILE, 258, (color->green >= 0.f) && (color->green <= 1.f));
	match_assert(THIS_FILE, 259, (color->blue >= 0.f) && (color->blue <= 1.f));

	font_drawing_globals.current_color = *color;

	real overbright_threshold = 0.68f;
	bool is_overbright = true;

	is_overbright &= font_drawing_globals.current_color.red > overbright_threshold;
	is_overbright &= font_drawing_globals.current_color.green > overbright_threshold;
	is_overbright &= font_drawing_globals.current_color.blue > overbright_threshold;

	if (is_overbright)
	{
		font_drawing_globals.current_color.red *= overbright_threshold;
		font_drawing_globals.current_color.green *= overbright_threshold;
		font_drawing_globals.current_color.blue *= overbright_threshold;
	}
}

void draw_string_set_shadow_color(real_argb_color const *shadow_color)
{
	if (shadow_color)
	{
		match_assert(THIS_FILE, 287, (shadow_color->alpha >= 0.f) && (shadow_color->alpha <= 1.f));
		match_assert(THIS_FILE, 288, (shadow_color->red >= 0.f) && (shadow_color->red <= 1.f));
		match_assert(THIS_FILE, 289, (shadow_color->green >= 0.f) && (shadow_color->green <= 1.f));
		match_assert(THIS_FILE, 290, (shadow_color->blue >= 0.f) && (shadow_color->blue <= 1.f));

		font_drawing_globals.has_shadow_color = true;
		font_drawing_globals.current_shadow_color = *shadow_color;
	}
	else
	{
		font_drawing_globals.has_shadow_color = false;
	}
}

void draw_string_get_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 306, color);

	*color = font_drawing_globals.current_color;
}

bool draw_string_get_shadow_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 313, color);

	*color = font_drawing_globals.current_shadow_color;

	return font_drawing_globals.has_shadow_color;
}

void draw_string_set_font(font_id font)
{
	font_get_header(font);
	font_drawing_globals.current_font = font;
}

void draw_string_set_format(short style, short justification, unsigned long flags)
{
	match_assert(THIS_FILE, 333, VALID_FLAGS(flags, NUMBER_OF_TEXT_FLAGS));
	match_assert(THIS_FILE, 334, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));
	match_assert(THIS_FILE, 335, justification>=0 && justification<NUMBER_OF_TEXT_JUSTIFICATIONS);

	font_drawing_globals.current_style = style;
	font_drawing_globals.current_justification = justification;
	font_drawing_globals.current_flags = flags;
}

void draw_string_set_draw_mode(font_id font, short style, short justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color)
{
	draw_string_set_font(font);
	draw_string_set_color(color);
	draw_string_set_shadow_color(shadow_color);
	draw_string_set_format(style, justification, flags);
}

void draw_unicode_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, real scale, wchar_t const *string)
{
	parse_string_state parse_state;
	point2d cursor;
	short tab_stop_index = 0;
	short line_count = 0;
	short tab_stop_line_count = 0;
	short maximum_tab_stop_line_count = 0;

	match_assert(THIS_FILE, 387, bounds);
	match_assert(THIS_FILE, 388, string);

	cursor.x = bounds->x0;
	cursor.y = bounds->y0;

	if (parse_string_new(&parse_state, string, font_drawing_globals.current_font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
		&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
	{
		do
		{
			short line_length;
			short line_width = 0;
			short word_wrap_length = 0;
			short word_wrap_width;
			short last_parse_state_result = NONE;
			short justification = parse_state.justification;
			short string_index = parse_state.string_index;
			bool done = false;
			rectangle2d local_bounds = *bounds;

			if (font_drawing_globals.tab_stop_count > 0)
			{
				match_assert(THIS_FILE, 426, tab_stop_index>=0 && tab_stop_index<=font_drawing_globals.tab_stop_count);

				if (tab_stop_index)
				{
					local_bounds.x0 = (short)(font_drawing_globals.tab_stops[tab_stop_index - 1] * scale);
				}
				else if (line_count)
				{
					local_bounds.x0 += (short)(font_drawing_globals.paragraph_indent * scale);
				}
				else
				{
					local_bounds.x0 += (short)(font_drawing_globals.initial_indent * scale);
				}

				if (tab_stop_index < font_drawing_globals.tab_stop_count)
				{
					local_bounds.x1 = (short)(font_drawing_globals.tab_stops[tab_stop_index] * scale);
				}
			}
			else
			{
				if (line_count)
				{
					local_bounds.x0 += (short)(font_drawing_globals.paragraph_indent * scale);
				}
				else
				{
					local_bounds.x0 += (short)(font_drawing_globals.initial_indent * scale);
				}
			}

			cursor.x = local_bounds.x0 + (short)(parse_state.font_header->leading_width * scale);
			cursor.y = local_bounds.y0 + (short)((parse_state.font_header->ascending_height + (line_count + tab_stop_line_count) *
				(parse_state.font_header->ascending_height + parse_state.font_header->descending_height + height_adjust + parse_state.font_header->leading_height)) * scale);

			while (!done)
			{
				bool wrap = false;

				parse_string(&parse_state);
				if (parse_state.result == _parsed_end_of_word || parse_state.result == _parsed_character)
				{
					font_character *character = font_character_load(parse_state.font_header, parse_state.character);

					if (character)
					{
						if (parse_state.result != _parsed_end_of_word && last_parse_state_result == _parsed_end_of_word)
						{
							word_wrap_length = line_length;
							word_wrap_width = line_width;
						}

						if (cursor.x + line_width + (short)(character->bitmap_width * scale) < local_bounds.x1)
						{
							line_width += (short)(character->character_width * scale);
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
					line_length = parse_state.string_index;
				}
				last_parse_state_result = parse_state.result;
			}

			switch (justification)
			{
			case _text_justification_center:
				cursor.x = local_bounds.x0 + ((rectangle2d_width(&local_bounds) - line_width) >> 1);
				break;

			case _text_justification_right:
				cursor.x = local_bounds.x0 + rectangle2d_width(&local_bounds) - line_width - parse_state.font_header->leading_width;
				break;
			}

			if (cursor.y < local_bounds.y1)
			{
				draw_unicode_string_partial(draw_character, &cursor, &local_bounds, clip, parse_state.color, parse_state.shadow_color, string, string_index, line_length, scale);
			}
			parse_state.string_index = line_length;

			switch (parse_state.result)
			{
			case _parsed_end_of_word:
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
				break;

			case _parsed_end_of_string:
				break;

			default:
				match_halt(THIS_FILE, 573);
			}
		}
		while (parse_state.result != _parsed_end_of_string);
	}

	if (cursor_reference)
	{
		*cursor_reference = cursor;
	}
}

static font_id font_get_style(font_id font, short style)
{
	match_assert(THIS_FILE, 593, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));

	/* there are no styled fonts */
	return style == _text_style_plain ? font : font;
}

static bool parse_string_new(parse_string_state *state, wchar_t const *string, font_id font, short style, short justification, real_argb_color const *color, bool const *has_shadow_color, real_argb_color const *shadow_color)
{
	match_assert(THIS_FILE, 618, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));
	match_assert(THIS_FILE, 619, justification>=0 && justification<NUMBER_OF_TEXT_JUSTIFICATIONS);

	state->font = font;
	state->string = string;
	state->string_index = 0;
	state->style = style;
	state->justification = justification;
	state->color = REAL_ARGB_COLOR_TO_PIXEL32(color);
	if (*has_shadow_color)
	{
		state->shadow_color = REAL_ARGB_COLOR_TO_PIXEL32(shadow_color);
	}
	else
	{
		state->shadow_color = 0;
	}

	return parse_string_state_recache_font_header(state);
}

static short parse_string(parse_string_state *state)
{
	short result = NONE;
	wchar_t character;

	state->character_color = 0;

	do
	{
		character = state->string[state->string_index];
		state->string_index++;

		switch (character)
		{
		case _unicode_private_use_justification_left:
			state->justification = _text_justification_left;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_right:
			state->justification = _text_justification_right;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_center:
			state->justification = _text_justification_center;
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
			{
				short next_string_index = state->string_index;
				wchar_t next_character = state->string[next_string_index];

				next_string_index++;

				if (character >= k_first_unicode_private_font_icon && character <= k_last_unicode_private_font_icon)
				{
					switch (character)
					{
					case _unicode_private_font_icon_a_button: state->character_color = 0xFF76D36B; break;
					case _unicode_private_font_icon_b_button: state->character_color = 0xFFD16D6D; break;
					case _unicode_private_font_icon_x_button: state->character_color = 0xFF6D91D1; break;
					case _unicode_private_font_icon_y_button: state->character_color = 0xFFE3E05B; break;
					case _unicode_private_font_icon_black_button: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_white_button: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_left_trigger: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_right_trigger: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_dpad_up: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_dpad_down: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_dpad_left: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_dpad_right: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_start_button: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_back_button: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_left_thumb: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_right_thumb: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_left_stick: state->character_color = 0xFFFFFFFF; break;
					case _unicode_private_font_icon_right_stick: state->character_color = 0xFFFFFFFF; break;
					default: match_unreachable(THIS_FILE, 740); break;
					}
				}

				if (character_can_end_words(character) && character_can_begin_words(next_character))
				{
					result = _parsed_end_of_word;
				}
				else
				{
					result = _parsed_character;
				}
			}
			break;
		}
	}
	while (result == NONE);

	match_assert(THIS_FILE, 761, result!=NONE);

	state->previous_character.character = state->previous_result == _parsed_character ? state->character.character : 0;
	state->previous_result = state->result;
	state->character.character = character;
	state->result = result;

	return result;
}

static void draw_unicode_string_partial(draw_character_proc draw_character, point2d *cursor, rectangle2d const *bounds, rectangle2d const *clip, unsigned long color, unsigned long shadow_color, wchar_t const *string, short string_index, short string_length, real scale)
{
	short clip_left = SHORT_MIN;
	short clip_top = SHORT_MIN;
	short clip_right = SHORT_MAX;
	short clip_bottom = SHORT_MAX;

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
		parse_string_state parse_state;

		if (parse_string_new(&parse_state, string, font_drawing_globals.current_font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
			&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
		{
			parse_state.string_index = string_index;

			while (parse_state.string_index < string_length)
			{
				font_character *character;

				parse_string(&parse_state);

				if (parse_state.character.character == _unicode_end_of_string)
				{
					match_assert(THIS_FILE, 823, parse_state.string_index==string_length);
					break;
				}

				character = font_character_load(parse_state.font_header, parse_state.character);
				if (character)
				{
					short source_dx = 0;
					short source_dy = 0;
					short width = character->bitmap_width;
					short height = character->bitmap_height;
					short kerning_offset = (short)real_to_long_chop(font_get_kerning_pair_offset(parse_state.font_header, parse_state.previous_character.character, parse_state.character.character) * scale);
					short screen_x = kerning_offset + cursor->x;
					short screen_y = cursor->y - real_to_long_chop(character->bitmap_origin_y * scale);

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

					if (width > 0 && height > 0)
					{
						unsigned long character_color = color;

						if (parse_state.character_color)
						{
							real_argb_color real_color;
							real_argb_color real_character_color;

							pixel32_to_real_argb_color(character_color, &real_color);
							pixel32_to_real_argb_color(parse_state.character_color, &real_character_color);
							real_color.alpha *= real_character_color.alpha;
							real_color.red *= real_character_color.red;
							real_color.green *= real_character_color.green;
							real_color.blue *= real_character_color.blue;
							character_color = real_argb_color_to_pixel32(&real_color);
						}

						draw_character(&parse_state, parse_state.font_header, character, character_color, shadow_color, screen_x, screen_y, source_dx, source_dy, width, height, scale);
					}

					cursor->x += real_to_long_chop(character->character_width * scale);
				}
			}
		}
	}
}

static bool parse_string_state_recache_font_header(parse_string_state *parse_state)
{
	font_id styled_font = font_get_style(parse_state->font, parse_state->style);
	font_header *font_header = font_get_header(styled_font);

	parse_state->font_header = font_header;

	return parse_state->font_header != NULL;
}

/* The codes for formats, a '|' and a letter, become single characters. */
void string_to_unicode_string(char const *string, wchar_t *buffer, long buffer_size)
{
	long characters_remaining = buffer_size;
	long count;
	char const *src;

	match_assert(THIS_FILE, 933, buffer_size > 0);

	for (src = string, count = 0; *src; src++)
	{
		byte c = *src;
		utf32 character = { 0 };

		if (c == '|')
		{
			if (src[1])
			{
				struct
				{
					byte code;
					unsigned long character;
				} format_codes[] =
				{
					{ 'l', _unicode_private_use_justification_left },
					{ 'r', _unicode_private_use_justification_right },
					{ 'c', _unicode_private_use_justification_center },
					{ 'n', _unicode_end_of_line },
					{ 't', _unicode_end_of_column },
					{ 0, 0 }
				};

				src++;
				c = *src;

				for (long index = 0; format_codes[index].code; index++)
				{
					if (c == format_codes[index].code)
					{
						character.character = format_codes[index].character;
						break;
					}
				}
			}
		}
		else if (c <= 127)
		{
			character.character = c;
		}
		else
		{
			character.character = _unicode_character_not_found;
		}

		if (character.character)
		{
			long characters_written = utf32_to_utf16(character, &buffer[count], characters_remaining);

			characters_remaining -= characters_written;
			count += characters_written;
		}
	}

	buffer[MIN(count, buffer_size - 1)] = 0;
}

void draw_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, char const *string)
{
	wchar_t unicode_string[MAXIMUM_DRAW_STRING_LENGTH];

	string_to_unicode_string(string, unicode_string, NUMBEROF(unicode_string));
	draw_unicode_string(draw_character, bounds, cursor_reference, clip, height_adjust, 1.0f, unicode_string);
}

static bool character_can_end_words(wchar_t character)
{
	return uisspace(character) || uispunct(character);
}

static bool character_can_begin_words(wchar_t character)
{
	return !uisspace(character) && !uispunct(character);
}
