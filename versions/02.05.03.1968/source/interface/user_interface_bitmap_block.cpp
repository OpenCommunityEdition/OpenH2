/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_utilities.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_bitmap_block.cpp"

/* ---------- public code */

c_bitmap_widget::c_bitmap_widget(s_bitmap_block_reference *tag_block) :
	c_user_interface_widget(_widget_type_bitmap, 0),
	m_tag_block(tag_block),
	m_last_update_time_milliseconds(0),
	m_current_sprite_frame(0)
{
	match_assert(THIS_FILE, 29, tag_block!=NULL);

	m_uv_offset.x = m_uv_offset.y = 0.0f;
	m_animation_index = tag_block->animation_index - 1;

	short const sequence_index = 0;
	bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(m_tag_block->bitmap.index, sequence_index, m_current_sprite_frame);
	rectangle2d bounds;

	bounds.x0 = m_tag_block->top_left.x;
	bounds.y0 = m_tag_block->top_left.y;
	bounds.x1 = bounds.x0 + bitmap->width;
	bounds.y1 = bounds.y0 - bitmap->height;
	set_bounds(&bounds);
}

void c_bitmap_widget::update()
{
	match_assert(THIS_FILE, 51, m_tag_block != NULL);

	c_user_interface_widget::update();

	short const sequence_index = 0;
	bitmap_group *bitmaps = bitmap_group_get(m_tag_block->bitmap.index);
	bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmaps->sequences, sequence_index, bitmap_group_sequence);
	unsigned long milliseconds_per_frame = m_tag_block->animation_fps > 0 ? 1000 / m_tag_block->animation_fps : 0;
	unsigned long current_milliseconds = system_milliseconds();
	real time_elapsed = m_last_update_time_milliseconds > 0 ? (current_milliseconds - m_last_update_time_milliseconds) * 0.001f : 0.0f;

	if (m_tag_block->animation_fps > 0)
	{
		long frames_left = real_to_long_round(1000.0f * time_elapsed) / milliseconds_per_frame;

		while (frames_left-- > 0)
		{
			m_current_sprite_frame++;
			if (m_current_sprite_frame >= sequence->sprites.count)
			{
				m_current_sprite_frame = 0;
			}
		}
	}

	bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(m_tag_block->bitmap.index, sequence_index, m_current_sprite_frame);
	m_bounds.x1 = m_bounds.x0 + bitmap->width;
	m_bounds.y1 = m_bounds.y0 - bitmap->height;

	m_uv_offset.x += time_elapsed * m_tag_block->uv_speed.x;
	m_uv_offset.y += time_elapsed * m_tag_block->uv_speed.y;
	while (m_uv_offset.x > 1.0f)
	{
		m_uv_offset.x -= 1.0f;
	}
	while (m_uv_offset.y > 1.0f)
	{
		m_uv_offset.y -= 1.0f;
	}
	while (m_uv_offset.x < 0.0f)
	{
		m_uv_offset.x += 1.0f;
	}
	while (m_uv_offset.y < 0.0f)
	{
		m_uv_offset.y += 1.0f;
	}

	m_last_update_time_milliseconds = current_milliseconds;
}

void c_bitmap_widget::render(rectangle2d const *window_bounds)
{
	match_assert(THIS_FILE, 101, m_tag_block != NULL);

	real alpha = get_render_alpha();
	unsigned long color = (real_to_long_round(alpha * 255.0f) << 24) | (255 << 16) | (255 << 8) | 255;
	short const sequence_index = 0;
	bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(m_tag_block->bitmap.index, sequence_index, m_current_sprite_frame);
	real_rectangle2d src_bounds;
	real_rectangle2d dest_bounds;

	src_bounds.x0 = src_bounds.y0 = 0.0f;
	src_bounds.x1 = (real)bitmap->width;
	src_bounds.y1 = (real)bitmap->height;
	get_real_projected_bounds(window_bounds, &dest_bounds);

	if (m_tag_block->uv_speed.x != 0.0f || m_tag_block->uv_speed.y != 0.0f)
	{
		draw_bitmap_with_animated_uvs(bitmap, &src_bounds, &dest_bounds, color, &m_uv_offset);
	}
	else
	{
		draw_bitmap(bitmap, &src_bounds, &dest_bounds, color, true);
	}
}

long c_bitmap_widget::get_intro_animation_delay_milliseconds()
{
	return m_tag_block ? m_tag_block->intro_animation_delay_milliseconds : c_user_interface_widget::get_intro_animation_delay_milliseconds();
}

void c_bitmap_widget::set_current_sprite_frame(short sprite_frame)
{
	match_assert(THIS_FILE, 137, m_tag_block != NULL);

	short const sequence_index = 0;
	bitmap_group *bitmaps = bitmap_group_get(m_tag_block->bitmap.index);
	bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmaps->sequences, sequence_index, bitmap_group_sequence);

	if (sprite_frame >= 0 && sprite_frame < sequence->bitmap_count)
	{
		m_current_sprite_frame = sprite_frame;
	}
}
