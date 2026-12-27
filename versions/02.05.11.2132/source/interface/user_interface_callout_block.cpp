/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "interface/user_interface.h"
#include "interface/user_interface_callout_block.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "text/draw_string.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_callout_block.cpp"

/* ---------- public code */

c_callout_widget::c_callout_widget(s_callout_block_reference *tag_block) :
	c_user_interface_widget(_widget_type_callout, 0),
	m_tag_block(tag_block),
	unknownA0(0),
	unknownA4(0),
	unknownA8(0)
{
	match_assert(THIS_FILE, 34, m_tag_block!=NULL);
	csmemset(&unknownAC, 0, sizeof(unknownAC));
	set_visible(false);
}

void c_callout_widget::initialize()
{
	s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();

	match_assert(THIS_FILE, 48, m_tag_block!=NULL);

	short text_flags = 0;
	unsigned long current_time = user_interface_milliseconds();
	short justification;

	unknownA0 = current_time;
	unknownA4 = current_time;

	if (TEST_BIT(m_tag_block->flags, _callout_block_left_justify_text_bit))
	{
		justification = _text_justification_left;
	}
	else if (TEST_BIT(m_tag_block->flags, _callout_block_right_justify_text_bit))
	{
		justification = _text_justification_right;
	}
	else
	{
		justification = _text_justification_center;
	}

	if (TEST_BIT(m_tag_block->flags, _callout_block_pulsating_text_bit))
	{
		SET_FLAG(text_flags, _user_interface_text_pulse_bit, true);
	}

	set_bounds(&m_tag_block->bounds);
	m_text.initialize(
		L"blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah blah ",
		NONE,
		(font_id)ui_globals->callout_text_font,
		&m_tag_block->color.rgb,
		text_flags,
		_text_style_plain,
		justification,
		k_no_controller);
	m_text.set_scale(ui_globals->callout_text_scale);

	c_user_interface_widget *previous = get_previous();
	if (previous == NULL || previous->get_type() != _widget_type_callout)
	{
		get_text()->begin_rendering_incrementally();
		set_visible(true);
	}
}

void c_callout_widget::update()
{
	if (get_visible())
	{
		c_user_interface_widget *next = get_next();

		if (next != NULL && next->get_type() == _widget_type_callout && !next->get_visible())
		{
			if (get_text()->get_percent_of_text_being_rendered() >= 1.0f)
			{
				c_callout_widget *callout = (c_callout_widget *)next;

				callout->get_text()->begin_rendering_incrementally();
				callout->set_visible(true);
			}
		}
	}
}

void c_callout_widget::render(rectangle2d const *window_bounds)
{
	match_assert(THIS_FILE, 114, m_tag_block!=NULL);

	point2d line_strip[3];
	rectangle2d bounds;
	real_point3d target_position;
	real depth;
	real_point3d bounds_center;
	real_point3d edge;
	real_point3d elbow;
	real_point3d offset;

	get_unprojected_bounds(&bounds);
	depth = get_rendered_depth();

	target_position.x = m_tag_block->anchor.x;
	target_position.y = m_tag_block->anchor.y;
	target_position.z = depth;
	bounds_center.x = (real)(bounds.x0 + ((bounds.x1 - bounds.x0) >> 1));
	bounds_center.y = (real)(bounds.y0 + ((bounds.y1 - bounds.y0) >> 1));
	bounds_center.z = depth;

	if (target_position.x >= bounds_center.x)
	{
		edge.x = bounds.x1;
		elbow.x = (target_position.x - edge.x) * 0.5f + edge.x;
	}
	else
	{
		edge.x = bounds.x0;
		elbow.x = edge.x - (edge.x - target_position.x) * 0.5f;
	}
	edge.y = elbow.y = bounds_center.y;
	edge.z = elbow.z = depth;

	get_current_animated_position(&offset);
	edge.x += offset.x;
	edge.y += offset.y;
	edge.z += offset.z;
	elbow.x += offset.x;
	elbow.y += offset.y;
	elbow.z += offset.z;
	target_position.x += offset.x;
	target_position.y += offset.y;
	target_position.z += offset.z;
	user_interface_transform_real_point3d(&edge, window_bounds);
	user_interface_transform_real_point3d(&elbow, window_bounds);
	user_interface_transform_real_point3d(&target_position, window_bounds);
	line_strip[0].x = (short)edge.x;
	line_strip[0].y = (short)edge.y;
	line_strip[1].x = (short)elbow.x;
	line_strip[1].y = (short)elbow.y;
	line_strip[2].x = (short)target_position.x;
	line_strip[2].y = (short)target_position.y;

	get_text()->render(&bounds, &bounds, depth, get_render_alpha(), window_bounds);
	rasterizer_debug_immediate_begin_screenspace();
	rasterizer_debug_immediate_linestrip_screenspace(line_strip, NUMBEROF(line_strip), &m_tag_block->color.rgb);
	rasterizer_debug_immediate_end_screenspace();
}

long c_callout_widget::get_intro_animation_delay_milliseconds()
{
	return m_tag_block ? m_tag_block->intro_animation_delay_milliseconds : c_user_interface_widget::get_intro_animation_delay_milliseconds();
}
