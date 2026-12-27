/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "interface/user_interface.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_text.cpp"

enum
{
	k_maximum_user_interface_text_rendered_length = 1024,
	k_default_incremental_character_delay_milliseconds = 50,
	k_default_incremental_cursor_character = 0x00db,
	k_number_of_button_strings = 18,

	/* the first of the pictures of buttons in the fonts */
	k_first_button_character = 0xe008
};

/* ---------- globals */

static bool g_debug_frame_text_bounds;

/* ---------- public code */

c_user_interface_text::c_user_interface_text(void) :
	m_string(NULL),
	m_font(_terminal_font),
	m_flags(0),
	m_format_flags(1),
	m_style(0),
	m_justification(2),
	m_scale(1.0f),
	m_controller_index(k_no_controller),
	m_rendered_length(NONE),
	m_actual_length(0),
	m_last_rendered_time(0)
{
	m_color.blue = 1.0f;
	m_color.green = 1.0f;
	m_color.red = 1.0f;
}

c_user_interface_text::~c_user_interface_text(void)
{
}

void c_user_interface_text::initialize(wchar_t *initial_string, short unused_buffer_size, font_id font, real_rgb_color *color, short flags, short style, short justification, char controller_index)
{
	match_assert(THIS_FILE, 65, initial_string != NULL);
	set_string(initial_string);
	m_font = font;
	m_color = *color;
	m_flags = flags;
	m_style = style;
	m_justification = justification;
	m_controller_index = controller_index;
}

void c_user_interface_text::render(rectangle2d const *text_rect, rectangle2d const *clip_rect, real depth, real alpha, rectangle2d const *window_bounds)
{
	if (m_string && m_string[0])
	{
		s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_try_and_get();
		wchar_t cursor = ui_globals ? ui_globals->incremental_text_block_character : k_default_incremental_cursor_character;
		wchar_t rendered_text[k_maximum_user_interface_text_rendered_length];
		wchar_t *parsed_text;
		real_argb_color text_color;
		real_argb_color argb_color;
		real_point3d p1;
		real_point3d bottom_right;
		rectangle2d screen_text_rect;
		rectangle2d bounds;
		real scale;

		ustrnzcpy(rendered_text, m_string, k_maximum_user_interface_text_rendered_length);

		if (m_rendered_length >= 0)
		{
			unsigned long current_time = user_interface_milliseconds();

			match_assert(THIS_FILE, 101, m_rendered_length<m_actual_length);
			m_rendered_length = CEILING(m_rendered_length, k_maximum_user_interface_text_rendered_length - 1);
			rendered_text[m_rendered_length] = cursor;
			rendered_text[m_rendered_length + 1] = 0;

			if (m_last_rendered_time == 0)
			{
				m_last_rendered_time = current_time;
			}
			else
			{
				unsigned long delay = ui_globals ? ui_globals->incremental_text_update_period_milliseconds : k_default_incremental_character_delay_milliseconds;

				if (current_time - m_last_rendered_time >= delay)
				{
					m_last_rendered_time = current_time;
					m_rendered_length++;
					if (m_rendered_length == m_actual_length)
					{
						m_rendered_length = NONE;
					}
				}
			}
		}

		parsed_text = parse_string(rendered_text);

		if (TEST_BIT(m_flags, _user_interface_text_pulse_bit))
		{
			real k_pulse_frequency = 3.0f;
			real k_seconds_per_millisecond = 0.001f;
			real pulse_alpha = (cosine((real)user_interface_milliseconds() * k_seconds_per_millisecond * k_pulse_frequency) + 1.0f) * 0.5f;

			alpha *= pulse_alpha;
		}

		draw_string_set_font(m_font);
		draw_string_set_format(m_style, m_justification, m_format_flags);

		text_color.alpha = alpha;
		text_color.rgb = m_color;
		argb_color.alpha = alpha;
		argb_color.red = argb_color.green = argb_color.blue = 0.0f;
		draw_string_set_color(&text_color);
		draw_string_set_shadow_color(&argb_color);

		p1.x = (real)text_rect->x0;
		p1.y = (real)text_rect->y0;
		p1.z = depth;
		bottom_right.x = (real)text_rect->x1;
		bottom_right.y = (real)text_rect->y1;
		bottom_right.z = depth;
		user_interface_transform_real_point3d(&p1, window_bounds);
		user_interface_transform_real_point3d(&bottom_right, window_bounds);
		screen_text_rect.x0 = (short)p1.x;
		screen_text_rect.y0 = (short)p1.y;
		screen_text_rect.x1 = (short)bottom_right.x;
		screen_text_rect.y1 = (short)bottom_right.y;

		if (clip_rect)
		{
			p1.x = (real)clip_rect->x0;
			p1.y = (real)clip_rect->y0;
			p1.z = depth;
			bottom_right.x = (real)clip_rect->x1;
			bottom_right.y = (real)clip_rect->y1;
			bottom_right.z = depth;
			user_interface_transform_real_point3d(&p1, window_bounds);
			user_interface_transform_real_point3d(&bottom_right, window_bounds);
			bounds.x0 = (short)p1.x;
			bounds.y0 = (short)p1.y;
			bounds.x1 = (short)bottom_right.x;
			bounds.y1 = (short)bottom_right.y;
		}
		else
		{
			bounds = screen_text_rect;
		}

		match_assert(THIS_FILE, 176, (text_rect->x1-text_rect->x0)!=0);
		scale = (bottom_right.x - p1.x) * m_scale / (real)(text_rect->x1 - text_rect->x0);
		rasterizer_draw_unicode_string_scaled(&screen_text_rect, &bounds, NULL, 0, parsed_text, scale, NULL, NULL);

		if (g_debug_frame_text_bounds)
		{
			real_argb_color frame_color;

			frame_color.alpha = alpha;
			frame_color.red = 1.0f;
			frame_color.green = 1.0f;
			frame_color.blue = 1.0f;
			frame_rectangle2d(text_rect, depth, &frame_color, window_bounds);
		}
	}
}

void c_user_interface_text::set_string(wchar_t const *new_string)
{
	m_string = new_string;
	if (m_string && m_string[0])
	{
		m_actual_length = (short)ustrlen(m_string);
	}
	else
	{
		m_actual_length = 0;
	}
}

real c_user_interface_text::get_percent_of_text_being_rendered()
{
	real percent;

	if (m_rendered_length >= 0)
	{
		match_assert(THIS_FILE, 223, m_rendered_length<m_actual_length);
		percent = (real)m_rendered_length / (real)m_actual_length;
	}
	else
	{
		percent = 1.0f;
	}

	return percent;
}

void debug_frame_text_bounds(bool enable)
{
	g_debug_frame_text_bounds = enable;
}

wchar_t *c_user_interface_text::parse_string(wchar_t *string)
{
	wchar_t const *button_names[k_number_of_button_strings] =
	{
		L"a-button",
		L"b-button",
		L"x-button",
		L"y-button",
		L"black-button",
		L"white-button",
		L"left-trigger",
		L"right-trigger",
		L"dpad-up",
		L"dpad-down",
		L"dpad-left",
		L"dpad-right",
		L"start-button",
		L"back-button",
		L"left-thumb",
		L"right-thumb",
		L"left-stick",
		L"right-stick"
	};
	short button_string_lengths[k_number_of_button_strings] = { 8, 8, 8, 8, 12, 12, 12, 13, 7, 9, 9, 10, 12, 11, 10, 11, 10, 11 };
	long length = ustrlen(string);
	wchar_t *cursor = string;
	wchar_t *token;

	while ((token = ustrchr(cursor, L'&')) != NULL)
	{
		for (short button_index = 0; button_index < k_number_of_button_strings; button_index++)
		{
			short button_string_length = button_string_lengths[button_index];

			if (ustrncmp(token + 1, button_names[button_index], button_string_length) == 0)
			{
				long characters_before = token - string;
				long characters_after = length - characters_before - button_string_length;

				*token = (wchar_t)(button_index + k_first_button_character);
				csmemmove(token + 1, token + button_string_length + 1, characters_after * sizeof(wchar_t));
				length -= button_string_length;
				break;
			}
		}

		cursor = token + 1;
	}

	return string;
}
