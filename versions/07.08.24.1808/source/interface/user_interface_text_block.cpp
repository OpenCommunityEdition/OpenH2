/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_text_block.cpp"

enum
{
	k_maximum_number_of_widget_animations_per_screen = 64
};

/* ---------- public code */

c_text_widget::c_text_widget(e_controller_index controller_index) :
	c_user_interface_widget(_widget_type_text, controller_index == k_no_controller ? 0 : FLAG(controller_index)),
	m_intro_animation_delay_milliseconds(0),
	m_disable_escape_characters(false)
{
}

c_text_widget::c_text_widget(short controller_mask) :
	c_user_interface_widget(_widget_type_text, controller_mask),
	m_intro_animation_delay_milliseconds(0),
	m_disable_escape_characters(false)
{
}

void c_text_widget::setup_from_tag_block(short tag_block_index, s_text_block_reference *tag_block)
{
	c_screen_widget *parent = get_parent_screen();
	c_static_wchar_string<512> text;
	short text_flags = 0;
	e_text_justification justification;
	e_font_id font;
	real_rgb_color color;

	match_assert(THIS_FILE, 70, tag_block!=NULL);
	match_assert(THIS_FILE, 71, parent!=NULL);

	set_tag_block_index(tag_block_index);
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

	m_animation_index = tag_block->animation_index - 1;
	set_render_depth_bias(tag_block->render_depth_bias);
	font = TEST_BIT(tag_block->flags, _text_block_callout_text_bit) ? _body_text_font : (e_font_id)tag_block->font;
	color = tag_block->text_color.rgb;
	parent->get_string_by_string_id(tag_block->text, &text);
	set_bounds(&tag_block->bounds);
	get_text()->initialize(text, NONE, font, &color, text_flags, _text_style_plain, justification, k_no_controller);

	if (TEST_BIT(tag_block->flags, _text_block_callout_text_bit))
	{
		s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();
		short flags = get_text()->get_flags();

		SET_FLAG(flags, _user_interface_text_no_shadow_bit, true);
		get_text()->set_flags(flags);

		if (shared_globals != NULL)
		{
			get_text()->set_scale(shared_globals->callout_text_scale);
		}

		get_text()->begin_rendering_incrementally();
	}

	precache_wchar_string_for_font(get_text()->get_string(), font);
}

void c_text_widget::setup_without_tag_block(short flags, short animation_index, real_argb_color const *text_color, e_font_id font, rectangle2d const *bounds)
{
	match_assert(THIS_FILE, 137, 0<=animation_index && animation_index<k_maximum_number_of_widget_animations_per_screen);
	match_assert(THIS_FILE, 138, text_color!=NULL);
	match_assert(THIS_FILE, 139, 0<=font && font<k_public_font_id_count);
	match_assert(THIS_FILE, 140, bounds!=NULL);

	s_text_block_reference tag_block;

	tag_block.flags = flags;
	tag_block.animation_index = animation_index;
	tag_block.intro_animation_delay_milliseconds = 0;
	tag_block.text_color = *text_color;
	tag_block.font = font;
	tag_block.bounds = *bounds;
	tag_block.text = _string_id_invalid;
	tag_block.render_depth_bias = 10101;
	setup_from_tag_block(NONE, &tag_block);
}

void c_text_widget::render(rectangle2d const *window_bounds)
{
	bool escape_characters_enabled = unicode_get_escape_characters_enabled();

	if (m_disable_escape_characters)
	{
		unicode_set_escape_characters_enabled(false);
	}

	real alpha = get_render_alpha();
	real depth = get_rendered_depth();
	bool frame_bounds = get_debug_frame_element_bounds();
	short offset_x;
	short offset_y;
	rectangle2d widget_bounds;
	real_rgb_color original_color;
	real_rgb_color tint_color;
	real_rgb_color tinted_color;

	user_interface_splitscreen_title_safe_calculate_render_offsets(window_bounds, &offset_x, &offset_y);
	get_unprojected_bounds(&widget_bounds);

	original_color = get_text()->get_color();
	tint_color = get_tint_color();

	tinted_color.red = original_color.red * tint_color.red;
	tinted_color.green = original_color.green * tint_color.green;
	tinted_color.blue = original_color.blue * tint_color.blue;

	get_text()->set_color(&tinted_color);
	offset_rectangle2d(&widget_bounds, offset_x, offset_y);

	if (!frame_bounds)
	{
		get_text()->render(&widget_bounds, &widget_bounds, depth, alpha, window_bounds);
	}

	get_text()->set_color(&original_color);

	if (frame_bounds)
	{
		c_small_user_interface_text debug_text;
		wchar_t buffer[16];

		usnzprintf(buffer, 16, L"%d", m_tag_block_index);
		debug_text.initialize(buffer, 16, _terminal_font, global_real_rgb_green, 0, _text_style_plain, _text_justification_left, k_no_controller);
		debug_text.render(&widget_bounds, &widget_bounds, depth, alpha, window_bounds);
		frame_rectangle2d(&widget_bounds, depth, global_real_argb_green, window_bounds);
	}

	unicode_set_escape_characters_enabled(escape_characters_enabled);
}

void c_text_widget::compute_text_bounds(rectangle2d const *window_bounds, rectangle2d *text_bounds)
{
	real depth = get_rendered_depth();
	rectangle2d unprojected_bounds;

	get_unprojected_bounds(&unprojected_bounds);
	get_text()->compute_text_bounds(&unprojected_bounds, depth, window_bounds, text_bounds);
}

long c_text_widget::get_intro_animation_delay_milliseconds(void)
{
	return m_intro_animation_delay_milliseconds;
}

void c_text_widget::set_font(e_font_id font)
{
	get_text()->set_font(font);
}

void c_text_widget::disable_escape_characters(void)
{
	m_disable_escape_characters = true;
}

void c_text_widget::set_string(wchar_t const *new_string)
{
	match_assert(THIS_FILE, 289, new_string);
	get_text()->set_string(new_string);
}

void c_text_widget::set_string_if_precached(wchar_t const *new_string)
{
	match_assert(THIS_FILE, 308, new_string);
	if (precache_wchar_string_for_font(new_string, get_text()->get_font()))
	{
		set_string(new_string);
	}
}

void c_text_widget::append_string(wchar_t const *string)
{
	get_text()->append_string(string);
}

void c_text_widget::set_string_from_string_id(string_id id)
{
	if (id != _string_id_invalid)
	{
		c_screen_widget *parent = get_parent_screen();

		if (parent != NULL)
		{
			c_static_wchar_string<512> string;

			parent->get_string_by_string_id(id, &string);
			set_string(string);
		}
	}
}

void c_text_widget::append_string_from_string_id(string_id id)
{
	if (id != _string_id_invalid)
	{
		c_screen_widget *parent = get_parent_screen();

		if (parent != NULL)
		{
			c_static_wchar_string<512> string;

			parent->get_string_by_string_id(id, &string);
			append_string(string);
		}
	}
}

void c_text_widget::set_string_from_string_id_if_precached(string_id id)
{
	if (id != _string_id_invalid)
	{
		c_screen_widget *parent = get_parent_screen();

		if (parent != NULL)
		{
			c_static_wchar_string<512> string;

			parent->get_string_by_string_id(id, &string);

			if (precache_wchar_string_for_font(string.get_string(), get_text()->get_font()))
			{
				set_string(string);
			}
		}
	}
}

void c_text_widget::set_string_to_button_key(e_button_key button_key)
{
	s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();

	if (globals != NULL)
	{
		c_static_wchar_string<512> string;

		button_key_type_get_string(button_key, &string);
		set_string(string);
	}
}

s_text_block_reference *c_text_widget::get_text_block_reference(void)
{
	c_screen_widget *parent = get_parent_screen();
	s_text_block_reference *text_block = NULL;

	if (parent != NULL)
	{
		s_window_pane_reference const *pane = parent->get_pane_definition();

		if (pane != NULL &&
			get_tag_block_index() >= 0 &&
			get_tag_block_index() < pane->text_blocks.count)
		{
			text_block = TAG_BLOCK_GET_ELEMENT(&pane->text_blocks, get_tag_block_index(), s_text_block_reference);
		}
	}

	return text_block;
}

void c_text_widget::set_string_from_tag_local_string_list(long string_list_index, long string_index)
{
	c_screen_widget *parent = get_parent_screen();

	if (parent != NULL)
	{
		s_user_interface_screen_widget_definition const *screen_definition = parent->get_screen_definition();

		if (screen_definition != NULL &&
			string_list_index >= 0 &&
			string_list_index < screen_definition->local_strings.count)
		{
			s_screen_local_string_list *string_list = TAG_BLOCK_GET_ELEMENT(&screen_definition->local_strings, string_list_index, s_screen_local_string_list);

			if (string_list != NULL &&
				string_index >= 0 &&
				string_index < string_list->strings.count)
			{
				s_screen_local_string_reference *element = TAG_BLOCK_GET_ELEMENT(&string_list->strings, string_index, s_screen_local_string_reference);

				if (element != NULL)
				{
					set_string_from_string_id(element->id);
				}
			}
		}
	}
}

void c_text_widget::long_to_string(wchar_t *buffer, long buffer_count, long value)
{
	char string[30];
	size_t converted_count;

	csmemset(string, 0, sizeof(string));
	sprintf_s(string, "%d", value);
	mbstowcs_s(&converted_count, buffer, buffer_count, string, NUMBEROF(string));
}

void c_text_widget::set_string_from_long(long value)
{
	wchar_t string[30];

	csmemset(string, 0, sizeof(string));
	long_to_string(string, value);
	set_string(string);
}

void c_text_widget::append_string_from_long(long value)
{
	wchar_t string[30];

	csmemset(string, 0, sizeof(string));
	long_to_string(string, value);
	append_string(string);
}
