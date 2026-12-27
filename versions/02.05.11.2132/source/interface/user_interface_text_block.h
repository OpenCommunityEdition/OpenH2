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
	_text_block_pulsating_text_bit
};

/* ---------- types */

struct s_text_block_reference
{
	long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short string_list_index;
	short font;
	real_argb_color text_color;
	rectangle2d bounds;
};

class c_text_widget : public c_user_interface_widget
{
public:
	c_text_widget();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

	void setup_from_tag_block(s_text_block_reference *tag_block);
	void setup_without_tag_block(short flags, short animation_index, short string_list_index, real_argb_color *text_color, font_id font, rectangle2d *bounds);
	void set_font(font_id font);
	void set_string_list_index(short string_list_index);

protected:
	c_user_interface_text m_text;
	short m_string_list_index;
	long m_intro_animation_delay_milliseconds;
};

#endif // __USER_INTERFACE_TEXT_BLOCK_H__
