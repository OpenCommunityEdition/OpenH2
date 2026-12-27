#ifndef __USER_INTERFACE_TEXT_H__
#define __USER_INTERFACE_TEXT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

enum e_user_interface_text_flags
{
	_user_interface_text_pulse_bit = 0,
	_user_interface_text_render_uppercase_bit,
	_user_interface_text_no_shadow_bit,
	_user_interface_text_unknown3_bit             /* set for the texts in the lists of games */
};

/* ---------- forward declarations */

struct gamepad_input_preferences;
struct s_input_button_mapping;

/* ---------- classes */

class c_user_interface_text
{
public:
	static int const k_ui_text_max_tab_stops = 8;

	c_user_interface_text();
	virtual ~c_user_interface_text();
	virtual void set_string(wchar_t const *new_string) = 0;
	virtual void append_string(wchar_t const *string) = 0;
	virtual wchar_t const *get_string() = 0;

	void initialize(
		wchar_t const *initial_string,
		short unused_buffer_size,
		e_font_id font,
		real_rgb_color const *color,
		short flags,
		e_text_style style,
		e_text_justification justification,
		e_controller_index controller_index);
	void render(
		rectangle2d const *text_rect,
		rectangle2d const *clip_rect,
		real depth,
		real alpha,
		rectangle2d const *window_bounds);
	void compute_caret_bounds(
		rectangle2d const *text_rect,
		real depth,
		rectangle2d const *window_bounds,
		short caret_position_characters,
		rectangle2d *out_caret_bounds,
		bool scroll_to_caret);
	void compute_text_bounds(
		rectangle2d const *text_rect,
		real depth,
		rectangle2d const *window_bounds,
		rectangle2d *out_text_bounds);
	void set_tab_stops(short const *tab_stops, long tab_stop_count);
	real get_percent_of_text_being_rendered();

	bool get_rendering_incrementally()
	{
		return m_rendered_length >= 0;
	}

	void begin_rendering_incrementally()
	{
		m_rendered_length = 0;
	}

	void string_updated()
	{
		wchar_t const *string = get_string();
		m_actual_length = (short)ustrlen(string);
		if (get_rendering_incrementally())
		{
			begin_rendering_incrementally();
		}
	}

	e_font_id get_font()
	{
		return m_font;
	}

	short get_style()
	{
		return (short)m_style;
	}

	short get_justification()
	{
		return (short)m_justification;
	}

	real get_scale()
	{
		return m_scale;
	}

	void set_font(e_font_id font)
	{
		m_font = font;
	}

	real_rgb_color get_color()
	{
		return m_color;
	}




	void set_color(real_rgb_color *color)
	{
		m_color = *color;
	}

	void set_justification(e_text_justification justification)
	{
		m_justification = justification;
	}

	short get_flags()
	{
		return m_flags;
	}

	void set_flags(short flags)
	{
		m_flags = flags;
	}

	void set_pulsate(bool pulsate)
	{
		SET_FLAG(m_flags, _user_interface_text_pulse_bit, pulsate);
	}

	void set_render_uppercase(bool render_uppercase)
	{
		SET_FLAG(m_flags, _user_interface_text_render_uppercase_bit, render_uppercase);
	}

	void set_unknown3(bool value)
	{
		SET_FLAG(m_flags, _user_interface_text_unknown3_bit, value);
	}


	void set_scale(real scale)
	{
		m_scale = scale;
	}

protected:
	void compute_bounds_internal(
		rectangle2d const *text_rect,
		real depth,
		rectangle2d const *window_bounds,
		short caret_position_characters,
		rectangle2d *out_caret_bounds,
		rectangle2d *out_text_bounds);

	e_font_id m_font;
	real_rgb_color m_color;
	short m_flags;
	short m_format_flags;
	e_text_style m_style;
	e_text_justification m_justification;
	real m_scale;
	e_controller_index m_controller_index;
	short m_tab_stops[k_ui_text_max_tab_stops];
	long m_tab_stop_count;
	short m_rendered_length;
	short m_actual_length;
	unsigned long m_last_rendered_time;
};

class c_normal_user_interface_text : public c_user_interface_text
{
public:
	c_normal_user_interface_text() :
		c_user_interface_text(),
		m_string()
	{
	}

	virtual void set_string(wchar_t const *string)
	{
		m_string.set(string);
		string_updated();
	}

	virtual void append_string(wchar_t const *string)
	{
		m_string.append(string);
		string_updated();
	}

	virtual wchar_t const *get_string()
	{
		return m_string.get_string();
	}

private:
	c_static_wchar_string<512> m_string;
};

class c_small_user_interface_text : public c_user_interface_text
{
public:
	c_small_user_interface_text() :
		c_user_interface_text(),
		m_string()
	{
	}

	virtual void set_string(wchar_t const *string)
	{
		m_string.set(string);
		string_updated();
	}

	virtual void append_string(wchar_t const *string)
	{
		m_string.append(string);
		string_updated();
	}

	virtual wchar_t const *get_string()
	{
		return m_string.get_string();
	}

private:
	c_static_wchar_string<32> m_string;
};

/* ---------- prototypes */

long user_interface_text_get_emoticon_length(wchar_t const *string, long count);
void user_interface_parse_normal_string(c_static_wchar_string<512> *text);
void user_interface_parse_string(wchar_t *text_buffer, long buffer_length);
void user_interface_text_make_safe(wchar_t *text_buffer, long count);
s_input_button_mapping user_interface_get_control_button_text(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index); /* the name is ours */
void user_interface_text_compute_bounds(
	wchar_t const *string,
	e_font_id font,
	e_text_style style,
	e_text_justification justification,
	short format_flags,
	real scale,
	rectangle2d const *text_rect,
	real depth,
	rectangle2d const *window_bounds,
	short caret_position_characters,
	rectangle2d *out_caret_bounds,
	rectangle2d *out_text_bounds); /* the name is ours */
void debug_frame_text_bounds(bool enable);
bool wchar_parse_private_use_characters(wchar_t *string);

#endif // __USER_INTERFACE_TEXT_H__
