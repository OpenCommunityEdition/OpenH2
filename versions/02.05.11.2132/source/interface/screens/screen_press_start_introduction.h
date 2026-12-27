#ifndef __SCREEN_PRESS_START_INTRODUCTION_H__
#define __SCREEN_PRESS_START_INTRODUCTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_window.h"

/* ---------- forward declarations */

class c_button_widget;

/* ---------- classes */

class c_screen_press_start_introduction : public c_screen_widget
{
public:
	c_screen_press_start_introduction(e_user_interface_channel channel, e_window_index window_index);
	virtual void update();
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void start_button_pressed(s_event_record *const &event, short const &button_index);

protected:
	c_button_widget *m_press_start_button;
	c_slot2<c_screen_press_start_introduction, s_event_record *, short> m_start_button_pressed_slot;
};

#endif // __SCREEN_PRESS_START_INTRODUCTION_H__
