#ifndef __USER_INTERFACE_BITMAP_BLOCK_H__
#define __USER_INTERFACE_BITMAP_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_bitmap_block_reference_flags
{
	_bitmap_block_ignore_for_list_skin_size_calculations_bit = 0,
	_bitmap_block_set_sprite_frame_based_on_relative_list_position_bit,
	_bitmap_block_progress_bar_bit,
	k_bitmap_block_reference_flags_count
};

enum e_bitmap_block_blend_method
{
	_bitmap_block_blend_method_standard = 0,
	_bitmap_block_blend_method_multiply
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- types */

struct s_bitmap_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short blend_method;
	short initial_sprite_frame;
	point2d top_left;
	real_point2d uv_speed;
	tag_reference bitmap;
	short render_depth_bias;
	short pad22;
	real animation_fps;
	point2d progress_bottom_left;
	string_id name;
	real_vector2d progress_scale;
};

class c_bitmap_widget : public c_user_interface_widget
{
public:
	c_bitmap_widget(s_bitmap_block_reference *tag_block);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();
	virtual rectangle2d *get_unprojected_bounds(rectangle2d *unprojected_bounds);

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	void render_sprite(rectangle2d const *window_bounds);
	void render_progress_bar(rectangle2d const *window_bounds);
	void set_current_sprite_frame(short sprite_frame);
	bool ignore_for_list_skin_size_calculations();
	bool set_sprite_frame_based_on_relative_list_position();
	bool is_progress_bar();
	void set_bitmap(bitmap_data *bitmap);
	void set_bitmap_from_tag_local_bitmap(long tag_local_bitmap_index, long bitmap_index);

	void set_progress(real progress)
	{
		m_progress = progress;
	}

protected:
	bitmap_data *get_current_bitmap();

	s_bitmap_block_reference *m_tag_block;
	unsigned long m_start_time_milliseconds;
	unsigned long m_last_update_time_milliseconds;
	real_point2d m_uv_offset;
	real_vector2d m_scale;
	real m_progress;
	short m_current_sprite_frame;
	bitmap_data *m_override_bitmap;
};

#endif // __USER_INTERFACE_BITMAP_BLOCK_H__
