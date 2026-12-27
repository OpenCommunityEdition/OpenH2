#ifndef __USER_INTERFACE_TEXT_H__
#define __USER_INTERFACE_TEXT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

enum e_user_interface_text_flags
{
	_user_interface_text_pulse_bit = 0,
	_user_interface_text_render_uppercase_bit,
	_user_interface_text_no_shadow_bit
};

/* ---------- classes */

/* The string belongs to somebody else. */
class c_user_interface_text
{
public:
	c_user_interface_text();
	virtual ~c_user_interface_text();

	void initialize(wchar_t *initial_string, short unused_buffer_size, font_id font, real_rgb_color *color, short flags, short style, short justification, char controller_index);
	void set_string(wchar_t const *new_string);
	void render(rectangle2d const *text_rect, rectangle2d const *clip_rect, real depth, real alpha, rectangle2d const *window_bounds);
	real get_percent_of_text_being_rendered();
	static wchar_t *parse_string(wchar_t *string);

	void begin_rendering_incrementally()
	{
		m_rendered_length = 0;
	}

	void set_font(font_id font)
	{
		m_font = font;
	}

	void set_color(real_rgb_color *color)
	{
		m_color = *color;
	}

	void set_scale(real scale)
	{
		m_scale = scale;
	}

protected:
	wchar_t const *m_string;
	font_id m_font;
	real_rgb_color m_color;
	short m_flags;
	short m_format_flags;
	short m_style;
	short m_justification;
	real m_scale;
	char m_controller_index;
	short m_rendered_length;
	short m_actual_length;
	unsigned long m_last_rendered_time;
};

/* ---------- prototypes */

void debug_frame_text_bounds(bool enable);

#endif // __USER_INTERFACE_TEXT_H__
