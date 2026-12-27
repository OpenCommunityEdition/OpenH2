#ifndef __SCREEN_CONFIRM_RESOLUTION_H__
#define __SCREEN_CONFIRM_RESOLUTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

/* Asks whether the new video settings are fine and takes them back when nobody answers. Of its own names only m_old_display_mode is known. */
class c_screen_confirm_resolution : public c_screen_widget
{
public:
	c_screen_confirm_resolution(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_confirm_resolution::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	/* to be called before the settings change */
	static void save_current_settings();

	static long get_seconds_remaining()
	{
		return m_seconds_remaining;
	}

private:
	void accept();
	void revert();

	static long m_start_time;
	static long m_seconds_remaining;
	static long m_old_resolution;
	static long m_old_refresh_rate;
	static long m_old_display_mode;
};

#endif // __SCREEN_CONFIRM_RESOLUTION_H__
