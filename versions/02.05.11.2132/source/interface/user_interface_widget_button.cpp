/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_button.cpp"

/* ---------- code */

c_button_widget::c_button_widget(short button_index) :
	c_user_interface_widget(_widget_type_button, 0),
	m_text(),
	m_button_index(button_index),
	m_tag_block(NULL),
	m_pressed_signal()
{
}

void c_button_widget::setup_from_tag_block(s_button_widget_reference *tag_block, c_screen_widget *parent_screen)
{
	short text_flags = 0;
	short justification;

	match_assert(THIS_FILE, 36, get_parent()==NULL);
	match_assert(THIS_FILE, 37, tag_block != NULL);
	match_assert(THIS_FILE, 38, parent_screen != NULL);

	m_tag_block = tag_block;

	if (TEST_BIT(tag_block->flags, _button_widget_reference_left_justify_text_bit))
	{
		justification = _text_justification_left;
	}
	else if (TEST_BIT(tag_block->flags, _button_widget_reference_right_justify_text_bit))
	{
		justification = _text_justification_right;
	}
	else
	{
		justification = _text_justification_center;
	}

	if (TEST_BIT(tag_block->flags, _button_widget_reference_pulsating_text_bit))
	{
		SET_FLAG(text_flags, _user_interface_text_pulse_bit, true);
	}

	set_bounds(&m_tag_block->bounds);
	m_animation_index = m_tag_block->animation_index - 1;
	m_text.initialize(
		parent_screen->get_string_from_string_list(m_tag_block->string_list_index),
		NONE,
		(font_id)tag_block->font,
		&m_tag_block->text_color.rgb,
		text_flags,
		_text_style_plain,
		justification,
		k_no_controller);
}

void c_button_widget::update(void)
{
	if (has_focus())
	{
		real_rgb_color color;

		if (m_tag_block != NULL)
		{
			color = user_interface_tag_globals_get()->focused_text_color.rgb;
		}
		else
		{
			color.red = 1.0f;
			color.green = color.blue = 0.0f;
		}

		get_text()->set_color(&color);
	}
	else
	{
		real_rgb_color color;

		if (m_tag_block != NULL)
		{
			color = m_tag_block->text_color.rgb;
		}
		else
		{
			color.red = color.green = color.blue = 1.0f;
		}

		get_text()->set_color(&color);
	}

	c_user_interface_widget::update();
}

void c_button_widget::render(rectangle2d const *window_bounds)
{
	real alpha = get_render_alpha();
	rectangle2d unprojected_bounds;

	get_unprojected_bounds(&unprojected_bounds);
	get_text()->render(&unprojected_bounds, &unprojected_bounds, get_rendered_depth(), alpha, window_bounds);
}

long c_button_widget::get_intro_animation_delay_milliseconds(void)
{
	return m_tag_block != NULL ? m_tag_block->intro_animation_delay_milliseconds : c_user_interface_widget::get_intro_animation_delay_milliseconds();
}

bool c_button_widget::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press &&
		(event->component == _controller_component_button_a || event->component == _controller_component_button_start))
	{
		m_pressed_signal.send(event, m_button_index);
		handled = true;
	}
	else if (event->type == _event_type_tab_down)
	{
		transfer_focus_to_next_sibling();
		handled = true;
	}
	else if (event->type == _event_type_tab_up)
	{
		transfer_focus_to_previous_sibling();
		handled = true;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}
