#include "mcc/vista.h"

/*
USER_INTERFACE_BITMAP_BLOCK.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "input/controllers.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_bitmap_block.cpp"

/* ---------- public code */

c_bitmap_widget::c_bitmap_widget(s_bitmap_block_reference *tag_block) :
	c_user_interface_widget(_widget_type_bitmap, 0),
	m_tag_block(tag_block),
	m_start_time_milliseconds(user_interface_milliseconds()),
	m_last_update_time_milliseconds(0),
	m_uv_offset(),
	m_progress(0.0f),
	m_current_sprite_frame(0),
	m_override_bitmap(NULL)
{
	bitmap_group *bitmap_group = NULL;
	bitmap_data *bitmap = NULL;

	match_assert(THIS_FILE, 44, m_tag_block!=NULL);
	m_uv_offset.x = m_uv_offset.y = 0.0f;
	m_scale.i = m_tag_block->progress_scale.i == 0.0f ? 1.0f : m_tag_block->progress_scale.i;
	m_scale.j = m_tag_block->progress_scale.j == 0.0f ? 1.0f : m_tag_block->progress_scale.j;
	m_animation_index = m_tag_block->animation_index - 1;
	user_interface_precache_bitmaps_from_tag(m_tag_block->bitmap.index);

	if (m_tag_block->bitmap.index != NONE)
	{
		bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, m_tag_block->bitmap.index);
	}

	if (bitmap_group != NULL)
	{
		bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, m_current_sprite_frame, bitmap_data);
	}

	rectangle2d bounds;
	csmemset(&bounds, 0, sizeof(bounds));
	if (is_progress_bar())
	{
		bounds.x0 = bounds.x1 = m_tag_block->top_left.x;
		bounds.y0 = m_tag_block->top_left.y;
		bounds.y1 = m_tag_block->top_left.y - (m_tag_block->top_left.y - m_tag_block->progress_bottom_left.y);
	}
	else if (bitmap != NULL)
	{
		bounds.x0 = m_tag_block->top_left.x;
		bounds.y0 = m_tag_block->top_left.y;
		bounds.x1 = bounds.x0 + bitmap->width;
		bounds.y1 = bounds.y0 - bitmap->height;
	}
	set_bounds(&bounds);

	m_current_sprite_frame = 0;
	if (bitmap_group != NULL && m_tag_block->initial_sprite_frame >= 0 && m_tag_block->initial_sprite_frame < bitmap_group->bitmaps.count)
	{
		m_current_sprite_frame = m_tag_block->initial_sprite_frame;
	}

	set_render_depth_bias(tag_block->render_depth_bias);
}

void c_bitmap_widget::render(rectangle2d const *window_bounds)
{
	if (m_tag_block != NULL)
	{
		if (is_progress_bar())
		{
			render_progress_bar(window_bounds);
		}
		else
		{
			render_sprite(window_bounds);
		}
	}
}

void c_bitmap_widget::render_progress_bar(rectangle2d const *window_bounds)
{
	s_user_interface_shared_globals const *ui_globals = user_interface_shared_tag_globals_try_and_get();
	unsigned long alpha = (unsigned long)(ui_globals != NULL ? ui_globals->progress_bar_color.alpha * 255.0f : 255.0f);
	unsigned long red = (unsigned long)(ui_globals != NULL ? ui_globals->progress_bar_color.red * 255.0f : 255.0f);
	unsigned long green = (unsigned long)(ui_globals != NULL ? ui_globals->progress_bar_color.green * 255.0f : 255.0f);
	unsigned long blue = (unsigned long)(ui_globals != NULL ? ui_globals->progress_bar_color.blue * 255.0f : 255.0f);
	unsigned long color = (alpha << 24) | (red << 16) | (green << 8) | blue;

	short y_shift;
	short x_shift;
	user_interface_splitscreen_title_safe_calculate_render_offsets(window_bounds, &x_shift, &y_shift);
	bool draw_debug = get_debug_frame_element_bounds() && can_determine_channel() && get_channel() != _user_interface_channel_gameshell_background;

	real_rectangle2d real_bounds;
	get_real_projected_bounds(window_bounds, &real_bounds);

	rectangle2d int_bounds;
	int_bounds.x0 = (short)real_bounds.x0;
	int_bounds.x1 = (short)real_bounds.x1;
	int_bounds.y0 = (short)real_bounds.y0;
	int_bounds.y1 = (short)real_bounds.y1;

	offset_rectangle2d(&int_bounds, x_shift, y_shift);
	user_interface_render_quad_in_window(&int_bounds, color);

	if (draw_debug)
	{
		c_small_user_interface_text text;
		real depth = get_rendered_depth();
		wchar_t buffer[16];
		usnzprintf(buffer, NUMBEROF(buffer), L"%d", m_tag_block_index);
		text.initialize(buffer, NUMBEROF(buffer), _terminal_font, global_real_rgb_orange, 0, _text_style_plain, _text_justification_left, k_no_controller);

		int_bounds.x0 = m_bounds.x0;
		int_bounds.x1 = m_bounds.x1;
		int_bounds.y0 = m_bounds.y0;
		int_bounds.y1 = m_bounds.y1;
		if (int_bounds.y1 - int_bounds.y0 > 0 && int_bounds.x1 - int_bounds.x0 > 0)
		{
			offset_rectangle2d(&int_bounds, x_shift, y_shift);
			text.render(&int_bounds, &int_bounds, depth, get_render_alpha(), window_bounds);
			frame_rectangle2d(&int_bounds, depth, global_real_argb_orange, window_bounds);
		}
	}
}

void c_bitmap_widget::set_current_sprite_frame(short sprite_frame)
{
	match_assert(THIS_FILE, 361, m_tag_block != NULL);
	if (m_tag_block->bitmap.index != NONE)
	{
		struct bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, m_tag_block->bitmap.index);

		match_assert(THIS_FILE, 366, bitmap_group);
		if (sprite_frame >= 0 && sprite_frame < bitmap_group->bitmaps.count)
		{
			m_current_sprite_frame = sprite_frame;
		}
	}
}

bool c_bitmap_widget::ignore_for_list_skin_size_calculations()
{
	return m_tag_block != NULL ?
		(bool)TEST_BIT(m_tag_block->flags, _bitmap_block_ignore_for_list_skin_size_calculations_bit) :
		false;
}

bool c_bitmap_widget::set_sprite_frame_based_on_relative_list_position()
{
	return m_tag_block != NULL ?
		(bool)TEST_BIT(m_tag_block->flags, _bitmap_block_set_sprite_frame_based_on_relative_list_position_bit) :
		false;
}

bool c_bitmap_widget::is_progress_bar()
{
	return m_tag_block != NULL && TEST_BIT(m_tag_block->flags, _bitmap_block_progress_bar_bit);
}

rectangle2d *c_bitmap_widget::get_unprojected_bounds(rectangle2d *unprojected_bounds)
{
	match_assert(THIS_FILE, 458, unprojected_bounds!=NULL);
	*unprojected_bounds = m_bounds;

	real_point3d position = m_current_animation.current_position;

	offset_rectangle2d(unprojected_bounds, (short)position.x, (short)position.y);
	unprojected_bounds->x1 = (short)(unprojected_bounds->x0 + (unprojected_bounds->x1 - unprojected_bounds->x0) * m_scale.i);
	unprojected_bounds->y1 = (short)(unprojected_bounds->y0 + (unprojected_bounds->y1 - unprojected_bounds->y0) * m_scale.j);

	return unprojected_bounds;
}

bitmap_data *c_bitmap_widget::get_current_bitmap()
{
	bitmap_data *result = NULL;
	if (m_override_bitmap != NULL)
	{
		result = m_override_bitmap;
	}
	else
	{
		struct bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, m_tag_block->bitmap.index);
		if (m_current_sprite_frame >= 0 && m_current_sprite_frame < match_assert_return(THIS_FILE, 480, bitmap_group)->bitmaps.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, m_current_sprite_frame, bitmap_data);
		}
		else
		{
			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 486, bitmap_group)->bitmaps, 0, bitmap_data);
		}
	}
	return result;
}

long c_bitmap_widget::get_intro_animation_delay_milliseconds()
{
	return m_tag_block != NULL ?
		m_tag_block->intro_animation_delay_milliseconds :
		c_user_interface_widget::get_intro_animation_delay_milliseconds();
}
