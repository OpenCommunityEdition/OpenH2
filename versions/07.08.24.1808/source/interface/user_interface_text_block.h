#ifndef __USER_INTERFACE_TEXT_BLOCK_H__
#define __USER_INTERFACE_TEXT_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_text_block_reference_flags
{
	_text_block_left_justify_text_bit = 0,
	_text_block_right_justify_text_bit,
	_text_block_pulsating_text_bit,
	_text_block_callout_text_bit,
	_text_block_small_text_bit
};

/* ---------- forward declarations */

enum e_button_key;

/* ---------- types */

struct s_text_block_reference
{
	long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short pad8;
	short font;
	real_argb_color text_color;
	rectangle2d bounds;
	string_id text;
	short render_depth_bias;
};

class c_text_widget : public c_user_interface_widget
{
public:
	c_text_widget(e_controller_index controller_index);
	c_text_widget(short controller_mask);
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();
	virtual c_user_interface_text *get_text() = 0;

	void setup_from_tag_block(short tag_block_index, s_text_block_reference *tag_block);
	void setup_without_tag_block(short flags, short animation_index, real_argb_color const *text_color, e_font_id font, rectangle2d const *bounds);
	void compute_text_bounds(rectangle2d const *window_bounds, rectangle2d *text_bounds);
	void set_font(e_font_id font);
	void disable_escape_characters();
	void set_string(wchar_t const *string);
	void set_string_if_precached(wchar_t const *string);
	void append_string(wchar_t const *string);
	void set_string_from_string_id(string_id id);
	void append_string_from_string_id(string_id id);
	void set_string_from_string_id_if_precached(string_id id);
	void set_string_to_button_key(e_button_key button_key);
	s_text_block_reference *get_text_block_reference();
	void set_string_from_tag_local_string_list(long string_list_index, long string_index);
	void long_to_string(wchar_t *buffer, long buffer_count, long value);
	void set_string_from_long(long value);
	void append_string_from_long(long value);

	template<long k_buffer_count>
	void long_to_string(wchar_t (&buffer)[k_buffer_count], long value)
	{
		long_to_string(buffer, k_buffer_count, value);
	}

protected:
	long m_intro_animation_delay_milliseconds;
	bool m_disable_escape_characters;
};

class c_normal_text_widget : public c_text_widget
{
public:
	c_normal_text_widget(e_controller_index controller_index) :
		c_text_widget(controller_index),
		m_text()
	{
	}

	c_normal_text_widget(short controller_mask) :
		c_text_widget(controller_mask),
		m_text()
	{
	}

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

private:
	c_normal_user_interface_text m_text;
};

class c_small_text_widget : public c_text_widget
{
public:
	c_small_text_widget(e_controller_index controller_index) :
		c_text_widget(controller_index),
		m_text()
	{
	}

	c_small_text_widget(short controller_mask) :
		c_text_widget(controller_mask),
		m_text()
	{
	}

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

private:
	c_small_user_interface_text m_text;
};

#endif // __USER_INTERFACE_TEXT_BLOCK_H__
