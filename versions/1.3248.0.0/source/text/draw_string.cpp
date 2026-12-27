#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#undef memset
#undef memcpy
extern "C" void *memset(void *, int, size_t);
extern "C" void *memcpy(void *, void const *, size_t);
#define csmemset memset
#define csmemcpy memcpy
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#ifndef TAG_BUILD
#include "interface/user_interface.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"
#include "render/render_cameras.h"
#include "text/text_group.h"
#endif
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "text/font_group.h"
#include "text/host_font.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\draw_string.cpp"

/* a variable in the game, a literal in the tools; the name is ours */
#ifdef TAG_BUILD
#define EMPTY_STRING L""
#else
static wchar_t const k_empty_draw_string[] = L"";
#define EMPTY_STRING k_empty_draw_string
#endif

enum
{
	k_maximum_draw_string_buffer_size = 2048,
	k_maximum_ellipses_text_length = 4,

	k_low_resolution_screen_width = 800,
	k_low_resolution_screen_height = 600
};

enum e_parse_string_state
{
	_parsed_none = NONE,
	_parsed_end_of_string = 0,
	_parsed_end_of_line,
	_parsed_end_of_column,
	_parsed_justification_change,
	_parsed_character,
	/* the text on the icon of a keyboard key (these four names are ours) */
	_parsed_key_text_measuring,
	_parsed_key_text_drawing,
	_parsed_key_text_done,
	_parsed_key_text_none,

	k_parse_string_states_count
};

/* ---------- macros */

#define REAL_ARGB_TO_PIXEL32(alpha, red, green, blue) \
	(((unsigned long)(255.0f * alpha) << 24) | \
	((unsigned long)(255.0f * red) << 16) | \
	((unsigned long)(255.0f * green) << 8) | \
	(unsigned long)(255.0f * blue))

static real const k_truncated_space = 32.0f;

/* ---------- types */

struct s_parse_string_state
{
	e_font_id font;
	s_font_header const *font_header;
	utf32 const *string;
	short string_index;
	short truncated_string_index;
	short style;
	short justification;
	utf32 character;
	utf32 previous_character;
	bool can_line_break_before_current_character;
	bool wrap_horizontally;
	e_parse_string_state result;
	e_parse_string_state previous_result;

	/* the text on the icon of a keyboard key is measured first, then drawn in the middle of the icon */
	e_parse_string_state key_text_state;
	real key_text_width;
	real key_icon_width;
	long key_text_string_index;
	real key_icon_end_x;

	unsigned long color;
	unsigned long shadow_color;
};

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
	short maximum_y;
};

/* ---------- prototypes */

/* of rasterizer_settings.cpp */
long rasterizer_settings_get_screen_width(void);
long rasterizer_settings_get_screen_height(void);

long font_get_size(e_font_id font)
{
	long font_size_lookup[] = { 9, 24, 22, 48, 26, 18, 26, 26, 14, 26, 26, 18 };
	match_assert(THIS_FILE, 181, NUMBEROF(font_size_lookup) >= font);
	return font_size_lookup[font];
}

void color_reduce_overbright(real_argb_color *color);
void text_bounds_draw_character(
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
e_font_id font_get_style(e_font_id font, short style);
bool parse_string_new(
	s_parse_string_state *parse_state,
	utf32 const *string,
	unsigned long flags,
	e_font_id font,
	short style,
	short justification,
	real_argb_color const *color,
	bool const *has_shadow_color,
	real_argb_color const *shadow_color);
e_parse_string_state parse_string(s_parse_string_state *parse_state);
bool parse_string_state_recache_font_header(s_parse_string_state *parse_state);

/* ---------- globals */

static s_text_bounds_globals text_bounds_globals;
s_font_drawing_globals font_drawing_globals;

/* ---------- code */

/* Every font stands for itself: the table is there, but nothing is in it. */
e_font_id font_get_low_resolution_font(e_font_id normal_font)
{
	struct
	{
		e_font_id normal_font;
		e_font_id low_resolution_font;
	} font_table_lookup[] =
	{
		{ _terminal_font, _terminal_font },
		{ _body_text_font, _body_text_font },
		{ _title_font, _title_font },
		{ _super_large_font, _super_large_font },
		{ _large_body_text_font, _large_body_text_font },
		{ _split_screen_hud_message_font, _split_screen_hud_message_font },
		{ _full_screen_hud_message_font, _full_screen_hud_message_font },
		{ _english_body_text_font, _english_body_text_font },
		{ _hud_number_font, _hud_number_font },
		{ _subtitle_font, _subtitle_font },
		{ _main_menu_font, _main_menu_font },
		{ _text_chat_font, _text_chat_font }
	};

	match_assert(THIS_FILE, 154, NUMBEROF(font_table_lookup) >= normal_font);

	return font_table_lookup[normal_font].low_resolution_font;
}

static bool use_host_fonts()
{
	s_text_game_engine *engine = static_cast<s_text_game_engine *>(shell_get_game_engine());
	bool enabled = false;
	return engine && engine->get_setting(6, &enabled, 0) && enabled;
}

char const *font_get_name(e_font_id font)
{
	switch (font)
	{
	case _terminal_font:
		return "FixedSys";
	case _title_font:
	case _super_large_font:
	case _main_menu_font:
		return "HandelGothic";
	case _hud_number_font:
		return "MSLCD";
	default:
		return "ConduitMed";
	}
}

bool font_get_host_character(wchar_t character, s_host_font_character *metrics, real scale)
{
	if (use_host_fonts())
	{
		s_text_game_engine *engine = static_cast<s_text_game_engine *>(shell_get_game_engine());
		e_font_id font = font_drawing_globals.current_font;
		return engine->get_font_character(character, metrics, font_get_size(font), scale, font_get_name(font));
	}

	return false;
}

void draw_string_initialize_for_new_map(void)
{
	draw_string_reset_state();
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
	s_font_header const *font_header = font_get_header(font_get_style(font_drawing_globals.current_font, font_drawing_globals.current_style));

	text_bounds_globals.bounds.x0 = text_bounds_globals.bounds.y0 = SHORT_MAX;
	text_bounds_globals.bounds.x1 = text_bounds_globals.bounds.y1 = SHORT_MIN;
	text_bounds_globals.maximum_y = SHORT_MIN;
	if (font_header)
	{
		if (use_host_fonts())
		{
			text_bounds_globals.ascending_height = font_drawing_globals.ascending_height;
			text_bounds_globals.descending_height = font_drawing_globals.descending_height;
		}
		else
		{
			text_bounds_globals.ascending_height = font_header->ascending_height;
			text_bounds_globals.descending_height = font_header->descending_height;
		}
	}

	point2d cursor;
	draw_utf32_string(text_bounds_draw_character, bounds, &cursor, NULL, 0, scale, string);

	cursor_bounds->x0 = cursor.x;
	cursor_bounds->x1 = cursor.x + 1;
	cursor_bounds->y0 = cursor.y - text_bounds_globals.ascending_height;
	cursor_bounds->y1 = cursor.y + text_bounds_globals.descending_height;
	*text_bounds = text_bounds_globals.bounds;
}

void draw_string_set_tab_stops(short const *tab_stops, short count)
{
	match_assert(THIS_FILE, 395, count>=0 && count<k_maximum_number_of_tab_stops);

	font_drawing_globals.tab_stop_count = MIN(count, k_maximum_number_of_tab_stops);
	if (font_drawing_globals.tab_stop_count > 0)
	{
		csmemcpy(font_drawing_globals.tab_stops, tab_stops, font_drawing_globals.tab_stop_count * sizeof(short));
	}
}

void draw_string_set_indents(short initial_indent, short paragraph_indent)
{
	match_assert(THIS_FILE, 411, initial_indent>=0);
	match_assert(THIS_FILE, 412, paragraph_indent>=0);

	font_drawing_globals.initial_indent = initial_indent;
	font_drawing_globals.paragraph_indent = paragraph_indent;
}

void draw_string_set_color_allow_overbright(real_argb_color const *color)
{
	bool valid_color;

	match_assert(THIS_FILE, 423, color);

	valid_color = color->alpha >= 0.0f && color->alpha <= 1.0f
		&& color->red >= 0.0f && color->red <= 1.0f
		&& color->green >= 0.0f && color->green <= 1.0f
		&& color->blue >= 0.0f && color->blue <= 1.0f;
	font_drawing_globals.current_color = *color;

	if (!valid_color)
	{
		match_vwarn(THIS_FILE, 431, valid_color, "draw_string_set_color was given an out of range color");

		font_drawing_globals.current_color.alpha = PIN(font_drawing_globals.current_color.alpha, 0.0f, 1.0f);
		font_drawing_globals.current_color.red = PIN(font_drawing_globals.current_color.red, 0.0f, 1.0f);
		font_drawing_globals.current_color.green = PIN(font_drawing_globals.current_color.green, 0.0f, 1.0f);
		font_drawing_globals.current_color.blue = PIN(font_drawing_globals.current_color.blue, 0.0f, 1.0f);
	}
}

void color_reduce_overbright(real_argb_color *color)
{
	real intensity_threshold = 0.68f;
	bool is_overbright = true;

	is_overbright &= color->red > intensity_threshold;
	is_overbright &= color->green > intensity_threshold;
	is_overbright &= color->blue > intensity_threshold;

	if (is_overbright)
	{
		real white = MIN(color->red, MIN(color->green, color->blue));
		real adjustment;

		white = PIN(white, intensity_threshold, 1.0f);
		adjustment = intensity_threshold / white;
		color->red *= adjustment;
		color->green *= adjustment;
		color->blue *= adjustment;
	}
}

void draw_string_set_color(real_argb_color const *in_color)
{
	real_argb_color color = *in_color;

	color_reduce_overbright(&color);
	draw_string_set_color_allow_overbright(&color);
}

void draw_string_set_shadow_color(real_argb_color const *shadow_color)
{
	if (shadow_color)
	{
		match_assert(THIS_FILE, 483, (shadow_color->alpha >= 0.f) && (shadow_color->alpha <= 1.f));
		match_assert(THIS_FILE, 484, (shadow_color->red >= 0.f) && (shadow_color->red <= 1.f));
		match_assert(THIS_FILE, 485, (shadow_color->green >= 0.f) && (shadow_color->green <= 1.f));
		match_assert(THIS_FILE, 486, (shadow_color->blue >= 0.f) && (shadow_color->blue <= 1.f));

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
	match_assert(THIS_FILE, 512, color);

	*color = font_drawing_globals.current_color;
}

bool draw_string_get_shadow_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 519, color);

	*color = font_drawing_globals.current_shadow_color;

	return font_drawing_globals.has_shadow_color;
}

void draw_string_set_font(e_font_id font)
{
	font_get_header(font);
	font_drawing_globals.current_font = font;

	if (use_host_fonts())
	{
		static_cast<s_text_game_engine *>(shell_get_game_engine())->get_font_metrics(font_get_size(font), 1.0f, font_get_name(font),
			&font_drawing_globals.ascending_height, &font_drawing_globals.descending_height);
	}
}

void draw_string_set_format(e_text_style style, e_text_justification justification, unsigned long flags, bool truncate_text)
{
	match_assert(THIS_FILE, 574, VALID_BITS(flags, k_text_flags_count));
	match_assert(THIS_FILE, 575, style==_text_style_plain || (style>=0 && style<k_text_style_count));
	match_assert(THIS_FILE, 576, justification>=0 && justification<k_text_justifications_count);

	font_drawing_globals.current_style = style;
	font_drawing_globals.current_justification = justification;
	font_drawing_globals.current_flags = flags;
	font_drawing_globals.truncate_text = truncate_text;
}

void draw_string_set_draw_mode(e_font_id font, e_text_style style, e_text_justification justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color, bool truncate_text)
{
	draw_string_set_font(font);
	draw_string_set_color(color);
	draw_string_set_shadow_color(shadow_color);
	draw_string_set_format(style, justification, flags, truncate_text);
}

bool precache_string_for_font(char const *string, e_font_id font)
{
	utf32 utf32_string[k_maximum_draw_string_buffer_size];
	bool result;

	ascii_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	result = precache_utf32_string_for_font(utf32_string, font);

	return result;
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

e_font_id font_get_style(e_font_id font, short style)
{
	match_assert(THIS_FILE, 1319, style==_text_style_plain || (style>=0 && style<k_text_style_count));

	/* there are no styled fonts */
	return style == _text_style_plain ? font : font;
}

bool parse_string_new(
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
	bool low_resolution = false;

	if (rasterizer_settings_get_screen_width() <= k_low_resolution_screen_width && rasterizer_settings_get_screen_height() <= k_low_resolution_screen_height)
	{
		low_resolution = true;
	}

	match_assert(THIS_FILE, 1351, style==_text_style_plain || (style>=0 && style<k_text_style_count));
	match_assert(THIS_FILE, 1352, justification>=0 && justification<k_text_justifications_count);

	csmemset(parse_state, 0, sizeof(*parse_state));
	parse_state->font = low_resolution ? font_get_low_resolution_font(font) : font;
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
	parse_state->key_text_state = _parsed_key_text_none;
	parse_state->key_text_width = 0.0f;
	parse_state->key_icon_width = 0.0f;
	parse_state->key_text_string_index = 0;
	parse_state->key_icon_end_x = 0.0f;
	parse_state->truncated_string_index = 0;

	return parse_string_state_recache_font_header(parse_state);
}

e_parse_string_state parse_string(s_parse_string_state *parse_state)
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

	match_assert(THIS_FILE, 1085, result!=_parsed_none);

	switch (parse_state->previous_result)
	{
	case _parsed_character:
		parse_state->previous_character = parse_state->character;
		break;

	default:
		parse_state->previous_character.character = _unicode_end_of_string;
		break;
	}

	parse_state->previous_result = parse_state->string_index - 1 != 0 ? parse_state->result : result;
	parse_state->character = character;
	parse_state->result = result;

	return result;
}

bool parse_string_state_recache_font_header(s_parse_string_state *parse_state)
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

bool precache_wchar_string_for_font(wchar_t const *string, e_font_id font, real scale);

bool precache_utf32_string_for_font(utf32 const *string, e_font_id font, real scale)
{
	bool result = false;
	if (use_host_fonts())
	{
		s_parse_string_state parse_state;
		if (parse_string_new(&parse_state, string, font_drawing_globals.current_flags, font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
			&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
		{
			wchar_t text[k_maximum_draw_string_buffer_size];
			long length = 0;
			do
			{
				parse_string(&parse_state);
				if (parse_state.result == _parsed_character)
					text[length++] = (wchar_t)parse_state.character.character;
			}
			while (parse_state.result != _parsed_end_of_string);
			text[length] = 0;
			result = precache_wchar_string_for_font(text, font, scale);
		}
	}
	return result;
}

bool precache_wchar_string_for_font(wchar_t const *string, e_font_id font)
{
	if (use_host_fonts())
		return precache_wchar_string_for_font(string, font, 1.0f);

	utf32 utf32_string[k_maximum_draw_string_buffer_size];
	bool result;

	wchar_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	result = precache_utf32_string_for_font(utf32_string, font);

	return result;
}

bool precache_utf32_string_for_font(utf32 const *string, e_font_id font)
{
	if (use_host_fonts())
		return precache_utf32_string_for_font(string, font, 1.0f);

	s_parse_string_state parse_state;
	bool string_ready = true;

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

void text_bounds_draw_character(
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

	s_host_font_character metrics;
	if (font_get_host_character((wchar_t)parse_state->character.character, &metrics, font_drawing_globals.scale))
	{
		screen_y -= (font_drawing_globals.ascending_height - metrics.bitmap_origin_y) * font_drawing_globals.scale;
		if (y1 > text_bounds_globals.maximum_y)
		{
			text_bounds_globals.maximum_y = (short)y1;
		}
		y1 = screen_y + (font_drawing_globals.descending_height + font_drawing_globals.ascending_height) * font_drawing_globals.scale + 1.0f;
	}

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
		if (use_host_fonts())
		{
			text_bounds_globals.ascending_height = font_drawing_globals.ascending_height;
			text_bounds_globals.descending_height = font_drawing_globals.descending_height;
		}
		else
		{
			text_bounds_globals.ascending_height = font_header->ascending_height;
			text_bounds_globals.descending_height = font_header->descending_height;
		}
	}
}

short draw_string_get_maximum_y(short y)
{
	return use_host_fonts() ? text_bounds_globals.maximum_y : y;
}

bool precache_string_for_font(char const *string, e_font_id font, real scale)
{
	bool result = false;
	if (use_host_fonts())
	{
		wchar_t text[k_maximum_draw_string_buffer_size];
		ascii_string_to_wchar_string(string, text, NUMBEROF(text));
		result = precache_wchar_string_for_font(text, font, scale);
	}
	return result;
}

s_line_results build_one_line_of_text_to_draw(real_point2d const *cursor, real_rectangle2d const *local_bounds, real scale, long justification, s_parse_string_state *parse_state)
{
	s_line_results results;
	e_parse_string_state last_parse_state_result = _parsed_none;
	long line_length = 0;
	real line_width = 0.0f;
	real truncated_line_width;
	long word_wrap_length = 0;
	real word_wrap_width;

	parse_state->truncated_string_index = NONE;
	font_drawing_globals.scale = scale;

	long characters_in_span = 0;
	bool done = false;
	real truncated_space = scale * k_truncated_space;

	while (!done)
	{
		bool wrap = false;

		parse_string(parse_state);
		if (parse_state->result == _parsed_character)
		{
			s_font_character const *character;
			s_font_character host_character;
			s_host_font_character metrics;
			scale = font_drawing_globals.scale;
			if (font_get_host_character((wchar_t)parse_state->character.character, &metrics, scale))
			{
				host_character.character_width = metrics.character_width - metrics.bitmap_origin_x;
				host_character.bitmap_width = metrics.bitmap_width;
				host_character.bitmap_height = metrics.bitmap_height;
				host_character.initial_offset = metrics.bitmap_origin_x;
				host_character.bitmap_origin_y = metrics.bitmap_origin_y;
				if (!is_private_use_character((wchar_t)parse_state->character.character))
					scale = 1.0f;
				character = &host_character;
			}
			else
			{
				character = font_cache_character_load(parse_state->font, parse_state->character);
			}

			if (character)
			{
				real kerning_offset;
				if (use_host_fonts())
				{
					s_text_game_engine *engine = static_cast<s_text_game_engine *>(shell_get_game_engine());
					kerning_offset = engine->get_kerning_pair_offset((wchar_t)parse_state->previous_character.character, (wchar_t)parse_state->character.character, font_get_size(parse_state->font), 1.0f, font_get_name(parse_state->font)) * scale;
				}
				else
				{
					kerning_offset = font_get_kerning_pair_offset(parse_state->font_header, parse_state->previous_character.character, parse_state->character.character) * scale;
				}
				real initial_offset = character->initial_offset * scale;
				real character_width = character->character_width * scale;
				real character_bitmap_width = character->character_width * scale;

				if (parse_state->can_line_break_before_current_character)
				{
					word_wrap_length = line_length;
					word_wrap_width = line_width;
				}

				if (cursor->x + line_width + kerning_offset + initial_offset + character_bitmap_width < local_bounds->x1 || characters_in_span == 0 || justification == _text_justification_custom_text_entry)
				{
					if (font_drawing_globals.truncate_text && parse_state->truncated_string_index == NONE &&
						cursor->x + line_width + kerning_offset + initial_offset + character_bitmap_width > local_bounds->x1 - truncated_space)
					{
						parse_state->truncated_string_index = parse_state->string_index - 1;
						truncated_line_width = line_width + kerning_offset + initial_offset + character_width;
					}
					else
					{
						line_width += kerning_offset + initial_offset + character_width;
						characters_in_span++;
					}
				}
				else if (font_drawing_globals.truncate_text)
				{
					done = true;
					wrap = true;
					line_length = parse_state->truncated_string_index;
					parse_state->result = _parsed_end_of_string;
					line_width = truncated_line_width;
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

				/* the text on the icon of a key takes no space of its own */
				if (!done && utf32_is_key_icon(parse_state->character))
				{
					parse_string(parse_state);
					while (!done && !utf32_is_key_icon(parse_state->character))
					{
						if (parse_state->result == _parsed_end_of_string)
						{
							done = true;
							continue;
						}

						parse_string(parse_state);
					}
					line_length = parse_state->string_index;
					continue;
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

	if (use_host_fonts() && font_drawing_globals.current_font == _subtitle_font)
		results.width /= scale;
	return results;
}

void draw_utf32_string_partial(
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

struct render_parameters
{
	render_camera camera;
};

extern render_parameters render;

/* The text that ends a line that is too long. The name of the function is ours. */
static string_id const k_ellipses_string_id = (string_id)0x08000719;
void get_ellipses_text(wchar_t *out_ellipses_text)
{
	c_static_wchar_string<512> ellipses;
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();

	if (shared_globals)
	{
		string_list_get_normal_string(shared_globals->global_text_strings.index, k_ellipses_string_id, &ellipses);
	}

	wcscpy_s(out_ellipses_text, k_maximum_ellipses_text_length, ellipses.get_string());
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
	short tab_stop_index = 0;
	short line_count = 0;
	short tab_stop_line_count = 0;
	short maximum_tab_stop_line_count = 0;
	s_parse_string_state parse_state;
	real_point2d cursor;

	match_assert(THIS_FILE, 1081, bounds);
	match_assert(THIS_FILE, 1082, string);

	cursor.x = bounds->x0;
	cursor.y = bounds->y0;

	if (parse_string_new(&parse_state, string, font_drawing_globals.current_flags, font_drawing_globals.current_font, font_drawing_globals.current_style, font_drawing_globals.current_justification,
		&font_drawing_globals.current_color, &font_drawing_globals.has_shadow_color, &font_drawing_globals.current_shadow_color))
	{
		if (use_host_fonts() && !precache_utf32_string_for_font(string, font_drawing_globals.current_font, scale))
			return;

		real screen_scale = (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 640.0f;

		do
		{
			long justification = parse_state.justification;
			long start_index = parse_state.string_index;
			real_rectangle2d local_bounds;
			s_line_results line_results;

			local_bounds.x0 = bounds->x0;
			local_bounds.x1 = bounds->x1;
			local_bounds.y0 = bounds->y0;
			local_bounds.y1 = bounds->y1;

			if (font_drawing_globals.tab_stop_count > 0)
			{
				match_assert(THIS_FILE, 1126, tab_stop_index>=0 && tab_stop_index<=font_drawing_globals.tab_stop_count);

				if (tab_stop_index)
				{
					local_bounds.x0 = font_drawing_globals.tab_stops[tab_stop_index - 1] * screen_scale;
				}
				else if (line_count)
				{
					local_bounds.x0 += font_drawing_globals.paragraph_indent;
				}
				else
				{
					local_bounds.x0 += font_drawing_globals.initial_indent;
				}

				if (tab_stop_index < font_drawing_globals.tab_stop_count)
				{
					local_bounds.x1 = font_drawing_globals.tab_stops[tab_stop_index] * scale * screen_scale;
				}
			}
			else
			{
				if (line_count)
				{
					local_bounds.x0 += font_drawing_globals.paragraph_indent * scale;
				}
				else
				{
					local_bounds.x0 += font_drawing_globals.initial_indent * scale;
				}
			}

			cursor.x = local_bounds.x0 + (parse_state.font_header->leading_width * scale);
			if (use_host_fonts())
			{
				long ascending_height = font_drawing_globals.ascending_height;
				cursor.y = local_bounds.y0 + ((ascending_height + (line_count + tab_stop_line_count) *
					(ascending_height + font_drawing_globals.descending_height + height_adjust + parse_state.font_header->leading_height)) * scale);
			}
			else
			{
				cursor.y = local_bounds.y0 + ((parse_state.font_header->ascending_height + (line_count + tab_stop_line_count) *
					(parse_state.font_header->ascending_height + parse_state.font_header->descending_height + height_adjust + parse_state.font_header->leading_height)) * scale);
			}

			line_results = build_one_line_of_text_to_draw(&cursor, &local_bounds, scale, justification, &parse_state);

			switch (justification)
			{
			case _text_justification_left:
				break;

			case _text_justification_center:
				cursor.x = local_bounds.x0 + (local_bounds.x1 - local_bounds.x0 - line_results.width) * 0.5f;
				break;

			case _text_justification_right:
				cursor.x = local_bounds.x0 + (local_bounds.x1 - local_bounds.x0) - line_results.width - parse_state.font_header->leading_width;
				break;

			case _text_justification_custom_text_entry:
				{
					real right_justified_x = local_bounds.x0 + (local_bounds.x1 - local_bounds.x0) - line_results.width - parse_state.font_header->leading_width;

					if (right_justified_x < cursor.x)
					{
						cursor.x = right_justified_x;
					}
				}
				break;
			}

			if (cursor.y < local_bounds.y1)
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

#ifndef TAG_BUILD
				if (parse_state.truncated_string_index != NONE)
				{
					static utf32 truncated_string[k_maximum_draw_string_buffer_size];
					wchar_t ellipses_text[k_maximum_ellipses_text_length];

					csmemcpy(truncated_string, string, parse_state.truncated_string_index * sizeof(utf32));

					long ellipses_length = 0;
					wchar_t const *next_character = NULL;

					get_ellipses_text(ellipses_text);

					while (ellipses_text[ellipses_length] && ellipses_length < k_maximum_ellipses_text_length)
					{
						truncated_string[parse_state.truncated_string_index + ellipses_length] = wchar_string_to_utf32_character(&ellipses_text[ellipses_length], &next_character);
						ellipses_length++;
					}
					truncated_string[parse_state.truncated_string_index + ellipses_length] = wchar_string_to_utf32_character(EMPTY_STRING, &next_character);

					draw_utf32_string_partial(draw_character, &cursor, &local_bounds, clip_reference, parse_state.color, parse_state.shadow_color, truncated_string, (short)start_index, (short)(parse_state.truncated_string_index + ellipses_length + 1), scale);
				}
				else
#endif
				{
					draw_utf32_string_partial(draw_character, &cursor, &local_bounds, clip_reference, parse_state.color, parse_state.shadow_color, string, (short)start_index, (short)line_results.length, scale);
				}
			}
			parse_state.string_index = (short)line_results.length;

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
				match_halt(THIS_FILE, 1295);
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

bool character_has_no_color(utf32 character);
bool utf32_character_drawn(utf32 character);

void draw_utf32_string_partial(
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
	font_drawing_globals.scale = scale;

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
				s_font_character host_character;
				s_host_font_character metrics;
				scale = font_drawing_globals.scale;

				parse_string(&parse_state);

				if (parse_state.character.character == _unicode_end_of_string)
				{
					match_assert(THIS_FILE, 1617, parse_state.string_index==string_length);
					break;
				}

				char draw = false;
				if (parse_state.result == _parsed_character)
					draw = utf32_character_drawn(parse_state.character);

				if (draw)
				{
					if (font_get_host_character((wchar_t)parse_state.character.character, &metrics, font_drawing_globals.scale))
					{
						host_character.character_width = metrics.character_width - metrics.bitmap_origin_x;
						host_character.bitmap_width = metrics.bitmap_width;
						host_character.bitmap_height = metrics.bitmap_height;
						host_character.initial_offset = metrics.bitmap_origin_x;
						host_character.bitmap_origin_y = metrics.bitmap_origin_y;
						if (!is_private_use_character((wchar_t)parse_state.character.character))
							scale = 1.0f;
						character = &host_character;
					}
					else
					{
						character = font_cache_character_load(parse_state.font, parse_state.character);
					}
				}

				if (character)
				{
					real screen_x;
					real screen_y;
					real source_dx = 0.0f;
					real source_dy = 0.0f;
					real width = character->bitmap_width;
					real height = character->bitmap_height;
					real kerning_offset;
					if (use_host_fonts())
					{
						s_text_game_engine *engine = static_cast<s_text_game_engine *>(shell_get_game_engine());
						kerning_offset = engine->get_kerning_pair_offset((wchar_t)parse_state.previous_character.character, (wchar_t)parse_state.character.character, font_get_size(parse_state.font), font_drawing_globals.scale, font_get_name(parse_state.font)) * scale;
					}
					else
					{
						kerning_offset = font_get_kerning_pair_offset(parse_state.font_header, parse_state.previous_character.character, parse_state.character.character) * scale;
					}
					real initial_offset = character->initial_offset * scale;
					screen_x = initial_offset + kerning_offset + cursor->x;
					screen_y = cursor->y - character->bitmap_origin_y * scale;

					if (screen_x + width * scale > clip_right)
					{
						width = clip_right - screen_x;
					}
					if (screen_x < clip_left)
					{
						source_dx = clip_left - screen_x;
						screen_x = clip_left;
						width -= source_dx;
					}

					if (screen_y + height * scale > clip_bottom)
					{
						height = clip_bottom - screen_y;
					}
					if (screen_y < clip_top)
					{
						source_dy = clip_top - screen_y;
						screen_y = clip_top;
						height -= source_dy;
					}

					if (parse_state.key_text_state != _parsed_key_text_done && parse_state.key_text_state != _parsed_key_text_drawing && utf32_is_key_icon(parse_state.previous_character))
					{
						parse_state.key_text_state = _parsed_key_text_measuring;
						parse_state.key_text_string_index = parse_state.string_index - 1;
					}

					if (parse_state.key_text_state == _parsed_key_text_measuring && utf32_is_key_icon(parse_state.character))
					{
						parse_state.key_text_state = _parsed_key_text_drawing;
						parse_state.string_index = parse_state.key_text_string_index;
						cursor->x += (parse_state.key_icon_width - parse_state.key_text_width) / 2.0f;
						continue;
					}

					if (parse_state.key_text_state == _parsed_key_text_measuring)
					{
						parse_state.key_text_width += scale * width + initial_offset + kerning_offset;
						continue;
					}

					if (parse_state.key_text_state == _parsed_key_text_drawing && utf32_is_key_icon(parse_state.character))
					{
						parse_state.key_text_state = _parsed_key_text_done;
						cursor->x = parse_state.key_icon_end_x;
						parse_state.key_text_width = 0.0f;
						continue;
					}

					if (parse_state.key_text_state == _parsed_key_text_done)
					{
						parse_state.key_text_state = _parsed_key_text_none;
					}

					real glyph_scale = scale;
					if (width > 0.0f && height > 0.0f)
					{
						unsigned long text_color = color;

						if (character_has_no_color(parse_state.character))
						{
							text_color |= 0xFFFFFF;
						}

						if (parse_state.character.character >= k_first_unicode_private_use_character && parse_state.character.character <= k_last_unicode_private_sequence_character)
							glyph_scale *= 0.72f;

						draw_character(&parse_state, parse_state.font, parse_state.character, text_color, shadow_color, screen_x, screen_y, source_dx, source_dy, width, height, glyph_scale,
							font_drawing_globals.permutation_proc, font_drawing_globals.permutation_context);
					}

					if (!utf32_is_key_icon(parse_state.character))
					{
						cursor->x += character->character_width * glyph_scale + initial_offset + kerning_offset;
					}
					else
					{
						parse_state.key_icon_end_x = character->character_width * glyph_scale + cursor->x + initial_offset + kerning_offset;
						parse_state.key_icon_width = character->bitmap_width * glyph_scale;
					}
				}
			}
		}
	}
}

bool character_has_no_color(utf32 character)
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

bool utf32_character_drawn(utf32 character)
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

extern real new_hud_screen_scale;

real draw_string_get_hud_scale(real scale)
{
	return new_hud_screen_scale * scale;
}

real draw_string_get_scale(void)
{
	return font_drawing_globals.scale;
}
