/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/draw_string.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_text_block.cpp"

enum
{
	k_maximum_number_of_widget_animations_per_screen = 32
};

/* ---------- public code */

c_text_widget::c_text_widget() :
	c_user_interface_widget(_widget_type_text, 0),
	m_string_list_index(NONE),
	m_intro_animation_delay_milliseconds(0)
{
}

void c_text_widget::setup_from_tag_block(s_text_block_reference *tag_block)
{
	c_screen_widget *parent = get_parent_screen();
	short text_flags = 0;
	short justification;
	font_id font;
	real_rgb_color color;

	match_assert(THIS_FILE, 35, tag_block!=NULL);
	match_assert(THIS_FILE, 36, parent!=NULL);

	m_intro_animation_delay_milliseconds = tag_block->intro_animation_delay_milliseconds;

	if (TEST_BIT(tag_block->flags, _text_block_left_justify_text_bit))
	{
		justification = _text_justification_left;
	}
	else if (TEST_BIT(tag_block->flags, _text_block_right_justify_text_bit))
	{
		justification = _text_justification_right;
	}
	else
	{
		justification = _text_justification_center;
	}

	if (TEST_BIT(tag_block->flags, _text_block_pulsating_text_bit))
	{
		SET_FLAG(text_flags, _user_interface_text_pulse_bit, true);
	}

	m_string_list_index = tag_block->string_list_index;
	m_animation_index = tag_block->animation_index - 1;
	font = (font_id)tag_block->font;
	color = tag_block->text_color.rgb;
	set_bounds(&tag_block->bounds);
	get_text()->initialize(parent->get_string_from_string_list(m_string_list_index), NONE, font, &color, text_flags, _text_style_plain, justification, k_no_controller);
}

void c_text_widget::setup_without_tag_block(short flags, short animation_index, short string_list_index, real_argb_color *text_color, font_id font, rectangle2d *bounds)
{
	s_text_block_reference tag_block;

	match_assert(THIS_FILE, 75, 0<=animation_index && animation_index<k_maximum_number_of_widget_animations_per_screen);
	match_assert(THIS_FILE, 76, text_color!=NULL);
	match_assert(THIS_FILE, 77, 0<=font && font<PUBLIC_FONT_ID_COUNT);
	match_assert(THIS_FILE, 78, bounds!=NULL);

	tag_block.flags = flags;
	tag_block.animation_index = animation_index;
	tag_block.intro_animation_delay_milliseconds = 0;
	tag_block.string_list_index = string_list_index;
	tag_block.text_color = *text_color;
	tag_block.font = (short)font;
	tag_block.bounds = *bounds;
	setup_from_tag_block(&tag_block);
}

void c_text_widget::render(rectangle2d const *window_bounds)
{
	rectangle2d bounds;

	get_unprojected_bounds(&bounds);
	get_text()->render(&bounds, &bounds, get_rendered_depth(), get_render_alpha(), window_bounds);
}

long c_text_widget::get_intro_animation_delay_milliseconds()
{
	return m_intro_animation_delay_milliseconds;
}

void c_text_widget::set_string_list_index(short string_list_index)
{
	if (string_list_index != m_string_list_index)
	{
		c_screen_widget *parent = get_parent_screen();

		m_string_list_index = string_list_index;
		get_text()->set_string(parent->get_string_from_string_list(m_string_list_index));
	}
}

void c_text_widget::set_font(font_id font)
{
	get_text()->set_font(font);
}
