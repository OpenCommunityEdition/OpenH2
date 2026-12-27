#ifndef __USER_INTERFACE_CALLOUT_BLOCK_H__
#define __USER_INTERFACE_CALLOUT_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_callout_block_reference_flags
{
	_callout_block_left_justify_text_bit = 0,
	_callout_block_right_justify_text_bit,
	_callout_block_pulsating_text_bit
};

/* ---------- types */

struct s_callout_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	real_argb_color color;
	rectangle2d bounds;
	point2d anchor;
	byte unknown24[0x10];
};

class c_callout_widget : public c_user_interface_widget
{
public:
	c_callout_widget(s_callout_block_reference *tag_block);
	virtual void initialize();
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

protected:
	s_callout_block_reference *m_tag_block;
	c_user_interface_text m_text;
	long unknownA0;
	long unknownA4;
	long unknownA8;
	real_point3d unknownAC;
};

#endif // __USER_INTERFACE_CALLOUT_BLOCK_H__
