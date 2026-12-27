#ifndef __USER_INTERFACE_WIDGET_BUTTON_H__
#define __USER_INTERFACE_WIDGET_BUTTON_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_button_widget_reference_flags
{
	_button_widget_reference_left_justify_text_bit = 0,
	_button_widget_reference_right_justify_text_bit,
	_button_widget_reference_pulsating_text_bit,
	k_button_widget_reference_flags_count
};

enum e_button_widget_flags
{
	_button_widget_doesnt_tab_vertically_bit = 0,
	_button_widget_doesnt_tab_horizontally_bit,
	k_button_widget_flags_count
};

/* ---------- types */

struct s_button_widget_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short pad8;
	short font;
	real_argb_color text_color;
	rectangle2d bounds;
	tag_reference bitmap;
	point2d bitmap_offset;
	string_id text;
	short render_depth_bias;
	short mouse_region_top_offset;
	unsigned long button_flags;
};

class c_button_widget : public c_user_interface_widget
{
public:
	c_button_widget(short button_index, short controller_mask);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual void get_mouse_region(rectangle2d *mouse_region_out);
	virtual long get_intro_animation_delay_milliseconds();
	virtual bool handle_event(s_event_record *event);
	virtual bool can_receive_mouse_focus();

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

	virtual void setup_from_tag_block();
	virtual short get_bitmap_sprite_index();

	s_button_widget_reference const *get_definition();
	void get_focused_text_color(real_rgb_color *color_out);
	void get_mouse_focused_text_color(real_rgb_color *color_out);
	void get_unfocused_text_color(real_rgb_color *color_out);
	void set_string(wchar_t const *string);
	void set_string_from_string_id(string_id id);

	void set_button_index(short button_index)
	{
		m_button_index = button_index;
	}

	void set_controller_mask(short controller_mask)
	{
		m_controller_mask = controller_mask;
	}

protected:
	c_small_user_interface_text m_text;
	unsigned long m_flags;
	short m_button_index;

public:
	c_signal2<s_event_record *, short> m_pressed_signal;
};

#endif // __USER_INTERFACE_WIDGET_BUTTON_H__
