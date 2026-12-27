/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_widget_button.cpp"

/* ---------- public code */

c_button_widget::c_button_widget(short button_index, short controller_mask) :
	c_user_interface_widget(_widget_type_button, controller_mask),
	m_flags(0),
	m_button_index(button_index)
{
}

s_button_widget_reference const *c_button_widget::get_definition()
{
	s_button_widget_reference const *definition = NULL;
	c_screen_widget *parent_screen = get_parent_screen();

	if (parent_screen != NULL)
	{
		s_window_pane_reference const *pane = parent_screen->get_primary_pane_definition();

		if (pane != NULL && m_button_index >= 0 && m_button_index < pane->buttons.count)
		{
			definition = TAG_BLOCK_GET_ELEMENT(&pane->buttons, m_button_index, s_button_widget_reference);
		}
	}

	return definition;
}

void c_button_widget::setup_from_tag_block()
{
	s_button_widget_reference const *definition = get_definition();
	short text_flags = 0;
	e_text_justification justification = _text_justification_center;
	c_static_wchar_string<512> text;
	real_rgb_color text_color;

	text_color.red = 1.0f;
	text_color.green = 1.0f;
	text_color.blue = 1.0f;

	e_font_id font = _body_text_font;

	if (definition != NULL)
	{
		c_screen_widget *parent_screen = get_parent_screen();

		if (TEST_BIT(definition->flags, _button_widget_reference_left_justify_text_bit))
		{
			justification = _text_justification_left;
		}
		else if (TEST_BIT(definition->flags, _button_widget_reference_right_justify_text_bit))
		{
			justification = _text_justification_right;
		}
		else
		{
			justification = _text_justification_center;
		}

		if (TEST_BIT(definition->flags, _button_widget_reference_pulsating_text_bit))
		{
			SET_FLAG(text_flags, _user_interface_text_pulse_bit, true);
		}

		SET_FLAG(m_flags, _button_widget_doesnt_tab_vertically_bit, TEST_BIT(definition->button_flags, _button_widget_doesnt_tab_vertically_bit));
		SET_FLAG(m_flags, _button_widget_doesnt_tab_horizontally_bit, TEST_BIT(definition->button_flags, _button_widget_doesnt_tab_horizontally_bit));

		set_bounds(&definition->bounds);
		m_animation_index = definition->animation_index - 1;
		set_render_depth_bias(definition->render_depth_bias);
		parent_screen->get_string_by_string_id(definition->text, &text);
		text_color = definition->text_color.rgb;
		font = (e_font_id)definition->font;

		s_window_pane_reference const *primary_pane = parent_screen->get_primary_pane_definition();

		if (primary_pane != NULL && m_button_index >= 0 && m_button_index < primary_pane->buttons.count)
		{
			set_tag_block_index(m_button_index);
		}
	}

	m_text.initialize(text, NONE, font, &text_color, text_flags, _text_style_plain, justification, k_no_controller);
}

void c_button_widget::get_focused_text_color(real_rgb_color *color_out)
{
	match_assert(THIS_FILE, 121, color_out);

	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();

	if (shared_globals != NULL)
	{
		*color_out = shared_globals->default_text_color.rgb;
	}
	else
	{
		color_out->red = 1.0f;
		color_out->green = color_out->blue = 0.0f;
	}
}

void c_button_widget::get_mouse_focused_text_color(real_rgb_color *color_out)
{
	match_assert(THIS_FILE, 137, color_out);

	real_rgb_color focused_color;
	real_rgb_color unfocused_color;

	get_focused_text_color(&focused_color);
	get_unfocused_text_color(&unfocused_color);
	color_out->red = focused_color.red + unfocused_color.red * 0.5f;
	color_out->green = focused_color.green + unfocused_color.green * 0.5f;
	color_out->blue = focused_color.blue + unfocused_color.blue * 0.5f;
}

void c_button_widget::get_unfocused_text_color(real_rgb_color *color_out)
{
	match_assert(THIS_FILE, 149, color_out);

	s_button_widget_reference const *definition = get_definition();

	if (definition != NULL)
	{
		*color_out = definition->text_color.rgb;
	}
	else
	{
		color_out->red = color_out->green = color_out->blue = 1.0f;
	}
}

void c_button_widget::update()
{
	real_rgb_color color;

	if (has_focus(_user_interface_focus_controller))
	{
		get_focused_text_color(&color);
	}
	else if (has_focus(_user_interface_focus_mouse))
	{
		get_mouse_focused_text_color(&color);
	}
	else
	{
		get_unfocused_text_color(&color);
	}

	get_text()->set_color(&color);
	c_user_interface_widget::update();
}

void c_button_widget::render(rectangle2d const *window_bounds)
{
	s_button_widget_reference const *definition = get_definition();
	real alpha = get_render_alpha();
	real depth = get_rendered_depth();
	bool debug_frame_element_bounds = get_debug_frame_element_bounds();
	short x_shift;
	short y_shift;
	rectangle2d unprojected_bounds;

	user_interface_splitscreen_title_safe_calculate_render_offsets(window_bounds, &x_shift, &y_shift);
	get_unprojected_bounds(&unprojected_bounds);
	offset_rectangle2d(&unprojected_bounds, x_shift, y_shift);

	if (definition != NULL && definition->bitmap.index != NONE)
	{
		short sprite_index = get_bitmap_sprite_index();
		bitmap_group *bitmap_group = bitmap_group_get(definition->bitmap.index);
		match_assert(THIS_FILE, 204, bitmap_group);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite_index, bitmap_data);
		long framebuffer_blend_mode = 0;
		unsigned long color = (real_to_long_round(alpha * 255.0f) << 24) | (255 << 16) | (255 << 8) | 255;
		real_rectangle2d src_bounds;
		real_rectangle2d dest_bounds;

		src_bounds.x0 = src_bounds.y0 = 0.0f;
		src_bounds.x1 = bitmap->width;
		src_bounds.y1 = bitmap->height;

		get_real_unprojected_bounds(&dest_bounds);
		dest_bounds.x0 += definition->bitmap_offset.x;
		dest_bounds.y0 -= definition->bitmap_offset.y;
		dest_bounds.x1 = dest_bounds.x0 + bitmap->width;
		dest_bounds.y1 = dest_bounds.y0 - bitmap->height;
		offset_real_rectangle2d(&dest_bounds, x_shift, y_shift);
		user_interface_transform_real_rectangle2d(&dest_bounds, depth, window_bounds);
		draw_bitmap(bitmap, &src_bounds, &dest_bounds, color, true, framebuffer_blend_mode);
	}

	if (debug_frame_element_bounds)
	{
		c_small_user_interface_text text;
		wchar_t buffer[16];

		usnzprintf(buffer, NUMBEROF(buffer), L"%d", m_tag_block_index);
		text.initialize(buffer, NUMBEROF(buffer), _terminal_font, global_real_rgb_blue, 0, _text_style_plain, _text_justification_left, k_no_controller);
		text.render(&unprojected_bounds, &unprojected_bounds, depth, alpha, window_bounds);
		frame_rectangle2d(&unprojected_bounds, depth, global_real_argb_blue, window_bounds);
	}
	else
	{
		get_text()->render(&unprojected_bounds, &unprojected_bounds, depth, alpha, window_bounds);
	}
}

long c_button_widget::get_intro_animation_delay_milliseconds()
{
	s_button_widget_reference const *definition = get_definition();

	return definition != NULL ?
		definition->intro_animation_delay_milliseconds :
		c_user_interface_widget::get_intro_animation_delay_milliseconds();
}

bool c_button_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	bool pressed = event->type == _event_type_button_press &&
		(event->component == _controller_component_button_a || event->component == _controller_component_button_start);
	bool clicked = event->type == _event_type_mouse_click;

	if (pressed || (clicked && has_focus(_user_interface_focus_controller)))
	{
		m_pressed_signal.send(event, m_button_index);
		user_interface_play_sound(_user_interface_sound_effect_selection);
	}
	else if (clicked && !has_focus(_user_interface_focus_controller))
	{
		match_assert(THIS_FILE, 295, get_parent_screen());

		if (get_parent_screen()->get_focused_child() != NULL)
		{
			c_user_interface_widget *focused_child = get_parent_screen()->get_focused_child();

			focused_child->set_focus(_user_interface_focus_controller, false);
		}

		set_focus(_user_interface_focus_controller, true);
		handled = true;
	}
	else if (event->type == _event_type_tab_down)
	{
		if (!TEST_BIT(m_flags, _button_widget_doesnt_tab_vertically_bit))
		{
			transfer_focus_to_next_sibling();
			user_interface_play_sound(_user_interface_sound_effect_cursor);
			handled = true;
		}
	}
	else if (event->type == _event_type_tab_up)
	{
		if (!TEST_BIT(m_flags, _button_widget_doesnt_tab_vertically_bit))
		{
			transfer_focus_to_previous_sibling();
			user_interface_play_sound(_user_interface_sound_effect_cursor);
			handled = true;
		}
	}
	else if (event->type == _event_type_tab_right)
	{
		if (!TEST_BIT(m_flags, _button_widget_doesnt_tab_horizontally_bit))
		{
			c_text_entry_widget *text_entry = dynamic_cast<c_text_entry_widget *>(this);
			wchar_t const *string = get_text()->get_string();
			bool not_text_entry = text_entry == NULL;
			bool empty_text_entry = text_entry != NULL && string[0] == L'\0';

			/* in a text that is not empty, left and right move the caret */
			if (not_text_entry || empty_text_entry)
			{
				transfer_focus_to_next_sibling();
				user_interface_play_sound(_user_interface_sound_effect_cursor);
				handled = true;
			}
			else
			{
				handled = true;
			}
		}
	}
	else if (event->type == _event_type_tab_left)
	{
		if (!TEST_BIT(m_flags, _button_widget_doesnt_tab_horizontally_bit))
		{
			c_text_entry_widget *text_entry = dynamic_cast<c_text_entry_widget *>(this);
			wchar_t const *string = get_text()->get_string();
			bool not_text_entry = text_entry == NULL;
			bool empty_text_entry = text_entry != NULL && string[0] == L'\0';

			if (not_text_entry || empty_text_entry)
			{
				transfer_focus_to_previous_sibling();
				user_interface_play_sound(_user_interface_sound_effect_cursor);
				handled = true;
			}
			else
			{
				handled = true;
			}
		}
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

short c_button_widget::get_bitmap_sprite_index()
{
	s_button_widget_reference const *definition = get_definition();
	short sprite_index;

	if (definition != NULL && definition->bitmap.index != NONE)
	{
		bitmap_group *group = bitmap_group_get(definition->bitmap.index);
		long bitmap_count = group->bitmaps.count;

		if (has_focus(_user_interface_focus_controller) && bitmap_count > 1)
		{
			sprite_index = 1;
		}
		else if (has_focus(_user_interface_focus_mouse) && bitmap_count > 2)
		{
			sprite_index = 2;
		}
		else
		{
			sprite_index = 0;
		}
	}
	else
	{
		sprite_index = 0;
	}

	return sprite_index;
}

void c_button_widget::set_string(wchar_t const *string)
{
	get_text()->set_string(string);
}

void c_button_widget::set_string_from_string_id(string_id id)
{
	c_screen_widget *parent_screen = get_parent_screen();

	if (parent_screen != NULL)
	{
		c_static_wchar_string<512> string;

		parent_screen->get_string_by_string_id(id, &string);
		set_string(string);
	}
}

bool c_button_widget::can_receive_mouse_focus()
{
	return true;
}

void c_button_widget::get_mouse_region(rectangle2d *mouse_region_out)
{
	match_assert(THIS_FILE, 432, mouse_region_out);
	c_user_interface_widget::get_mouse_region(mouse_region_out);

	s_button_widget_reference const *definition = get_definition();

	if (definition != NULL)
	{
		mouse_region_out->y0 -= definition->mouse_region_top_offset;
	}
}
