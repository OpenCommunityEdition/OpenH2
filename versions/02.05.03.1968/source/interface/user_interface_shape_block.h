#ifndef __USER_INTERFACE_SHAPE_BLOCK_H__
#define __USER_INTERFACE_SHAPE_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct s_shape_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	real_argb_color color;
	tag_block point_blocks;        /* point2d */
	byte unknown24[0x10];
};

class c_shape_widget : public c_user_interface_widget
{
public:
	c_shape_widget(s_shape_block_reference *tag_block);
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

protected:
	s_shape_block_reference *m_tag_block;
};

#endif // __USER_INTERFACE_SHAPE_BLOCK_H__
