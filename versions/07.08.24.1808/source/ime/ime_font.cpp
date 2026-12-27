/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "ime/ime_font.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\ime\\ime_font.cpp"

/* the height of the coordinates of the user interface */
#define INTERFACE_HEIGHT 1200.0f

/* ---------- code */

void ime_font::SetHeight(unsigned int height)
{
	m_height = height;
}

void ime_font::SetColor(unsigned long color)
{
	m_color = color;
}

void ime_font::SetPosition(int x, int y)
{
	m_x = x;
	m_y = y;
}

void ime_font::GetTextExtent(wchar_t const *string, unsigned long *width, unsigned long *height)
{
	rectangle2d text_rect;

	text_rect.x0 = 0;
	text_rect.y0 = m_window_bounds.y1;
	text_rect.x1 = m_window_bounds.x1;
	text_rect.y1 = 0;

	rectangle2d text_bounds = { 0, 0, 0, 0 };
	rectangle2d caret_bounds = { 0, 0, 0, 0 };

	user_interface_text_compute_bounds(
		string,
		m_font,
		m_style,
		m_justification,
		0,
		m_scale,
		&text_rect,
		0.0f,
		&m_window_bounds,
		(short)wcslen(string),
		&caret_bounds,
		&text_bounds);

	match_assert(THIS_FILE, 37, text_bounds.x1 >= text_bounds.x0);

	if (text_bounds.x1 >= text_bounds.x0)
	{
		*width = text_bounds.x1 - text_bounds.x0;
	}
	else
	{
		*width = 0;
	}

	match_assert(THIS_FILE, 47, text_bounds.y1 >= text_bounds.y0);

	if (text_bounds.y1 >= text_bounds.y0)
	{
		*height = text_bounds.y1 - text_bounds.y0;
	}
	else
	{
		*height = 0;
	}
}

void ime_font::set_font(e_font_id font)
{
	m_font = font;
}

void ime_font::set_format(e_text_style style, e_text_justification justification, unsigned long flags)
{
	m_style = style;
	m_justification = justification;
	m_flags = flags;
}

void ime_font::set_window_bounds(rectangle2d const *window_bounds)
{
	m_window_bounds = *window_bounds;
}

void ime_font::set_depth(real depth)
{
	m_depth = depth;
}

void ime_font::set_scale(real scale)
{
	m_scale = scale;
}

void ime_font::DrawTextW(wchar_t const *string)
{
	real_argb_color color;
	real_argb_color shadow_color;
	real_point3d top_left;
	real_point3d bottom_right;
	rectangle2d bounds;
	rectangle2d clip_bounds;

	draw_string_set_font(m_font);
	draw_string_set_format(m_style, m_justification, m_flags);

	color.alpha = ((m_color >> 24) & 0xff) / 256.0f;
	color.red = ((m_color >> 16) & 0xff) / 256.0f;
	color.green = ((m_color >> 8) & 0xff) / 256.0f;
	color.blue = (m_color & 0xff) / 256.0f;
	shadow_color.alpha = TEST_BIT(m_flags, _user_interface_text_no_shadow_bit) ? 0.0f : color.alpha;
	shadow_color.red = shadow_color.green = shadow_color.blue = 0.0f;
	draw_string_set_color(&color);
	draw_string_set_shadow_color(&shadow_color);

	real aspect_ratio = (real)rasterizer_globals.display_width / (real)rasterizer_globals.display_height;

	top_left.x = m_x / (real)m_window_bounds.x1 * (aspect_ratio * INTERFACE_HEIGHT) - aspect_ratio * INTERFACE_HEIGHT * 0.5f;
	top_left.y = -(m_y / (real)m_window_bounds.y1 * INTERFACE_HEIGHT - INTERFACE_HEIGHT * 0.5f);
	top_left.z = m_depth;

	long width = m_window_bounds.x1;

	bottom_right.x = top_left.x + width;
	bottom_right.y = top_left.y - width;
	bottom_right.z = m_depth;
	user_interface_transform_real_point3d(&top_left, &m_window_bounds);
	user_interface_transform_real_point3d(&bottom_right, &m_window_bounds);

	bounds.x0 = (short)top_left.x;
	bounds.y0 = (short)top_left.y;
	bounds.x1 = (short)bottom_right.x;
	bounds.y1 = (short)(bottom_right.y + (bottom_right.y - top_left.y) / rasterizer_globals.aspect_scale - (bottom_right.y - top_left.y));
	clip_bounds = bounds;
	draw_string_set_tab_stops(NULL, 0);

	real scale = (bottom_right.x - top_left.x) * m_scale / width;

	if (precache_wchar_string(string))
	{
		rasterizer_draw_wchar_string_scaled(&bounds, &clip_bounds, NULL, 0, string, scale, NULL, NULL);
	}
}
