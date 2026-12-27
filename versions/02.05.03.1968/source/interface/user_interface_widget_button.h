#ifndef __USER_INTERFACE_WIDGET_BUTTON_H__
#define __USER_INTERFACE_WIDGET_BUTTON_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"

/* ---------- constants */

enum e_button_widget_reference_flags
{
	_button_widget_reference_left_justify_text_bit = 0,
	_button_widget_reference_right_justify_text_bit,
	_button_widget_reference_pulsating_text_bit,
	k_button_widget_reference_flags_count
};

/* ---------- types */

struct s_button_widget_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short string_list_index;
	short font;
	real_argb_color text_color;
	rectangle2d bounds;
	byte unknown24[0x20];
};

class c_button_widget : public c_user_interface_widget
{
public:
	c_button_widget(short button_index);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();
	virtual bool handle_event(s_event_record *event);

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

	void setup_from_tag_block(s_button_widget_reference *tag_block, c_screen_widget *parent_screen);

protected:
	c_user_interface_text m_text;
	short m_button_index;
	s_button_widget_reference *m_tag_block;

public:
	c_signal2<s_event_record *, short> m_pressed_signal;
};

#endif // __USER_INTERFACE_WIDGET_BUTTON_H__
