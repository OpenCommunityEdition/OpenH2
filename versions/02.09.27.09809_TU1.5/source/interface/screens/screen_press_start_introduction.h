#ifndef __SCREEN_PRESS_START_INTRODUCTION_H__
#define __SCREEN_PRESS_START_INTRODUCTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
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

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_press_start_introduction::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void start_button_pressed(s_event_record *const &event, short const &button_index);

private:
	bool handle_automation_event(s_event_record *event);

	c_button_widget m_start_button;
	c_slot2<c_screen_press_start_introduction, s_event_record *, short> m_start_button_pressed_slot;
};

#endif // __SCREEN_PRESS_START_INTRODUCTION_H__
