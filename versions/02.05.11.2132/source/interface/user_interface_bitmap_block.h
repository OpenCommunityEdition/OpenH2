#ifndef __USER_INTERFACE_BITMAP_BLOCK_H__
#define __USER_INTERFACE_BITMAP_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct s_bitmap_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short animation_fps;
	short initial_sprite_frame;
	point2d top_left;
	real_point2d uv_speed;
	tag_reference bitmap;
	byte unknown28[0x10];
};

class c_bitmap_widget : public c_user_interface_widget
{
public:
	c_bitmap_widget(s_bitmap_block_reference *tag_block);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

	void set_current_sprite_frame(short sprite_frame);

protected:
	s_bitmap_block_reference *m_tag_block;
	unsigned long m_last_update_time_milliseconds;
	real_point2d m_uv_offset;
	short m_current_sprite_frame;
};

#endif // __USER_INTERFACE_BITMAP_BLOCK_H__
