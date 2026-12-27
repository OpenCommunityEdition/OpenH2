#ifndef __SCREEN_PRESS_START_INTRODUCTION_H__
#define __SCREEN_PRESS_START_INTRODUCTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_press_start_introduction : public c_screen_widget
{
public:
	c_screen_press_start_introduction(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_render(rectangle2d const *window_bounds);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_press_start_introduction::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void start_button_pressed(s_event_record *const &event, short const &button_index);

private:
	void sign_in(s_event_record *const &event);
	bool handle_automation_event(s_event_record *event);

	c_button_widget m_start_button;
	unsigned long m_start_time;
	c_slot2<c_screen_press_start_introduction, s_event_record *, short> m_start_button_pressed_slot;
	bool m_start_pressed;
	s_event_record m_start_event;
};

#endif // __SCREEN_PRESS_START_INTRODUCTION_H__
